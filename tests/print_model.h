// SPDX-License-Identifier: AGPL-3.0-only
// hdslaveOS: long random runs of what a player does with frozen tracks, against a plain model of it (user_presets.cpp,
// mode prints-model-SEED-STEPS). The model knows two things only: what each frozen clip has to sound like, and which files
// have to be there. A run names its steps when it fails, and the same seed takes the same ones.
//
// What a clip sounds like, said as the audio its print holds:
// - Frozen by the player: as the clip is at that moment. Without its sample: as before, frozen or not, or as a print there
//   is of just that clip.
// - From then on it stays that, whatever changes around it: swing, tempo, a move, a save, an opening, the sample gone.
// - Given another one's content (a copy onto it), or its file made another one by an older build: as the clip is now, or
//   nothing without its sample. A copy undone brings back what it was.
// - Of a project saved by an older build: what the file it names holds, also one it wrote afterwards and left unsaved. A
//   clip whose track was moved here it may leave as it is, if it cannot print it: that keeps its print.
#pragma once
#include "print_files.h"
#include "melodee/model/project_file.h"
#include "melodee/shell/print_engine.h"
#include "melodee/shell/track_copy.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

template <typename House> struct PrintModel {
    static constexpr unsigned tracks = 4, clips = 2;
    using Sounds = std::array<uint64_t, clips>; // of each clip, 0: it has none to play
    struct Track {
        bool frozen = false;
        Sounds sound {};
        bool operator==(const Track& o) const { return frozen == o.frozen && sound == o.sound; }
    };
    struct Step { enum Kind { Edit, Move, Copy } kind = Edit; unsigned a = 0, b = 0; Sounds before {}, after {}; }; // Copy: of `b`, with its prints
    struct Saved { // a project on the card
        std::string name;
        bool there = false, older = false; // `older`: an older build saved it, and nothing in it tells a file from another
        std::array<Track, tracks> at {};
    };

    std::string top, folder;
    std::function<std::unique_ptr<House>()> make;
    std::function<void(bool)> away;
    std::mt19937 dice, errors; // what the player does, what the card fails at
    std::unique_ptr<House> h;
    std::array<std::vector<Track>, tracks> may; // what each may be: one, but for a freeze still under way
    std::vector<Step> done, undone;
    std::array<Saved, 2> saved;
    unsigned at = 0;      // the one open
    bool sample = true;   // on the card
    std::map<uint64_t, uint64_t> known;        // what a clip is, and what it sounds like
    std::map<uint64_t, std::string> files;     // a sound, and a file that holds it, as an older build writes it
    std::map<std::string, std::string> others; // the player's own files
    std::vector<std::string> story;
    unsigned others_written = 0; // files an older build wrote

    PrintModel(std::string top_, std::string folder_, std::function<std::unique_ptr<House>()> make_, std::function<void(bool)> away_, unsigned seed)
        : top(std::move(top_)), folder(std::move(folder_)), make(std::move(make_)), away(std::move(away_)), dice(seed), errors(seed + 1) {
        saved[0].name = "K"; saved[1].name = "L";
        saved[0].there = true;
    }

    unsigned roll(unsigned n) { return unsigned(dice() % n); }
    [[noreturn]] void wrong(const std::string& what) {
        std::string text = what + "\n";
        for (const auto& s : story) text += "  " + s + "\n";
        throw std::runtime_error(text + what);
    }
    std::string path(const Saved& s) const { return folder + "/" + s.name + ".mldp"; }
    std::string prints(const Saved& s) const { return folder + "/" + s.name + " Prints/"; }
    static std::string bytes_of(const std::string& file) {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    }
    static void write_file(const std::string& file, const std::string& bytes) { std::ofstream(file, std::ios::binary) << bytes; }
    static uint64_t number(const std::string& bytes) {
        uint64_t n = 0xcbf29ce484222325ull;
        for (char b : bytes) { n ^= uint8_t(b); n *= 0x100000001b3ull; }
        return n ? n : 1;
    }
    uint64_t heard(const std::string& file) { // what it holds, 0: nothing
        const auto bytes = bytes_of(file);
        const auto sound = sound_of(bytes);
        if (sound.empty()) return 0;
        const auto n = number(sound);
        files.emplace(n, written_by_older(bytes));
        return n;
    }

    // What the clips of track `t` sound like as they are, each printed afresh once; 0: not known, and the sample is gone.
    Sounds as_is(unsigned t) {
        Sounds out {};
        while (h->printer->busy()) std::this_thread::sleep_for(std::chrono::milliseconds(1)); // the samples are held by one at a time
        for (unsigned p = 0; p < clips; ++p) {
            auto project = std::make_unique<melodee::Project>(h->c().project);
            auto bank = std::make_unique<melodee::PatternBank>(h->c().patterns);
            project->tracks[0] = project->tracks[t];
            bank->at[0] = bank->at[t];
            auto one = std::make_unique<melodee::Project>(*project);
            auto its = std::make_unique<melodee::PatternBank>(*bank);
            melodee::print_project(*one, *its, 0, p);
            for (unsigned n = 0; n < melodee::sample_slots; ++n) if (one->samples[n].used()) one->samples.edit(n).path[0] = 0; // wherever it lies
            const auto what = melodee::save_project(*one, *its);
            const uint64_t key = number(std::string(what.begin(), what.end()));
            if (!known.count(key) && sample) {
                const std::string place = top + "/fresh";
                std::filesystem::remove_all(place);
                melodee::PrintEngine printer(h->library.get());
                melodee::PrintJob job;
                job.project_path = place + "/F.mldp";
                job.patterns = {uint8_t(p)};
                job.project = std::move(project);
                job.bank = std::move(bank);
                if (!printer.start(std::move(job))) wrong("no print of its own");
                while (printer.busy()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
                melodee::PrintResult made;
                if (!printer.take(made) || !made.error.empty()) wrong("no print of its own: " + made.error);
                known[key] = heard(place + "/F Prints/" + made.record.file);
            }
            if (known.count(key)) out[p] = known[key];
        }
        return out;
    }

    // Those of `s` that play, the others as they are now (made anew, or nothing without the sample).
    Sounds filled(unsigned t, const Sounds& s) {
        Sounds out = s;
        if (sample && std::count(s.begin(), s.end(), uint64_t(0))) {
            const auto now = as_is(t);
            for (unsigned p = 0; p < clips; ++p) if (!out[p]) out[p] = now[p];
        }
        return out;
    }

    Track plays(unsigned t) {
        Track out;
        auto& c = h->c();
        out.frozen = c.frozen(t);
        if (!h->plays(t)) return out;
        for (const auto& [p, small] : c.print_peaks[t]) { // the clips in the pack the engine has, and what they hold in small
            if (p >= clips) wrong("a clip too many");
            const auto* r = c.prints.find(t, p);
            if (!r) wrong("no record of what plays");
            const std::string file = prints(saved[at]) + r->file;
            out.sound[p] = heard(file);
            const auto sound = sound_of(bytes_of(file));
            const auto* data = reinterpret_cast<const float*>(sound.data());
            const uint32_t frames = uint32_t(sound.size() / 8), span = std::max<uint32_t>(1, std::min(frames, r->pass ? r->pass : frames));
            for (unsigned col = 0; col < small.size(); ++col) {
                const uint32_t from = uint32_t(uint64_t(span) * col / small.size()), to = uint32_t(uint64_t(span) * (col + 1) / small.size());
                const uint32_t step = std::max<uint32_t>(1, (to - from) / 48);
                float most = 0;
                for (uint32_t f = from; f < to && f < frames; f += step) most = std::max({most, std::fabs(data[2 * f]), std::fabs(data[2 * f + 1])});
                if (small[col] != uint8_t(std::lround(std::clamp(most, 0.0f, 1.0f) * 255))) wrong("T" + std::to_string(t + 1) + " plays another file than its record's");
            }
        }
        return out;
    }

    static std::string text(const Track& t) {
        std::string out = t.frozen ? "frozen" : "live";
        for (auto s : t.sound) out += " " + std::to_string(s % 100000);
        return out;
    }

    // Everything at rest: each track is one of what it may be, and the card holds what it has to.
    void look(bool swept = false) { // `swept`: saved or opened just now, when what an undo step named last goes too
        h->rest();
        for (unsigned t = 0; t < tracks; ++t) {
            const auto now = plays(t);
            story.push_back("    T" + std::to_string(t + 1) + " " + text(now));
            if (std::find(may[t].begin(), may[t].end(), now) == may[t].end()) {
                std::string list;
                for (const auto& m : may[t]) list += " [" + text(m) + "]";
                wrong("T" + std::to_string(t + 1) + " is " + text(now) + ", not" + list);
            }
            may[t] = {now};
        }
        if (h->c().edits.size() != done.size() || h->c().edits.redos() != undone.size()) wrong("another undo list than the model's");
        card();
        if (!swept) return;
        // Nothing of this build's own lies about that nothing names, once the print thread has come to it.
        for (unsigned n = 0; n < 5000 && !left_over().empty(); ++n) h->pass();
        if (const auto name = left_over(); !name.empty()) wrong(name + " is left over");
    }

    std::string left_over() {
        auto names = h->c().print_files_named();
        const auto on_card = prints_named_by(bytes_of(path(saved[at])));
        names.insert(names.end(), on_card.begin(), on_card.end());
        if (std::filesystem::exists(prints(saved[at])))
            for (const auto& e : std::filesystem::directory_iterator(prints(saved[at]))) {
                const auto name = e.path().filename().string();
                if (std::find(names.begin(), names.end(), name) == names.end() && bytes_of(e.path()).substr(0, 4096).find("hdslaveOS print") != std::string::npos)
                    return name;
            }
        return {};
    }

    std::map<unsigned, melodee::PrintRecord> records(const Saved& s) { // a frozen clip's each, by track * clips + clip
        const auto bytes = bytes_of(path(s));
        auto p = std::make_unique<melodee::Project>();
        auto b = std::make_unique<melodee::PatternBank>();
        melodee::PrintTable table;
        if (!melodee::load_project(std::vector<uint8_t>(bytes.begin(), bytes.end()), *p, *b, nullptr, nullptr, &table).empty()) wrong("no project " + s.name);
        std::map<unsigned, melodee::PrintRecord> out;
        for (const auto& r : table.records) if (table.freeze[r.track].plays(r.pattern)) out[r.track * clips + r.pattern] = r;
        return out;
    }

    // The projects on the card have the prints they are to play, and the player's own files are as they were.
    void card() {
        for (const auto& s : saved) {
            if (!s.there) continue;
            const auto list = records(s);
            for (unsigned t = 0; t < tracks; ++t)
                for (unsigned p = 0; p < clips; ++p) {
                    if (!s.at[t].frozen || !s.at[t].sound[p]) continue;
                    const auto r = list.find(t * clips + p);
                    if (r == list.end()) wrong(s.name + " names no print of T" + std::to_string(t + 1));
                    if (heard(prints(s) + r->second.file) != s.at[t].sound[p]) wrong(s.name + " lost its print of T" + std::to_string(t + 1) + ", " + r->second.file);
                }
        }
        for (const auto& [name, bytes] : others) { // or set aside for a print of that name, as a project was saved over this one
            bool there = false;
            for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(name).parent_path()))
                there |= (e.path() == name || e.path().filename().string().rfind("Replaced print ", 0) == 0) && bytes_of(e.path()) == bytes;
            if (!there) wrong("the player's " + name + " is gone");
        }
    }

    // What the project's file holds now it is written: of each track, one of what it may be.
    void written(const std::array<std::vector<Track>, tracks>& could) {
        auto& s = saved[at];
        s.there = true;
        s.older = false;
        const auto bytes = bytes_of(path(s));
        auto p = std::make_unique<melodee::Project>();
        auto b = std::make_unique<melodee::PatternBank>();
        melodee::PrintTable table;
        if (!melodee::load_project(std::vector<uint8_t>(bytes.begin(), bytes.end()), *p, *b, nullptr, nullptr, &table).empty()) wrong("no project " + s.name);
        const auto list = records(s);
        for (unsigned t = 0; t < tracks; ++t) {
            s.at[t] = {};
            s.at[t].frozen = table.freeze[t].frozen();
            if (!s.at[t].frozen) continue;
            for (unsigned p1 = 0; p1 < clips; ++p1) if (const auto r = list.find(t * clips + p1); r != list.end()) s.at[t].sound[p1] = heard(prints(s) + r->second.file);
            bool one = false;
            for (const auto& m : could[t]) {
                bool same = m.frozen; // a clip that plays live may have a record all the same: of a file that is not its own any more
                for (unsigned p1 = 0; p1 < clips; ++p1) same &= !m.sound[p1] || m.sound[p1] == s.at[t].sound[p1];
                if (!same) continue;
                one = true;
                for (unsigned p1 = 0; p1 < clips; ++p1) if (!m.sound[p1]) s.at[t].sound[p1] = 0;
                break;
            }
            if (!one) wrong("saved with T" + std::to_string(t + 1) + " " + text(s.at[t]));
        }
    }

    void opened() { // the project as it is on the card
        done.clear();
        undone.clear();
        for (unsigned t = 0; t < tracks; ++t) {
            Track now = saved[at].at[t];
            if (now.frozen) now.sound = filled(t, now.sound);
            may[t] = {now};
        }
    }
    void open(bool rest = true) {
        if (!h) h = make();
        h->open(path(saved[at])); // rests
        opened();
        if (rest) look(true);
    }

    // ---- an older build on the card, this one not running

    void older_build() {
        auto& s = saved[at];
        const bool saves = roll(2);
        story.back() += saves ? ", saves" : ", leaves it unsaved";
        const auto bytes = bytes_of(path(s));
        auto p = std::make_unique<melodee::Project>();
        auto b = std::make_unique<melodee::PatternBank>();
        melodee::PrintTable table;
        if (!melodee::load_project(std::vector<uint8_t>(bytes.begin(), bytes.end()), *p, *b, nullptr, nullptr, &table).empty()) wrong("no project");
        std::filesystem::create_directories(prints(s));
        std::map<std::string, uint64_t> wrote;
        for (unsigned t = 0; t < tracks; ++t) {
            if (!s.at[t].frozen) continue;
            for (unsigned q = 0; q < clips; ++q) {
                const auto own = melodee::print_file_name(t, q);
                const auto* r = table.find(t, q);
                if (r && s.at[t].sound[q] && roll(2)) { // it takes it as it is, or cannot print it
                    if (r->file == own) wrote.emplace(own, s.at[t].sound[q]);
                    continue;
                }
                // Printed as the clip is, or as the player there made it, or without its sample. Any sound does here that no clip
                // has, and no file before: one that was there once would be its own again.
                auto file = files.begin()->second;
                const size_t data = wav_chunk(file, "data") + 8;
                const float level = 0.1f + 0.0005f * float(others_written++ % 1500);
                for (size_t k = data; k + 4 <= file.size(); k += 4) { float v; std::memcpy(&v, file.data() + k, 4); v *= level; std::memcpy(file.data() + k, &v, 4); }
                write_file(prints(s) + own, file);
                const auto sound = heard(prints(s) + own);
                wrote[own] = sound;
                story.push_back("    writes " + own + " " + std::to_string(sound % 100000));
                if (!saves) continue;
                melodee::PrintRecord now;
                now.track = uint8_t(t); now.pattern = uint8_t(q); now.rate = 44100; now.file = own; now.hash = 1 + roll(1000);
                now.frames = now.pass = uint32_t(sound_of(file).size() / 8);
                table.put(now);
            }
        }
        if (saves) {
            const auto then = melodee::save_project(*p, *b, nullptr, &table);
            write_file(path(s), saved_by_older(std::string(then.begin(), then.end()), roll(3) != 0));
            s.older = true;
            for (unsigned t = 0; t < tracks; ++t)
                for (unsigned q = 0; q < clips; ++q) {
                    if (!s.at[t].frozen) continue;
                    const auto name = table.find(t, q)->file;
                    if (name == melodee::print_file_name(t, q)) { s.at[t].sound[q] = wrote[name]; continue; }
                    bool first = false; // of another clip's first take a file without a mark is that clip's, for all one knows
                    for (unsigned k = 0; k < tracks * clips; ++k) first |= name == melodee::print_file_name(k / clips, k % clips);
                    if (first && bytes_of(prints(s) + name).substr(0, 4096).find("hdslaveOS print") == std::string::npos) s.at[t].sound[q] = 0;
                }
            return;
        }
        for (unsigned t = 0; t < tracks; ++t) // a file it wrote is no other's print
            for (unsigned q = 0; q < clips; ++q) {
                const auto* r = table.find(t, q);
                if (!s.at[t].frozen || !r) continue;
                const auto now = wrote.find(r->file);
                if (now == wrote.end() || now->second == s.at[t].sound[q]) continue;
                s.at[t].sound[q] = s.older && r->file == melodee::print_file_name(t, q) ? now->second : 0;
            }
    }

    // ---- what the player does

    void freeze(unsigned t, bool rest) {
        const auto was = may[t].front();
        h->ask_freeze(melodee::PrintTail::Loop, false, t);
        const auto now = as_is(t);
        if (sample) {
            may[t] = {Track {true, now}};
        } else {
            may[t] = {was};
            if (now[0] && now[1]) may[t].push_back({true, now}); // where there is a print of just that
        }
        if (!rest && sample) may[t].push_back(was); // called off by what comes next
    }

    void trade(unsigned a, unsigned b) { std::swap(may[a], may[b]); }
    void restored(unsigned t, const Sounds& prints_then) { // a copy done, undone or done again: with the prints it had then
        for (auto& m : may[t]) if (m.frozen) m.sound = filled(t, prints_then);
    }

    bool step() {
        auto& c = h->c();
        const unsigned t = roll(tracks), what = roll(100);
        const auto name = [&](const char* text, unsigned a, int b = -1) {
            story.push_back(std::string(text) + " T" + std::to_string(a + 1) + (b >= 0 ? " T" + std::to_string(b + 1) : std::string()));
        };
        bool rest = roll(3) != 0;
        if (what < 26) {
            name(rest ? "freeze" : "freeze, at once", t);
            freeze(t, rest);
            if (rest) return true;
            // What cannot be told from outside when it lands ends here: moved, unfrozen, saved or left.
            const unsigned next = roll(4), u = (t + 1 + roll(tracks - 1)) % tracks;
            if (next == 0) { name("move", t, int(u)); melodee::move_track(c, t, u); trade(t, u); done.push_back({Step::Move, t, u}); undone.clear(); }
            if (next == 1) { name("unfreeze", t); h->unfreeze(t); may[t] = {Track {}}; }
            if (next == 2) save();
            if (next == 3) leave();
        } else if (what < 36) {
            name("unfreeze", t);
            h->unfreeze(t);
            may[t] = {Track {}};
        } else if (what < 48) {
            if (may[t].front().frozen) return false; // it asks first
            const unsigned p = roll(clips);
            const uint8_t v = uint8_t(30 + 10 * roll(9));
            if (c.patterns.at[t][p].events.front().velocity == v) return false;
            name("edit", t);
            c.edit_pattern(t, p, "Edit", [&] { c.patterns.at[t][p].events.front().velocity = v; c.sync_pattern(t, p); });
            done.push_back({Step::Edit, t, t});
            undone.clear();
        } else if (what < 53) {
            const uint8_t v = uint8_t(50 + 6 * roll(4));
            story.push_back("swing " + std::to_string(v));
            h->swing(v);
        } else if (what < 57) {
            const unsigned v = 3000 - 300 * roll(3);
            story.push_back("tempo " + std::to_string(v));
            c.project.tempo = uint16_t(v);
            c.send({melodee::Command::Type::Tempo, 0, 0, 0, int16_t(v)});
        } else if (what < 67) {
            const unsigned u = (t + 1 + roll(tracks - 1)) % tracks;
            name(rest ? "move" : "move, at once", t, int(u));
            melodee::move_track(c, t, u);
            trade(t, u);
            done.push_back({Step::Move, t, u});
            undone.clear();
            return rest;
        } else if (what < 73) {
            const unsigned u = (t + 1 + roll(tracks - 1)) % tracks;
            name("copy", t, int(u));
            Step s {Step::Copy, t, u};
            if (may[u].front().frozen) s.before = may[u].front().sound;
            melodee::copy_track(c, t, u);
            restored(u, {});
            done.push_back(s);
            undone.clear();
        } else if (what < 85) {
            const bool back = roll(3) != 0;
            auto& from = back ? done : undone;
            auto& to = back ? undone : done;
            if (from.empty()) return false;
            Step s = from.back();
            if (s.kind == Step::Edit && may[s.a].front().frozen) return false; // it asks first
            story.push_back(std::string(back ? "undo" : "redo") + (s.kind == Step::Edit ? " edit" : s.kind == Step::Move ? " move" : " copy") + (rest ? "" : ", at once"));
            const Sounds now = may[s.b].front().frozen ? may[s.b].front().sound : Sounds {};
            if (s.kind == Step::Copy) (back ? s.after : s.before) = now;
            back ? c.undo() : c.redo();
            if (s.kind == Step::Move) trade(s.a, s.b);
            if (s.kind == Step::Copy) restored(s.b, back ? s.before : s.after);
            from.pop_back();
            to.push_back(s);
            return rest || s.kind == Step::Copy;
        } else if (what < 91) save();
        else if (what < 93) {
            story.push_back("save as " + saved[1 - at].name);
            const auto could = may;
            CardFault card; // a slow one: the player goes on before the new project has its prints
            const bool goes_on = roll(2);
            if (goes_on) card.slow = 60;
            else if (const auto& all = c.prints.records; !all.empty() && errors() % 3 == 0) { // or one that cannot read a print
                card.file = prints(saved[at]) + all[errors() % all.size()].file;
                story.push_back("  (cannot read " + std::filesystem::path(card.file).filename().string() + ")");
            }
            c.save_project_to(path(saved[1 - at]), saved[1 - at].there);
            at = 1 - at;
            if (goes_on) {
                const unsigned u = (t + 1 + roll(tracks - 1)) % tracks;
                name("move", t, int(u));
                melodee::move_track(c, t, u);
                trade(t, u);
                done.push_back({Step::Move, t, u});
                undone.clear();
            }
            h->rest();
            if (card.hits() && c.project_path == path(saved[1 - at])) { // over the other one: refused, and that is as it was
                story.push_back("  refused");
                at = 1 - at;
                return true;
            }
            written(could);
            const bool lacks = card.hits();
            card.file.clear();
            if (lacks) save(); // brings it along
        } else leave();
        return true;
    }

    void save() {
        story.push_back("save " + saved[at].name);
        const auto could = may;
        h->save();
        written(could);
    }

    void leave() { // without a save, and back: here, after an older build, or with the sample gone or back
        const unsigned how = roll(6);
        if (saved[1 - at].there && roll(4) == 0) at = 1 - at;
        story.push_back("open " + saved[at].name);
        if (how < 4) h.reset();
        if (how == 0 || how == 1) { story.back() += " after an older build"; older_build(); }
        if (how == 2 || how == 3) { sample = !sample; away(!sample); story.push_back(sample ? "  with its sample" : "  without its sample"); }
        open(false);
    }

    void run(unsigned steps) {
        others[prints(saved[0]) + "Track 3 B4.wav"] = "not a print";
        others[prints(saved[0]) + "Track 2 A1 2.wav"] = "nor this";
        others[prints(saved[0]) + "Track 2 B1 2.wav.part"] = "nor this";
        std::filesystem::create_directories(prints(saved[0]));
        for (const auto& [name, bytes] : others) write_file(name, bytes);
        open();
        h->c().project.tempo = 3000; // short ones
        h->c().send({melodee::Command::Type::Tempo, 0, 0, 0, 3000});
        save();
        for (unsigned n = 0; n < steps; ++n) {
            while (story.size() > 400) story.erase(story.begin(), story.begin() + 100);
            story.push_back("-- " + std::to_string(n));
            if (step()) look(story.back().compare(0, 4, "save") == 0 || story.back().compare(0, 4, "open") == 0);
        }
        save();
        look(true);
        h.reset();
        if (!sample) away(false);
    }
};
