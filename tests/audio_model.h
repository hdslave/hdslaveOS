// SPDX-License-Identifier: AGPL-3.0-only
// hdslaveOS: long random runs of what a player does with recordings and projects, on a card that fills up, fails and is
// slow, against a plain model of it (user_presets.cpp, mode prints-audio-SEED-STEPS). A take is the only copy of what was
// recorded, so the model knows one thing: which recording each clip plays, in the open project, at every step of its undo
// and in each project on the card. Every recording has a level of its own: a file, or what is heard, says which one it is.
//
// After each step, with nothing on its way any more:
// - what the open project's clips play is their own recording,
// - so are the takes beside each project's file, by the names it gives them: there, or not come along and the player told,
// - so with the one sample each project plays: there are three, all of one name, each with a level of its own,
// - a save that did not end well is told, and the project is still to save; one that did leaves no message behind,
// - a recording lies beside the project as it surely was on the card when it began, under a number that was free there and
//   beside the one a save on its way takes it to,
// - and nothing half done lies about.
#pragma once
#include "card_fault.h"
#include "melodee/model/audio_track.h"
#include "melodee/model/project_file.h"
#include "melodee/shell/delete_jobs.h"
#include "melodee/shell/project_samples.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <dirent.h>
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

template <typename House> struct AudioModel {
    static constexpr unsigned track = 4, clips = 4;
    using Clips = std::array<unsigned, clips>; // each one's recording, 0: none
    struct Saved { // a project on the card
        Clips at {};
        unsigned pad = 0;        // the sample it plays
        std::set<unsigned> told; // recordings that did not come along with it, and the player was told
        bool pad_told = false;   // so of its sample
    };

    std::string folder;
    std::function<std::unique_ptr<House>()> make;
    std::mt19937 dice;
    std::unique_ptr<House> h;
    std::map<std::string, Saved> saved; // by name
    std::string open;                   // the one open, "": it has no file
    std::string home;                   // and as it is on the card, while saves of it are on their way
    Clips now {};
    unsigned pad = 0;
    bool pad_lost = false;
    std::function<std::string(unsigned)> sample; // where each of the three is on the card
    std::set<unsigned> absent;          // recordings that were not there as it was opened
    std::vector<std::pair<Clips, Clips>> done, undone; // before and after each step
    std::map<unsigned, unsigned> number; // each recording's take
    unsigned recorded = 0;
    double in_gain = 0, out_gain = 0;   // from a recording's level to its file's, and to what is heard
    bool changed = false;               // since the last save that was asked for with nothing on its way
    bool unread = false;                // the card could not read one of the files as the last save was asked for
    std::string stale;                  // said at the end: what else goes wrong says more
    std::set<std::string> said;
    std::vector<std::string> story;

    AudioModel(std::string folder_, std::function<std::string(unsigned)> sample_, std::function<std::unique_ptr<House>()> make_, unsigned seed)
        : folder(std::move(folder_)), make(std::move(make_)), dice(seed), sample(std::move(sample_)) {}
    static double sample_level(unsigned n) { return 0.2 * (n + 1); }

    unsigned roll(unsigned n) { return unsigned(dice() % n); }
    void tell(const std::string& what) { story.push_back(what); }
    [[noreturn]] void wrong(const std::string& what) {
        std::string text = what + "\n";
        for (const auto& s : story) text += "  " + s + "\n";
        throw std::runtime_error(text + what);
    }
    std::string path(const std::string& name) const { return folder + "/" + name + ".mldp"; }
    static std::string text(const Clips& c) {
        std::string out;
        for (unsigned r : c) out += (out.empty() ? "" : " ") + (r ? "r" + std::to_string(r) : std::string("-"));
        return out;
    }

    // ---- levels

    static double level(unsigned recording) { return 0.01 * std::pow(1.04, recording); }
    static unsigned recording_of(double heard) { // 0: silence, or none of them
        if (heard < 0.005) return 0;
        const double n = std::log(heard / 0.01) / std::log(1.04), whole = std::round(n);
        return whole >= 1 && std::fabs(n - whole) < 0.3 ? unsigned(whole) : 9999;
    }
    double in_file(const std::string& file) { // the level it holds, 0: no such file, or not whole
        melodee::SampleData wav;
        if (!std::filesystem::is_regular_file(file) || !melodee::read_wav(file, wav).empty() || wav.left.size() < 6000) return 0;
        double sum = 0;
        for (uint32_t f = 2000; f < 6000; ++f) sum += double(wav.left[f]) * wav.left[f];
        return std::sqrt(sum / 4000 * 2);
    }
    void settle(unsigned passes) { for (unsigned n = 0; n < passes; ++n) pass(); }
    double pass() {
        h->pass();
        said.insert(h->notice());
        double sum = 0;
        for (auto x : h->audio) { const double v = double(x) / 2147483648.0; sum += v * v; }
        return sum / double(h->audio.size());
    }
    void until(const char* what, const std::function<bool()>& ready) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(300); // a disk that others write to too
        while (!ready()) {
            if (std::chrono::steady_clock::now() > end) wrong(std::string("not within the time: ") + what + ", notice '" + h->notice() + "'");
            pass();
        }
    }
    double heard(unsigned clip) {
        auto& c = h->c();
        h->host->send({melodee::Command::Type::Stop});
        settle(6);
        c.project.tracks[track].pattern = uint8_t(clip);
        h->host->send({melodee::Command::Type::Pattern, uint8_t(track), 0, 0, int16_t(clip)});
        settle(2);
        h->host->send({melodee::Command::Type::Play});
        settle(8);
        double sum = 0;
        for (int n = 0; n < 16; ++n) sum += pass();
        h->host->send({melodee::Command::Type::Stop});
        settle(4);
        return std::sqrt(sum / 16 * 2);
    }

    // ---- what has to be

    void plays(unsigned clip, const char* when) {
        const unsigned want = absent.count(now[clip]) ? 0 : now[clip];
        const auto& region = h->c().patterns.at[track][clip].audio;
        if (region.take != (now[clip] ? number[now[clip]] : 0))
            wrong("clip " + std::to_string(clip + 1) + " names take " + std::to_string(region.take) + ", not its recording r" + std::to_string(now[clip]) + ", " + when);
        unsigned got = 9999;
        for (unsigned tries = 0; tries < 12 && got != want; ++tries) { // its takes are made ready on a thread of their own
            const double out = heard(clip);
            if (want && !out_gain && out > 0.001) out_gain = out / level(want);
            got = out_gain ? recording_of(out / out_gain) : 0;
            if (got != want) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        if (got != want) wrong("clip " + std::to_string(clip + 1) + " plays r" + std::to_string(got) + ", not r" + std::to_string(want) + ", " + when + lies(want));
    }
    std::string lies(unsigned recording) { // where a file holds it
        std::string out;
        for (const auto& at : all()) {
            const std::string file = at.string();
            if (at.extension() != ".wav" || file.find(" Audio/") == std::string::npos || recording_of(in_file(file) / in_gain) != recording) continue;
            out += (out.empty() ? "; it is in " : ", ") + at.lexically_relative(folder).string();
        }
        return out.empty() ? "; it is nowhere" : out;
    }
    void all_play(const char* when) { for (unsigned p = 0; p < clips; ++p) plays(p, when); }
    int sample_at(const std::string& file) { // which one it is, -1: none
        const double held = in_file(file);
        return held > 0.1 ? int(std::lround(held / 0.2)) - 1 : -1;
    }
    void look() {
        const std::string mine = h->c().project.samples[0].path;
        if (sample_at(mine) != int(pad) && !pad_lost) wrong("the open project's sample is not at " + mine);
        for (const auto& [name, s] : saved) {
            std::ifstream in(path(name), std::ios::binary);
            const std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(in), {});
            auto project = std::make_unique<melodee::Project>();
            auto bank = std::make_unique<melodee::PatternBank>();
            if (bytes.empty() || !melodee::load_project(bytes, *project, *bank).empty()) wrong(name + " is not there");
            melodee::samples_in_project_now(*project, path(name)); // as it opens
            const std::string its = project->samples[0].path;
            if (const int got = sample_at(its); got != int(s.pad) && !s.pad_told)
                wrong(name + " plays sample " + std::to_string(got) + ", not " + std::to_string(s.pad) + ": " + its);
            for (unsigned p = 0; p < clips; ++p) {
                const unsigned r = s.at[p], take = bank->at[track][p].audio.take;
                if (take != (r ? number[r] : 0)) wrong(name + "'s clip " + std::to_string(p + 1) + " names take " + std::to_string(take) + ", not r" + std::to_string(r));
                if (!r) continue;
                const std::string file = folder + "/" + name + " Audio/" + melodee::audio_take_name(take);
                const double held = in_file(file);
                const unsigned got = held > 0 ? recording_of(held / in_gain) : 0;
                if (got == r || (!got && !std::filesystem::exists(file) && s.told.count(r))) continue;
                wrong(name + "'s " + melodee::audio_take_name(take) + (got ? " is r" + std::to_string(got) : std::string(" is gone")) + ", not r" + std::to_string(r) + lies(r));
            }
        }
        for (const auto& at : all()) {
            const auto end = at.extension().string();
            if (end == ".part" || end == ".copying" || end == ".new") wrong("left lying: " + at.filename().string());
        }
    }

    static std::vector<std::string> files(const std::string& in) { // its names, whatever a CardFault does to readdir(), or another thread to them
        std::vector<std::string> out;
        dirent** list = nullptr;
        const int count = ::scandir(in.c_str(), &list, nullptr, nullptr);
        for (int n = 0; n < count; ++n) {
            if (const std::string name = list[n]->d_name; name != "." && name != "..") out.push_back(name);
            std::free(list[n]);
        }
        std::free(list);
        return out;
    }
    std::vector<std::filesystem::path> all() const { // the projects, their folders and what is in those
        std::vector<std::filesystem::path> out;
        for (const auto& one : files(folder)) {
            out.push_back(folder + "/" + one);
            for (const auto& file : files(folder + "/" + one)) out.push_back(folder + "/" + one + "/" + file);
        }
        return out;
    }
    bool copying() const {
        const auto there = all();
        return std::any_of(there.begin(), there.end(), [](const auto& at) { return at.string().find(".copying") != std::string::npos; });
    }

    // ---- what the player does

    struct Out { uint32_t number; std::string to; Clips at; unsigned pad; }; // a save on its way
    std::vector<Out> out;
    std::set<std::string> renamed; // while they are: a save to such a name goes with the project that had it
    void step(const Clips& next) { done.push_back({now, next}); undone.clear(); now = next; }

    std::string beside() { // the project the open one surely is on the card, "": none yet
        std::string at = home;
        for (const auto& s : out) for (const auto& e : h->c().saves_ended) if (e.number == s.number && e.refused == melodee::SaveRefusal::None) at = s.to;
        return at;
    }
    std::set<unsigned> numbers(const std::string& name) { // the takes that lie beside it, whole or not
        std::set<unsigned> out;
        for (const auto& file : files(folder + "/" + name + " Audio")) {
            const auto end = file.find(".wav");
            if (const unsigned take = end == std::string::npos ? 0 : melodee::audio_take_of(file.substr(0, end + 4))) out.insert(take);
        }
        return out;
    }
    bool record(unsigned clip) {
        auto& c = h->c();
        const unsigned next = recorded + 1;
        h->host->send({melodee::Command::Type::Stop});
        settle(4);
        c.ui.track = uint8_t(track);
        c.project.tracks[track].pattern = uint8_t(clip);
        h->host->send({melodee::Command::Type::Pattern, uint8_t(track), 0, 0, int16_t(clip)});
        pass();
        const std::string at = beside().empty() ? open : beside();
        auto there = numbers(at);
        if (!out.empty() && std::none_of(c.saves_ended.begin(), c.saves_ended.end(), [&](const auto& e) { return e.number == out.back().number; }))
            there.merge(numbers(out.back().to)); // and where the last save on its way takes it
        if (!c.record_audio(track)) return false;
        h->tone = level(next);
        h->host->send({melodee::Command::Type::Play});
        until("a take", [&] { return h->host->audio_take().running(); });
        settle(40 + roll(30));
        c.end_audio(true);
        until("the take written", [&] { return c.audio_take_track < 0; });
        h->tone = 0;
        h->host->send({melodee::Command::Type::Stop});
        settle(4);
        const auto& region = c.patterns.at[track][clip].audio;
        tell("record r" + std::to_string(next) + " into clip " + std::to_string(clip + 1) + ": take " + std::to_string(region.take));
        for (const auto& [r, take] : number) if (r == now[clip] && take == region.take) wrong("the recording did not land: '" + h->notice() + "'");
        const auto lies_in = c.files.of(melodee::audio_take_name(region.take), {});
        if (lies_in.empty() || lies_in.front() != folder + "/" + at + " Audio") wrong("it lies in " + (lies_in.empty() ? "no folder" : lies_in.front()) + ", not beside " + at);
        if (there.count(region.take)) wrong("its number was taken");
        number[next] = region.take;
        ++recorded;
        Clips to = now;
        to[clip] = next;
        step(to);
        return true;
    }
    bool edit() {
        auto& c = h->c();
        const unsigned a = roll(clips), b = roll(clips);
        Clips to = now;
        to[a] = b == a ? 0 : now[b];
        if (to == now) return false;
        tell(b == a ? "erase clip " + std::to_string(a + 1) : "copy clip " + std::to_string(b + 1) + " to " + std::to_string(a + 1));
        c.edit_pattern(track, a, "Edit", [&] {
            c.patterns.at[track][a].audio = b == a ? melodee::AudioRegion {} : c.patterns.at[track][b].audio;
            c.sync_pattern(track, a);
        });
        step(to);
        return true;
    }
    bool load() { // another sample onto its pad
        const unsigned next = roll(3);
        if (next == pad) return false;
        tell("sample " + std::to_string(next));
        auto& c = h->c();
        std::snprintf(c.project.samples.edit(0).path, sizeof(melodee::SampleRef::path), "%s", sample(next).c_str());
        c.dirty = true;
        pad = next;
        pad_lost = false;
        return true;
    }
    void fresh() { // NEW, with an audio track and the pad again
        tell("new project");
        pad = roll(3);
        auto project = std::make_unique<melodee::Project>();
        auto bank = std::make_unique<melodee::PatternBank>();
        fill(*project, *bank, sample(pad));
        h->c().switch_to(*project, *bank, {});
        settle(20);
        open.clear();
        home.clear();
        now = {};
        pad_lost = false;
        absent.clear();
        done.clear();
        undone.clear();
    }
    static void fill(melodee::Project& p, melodee::PatternBank& b, const std::string& file) { // what each project here starts as
        p.tempo = 3000; // short ones
        melodee::load_sound(p.tracks[0], melodee::EngineKind::Sampler, 0);
        p.tracks[0].pads[0].sample = 0;
        auto& ref = p.samples.edit(0);
        std::snprintf(ref.path, sizeof(ref.path), "%s", file.c_str());
        std::snprintf(ref.name, sizeof(ref.name), "Long");
        ref.frames = 22050;
        melodee::load_sound(p.tracks[track], melodee::EngineKind::Audio, 0);
        for (unsigned n = 0; n < clips; ++n) b.at[track][n].length = 16 * melodee::sixteenth_ticks;
    }
    bool undo(bool back) {
        auto& from = back ? done : undone;
        if (from.empty()) return false;
        tell(back ? "undo" : "redo");
        back ? h->c().undo() : h->c().redo();
        const auto s = from.back();
        from.pop_back();
        (back ? undone : done).push_back(s);
        now = back ? s.first : s.second;
        return true;
    }
    std::string page() { // what the Project page says
        melodee::ProjectStore::View v;
        h->store->view(v);
        said.insert(v.message);
        return v.message;
    }
    void ask(const std::string& name) { // SAVE, or SAVE AS: over another project that is there
        page(); // of the save before
        const bool replace = name != open && std::filesystem::exists(path(name));
        tell((name == open ? "save " : replace ? "save over " : "save as ") + name + " [" + text(now) + "]");
        changed = h->c().dirty || (changed && !out.empty());
        const bool moving = h->store->moving();
        const uint32_t number = h->c().save_project_to(path(name), replace);
        if (!number && moving) { tell("  still moving"); return; }
        if (!number) wrong("no save");
        out.push_back({number, name, now, pad});
        open = name;
    }
    void ends() { // the saves on their way have ended
        until("saved", [&] { return !h->c().file_save_out() && !h->store->moving(); });
        settle(12);
        std::string last;
        bool well = false;
        bool lacks = unread; // a take of the project is missing: that is said with each save, of the clips as they were then
        const std::string message = page();
        for (const auto& s : out) {
            lacks = lacks || std::any_of(s.at.begin(), s.at.end(), [&](unsigned r) { return absent.count(r) > 0; });
            const melodee::SaveEnd* end = nullptr;
            for (const auto& e : h->c().saves_ended) if (e.number == s.number) end = &e;
            if (!end) wrong("a save that never ended");
            well = end->refused == melodee::SaveRefusal::None && end->left.empty();
            tell("  " + s.to + (well ? " saved" : end->refused == melodee::SaveRefusal::None ? " saved, " + end->left : " refused"));
            if (end->refused != melodee::SaveRefusal::None) continue;
            last = s.to;
            auto& there = saved[s.to];
            there.at = s.at;
            there.pad = s.pad;
            there.told.clear();
            there.pad_told = pad_lost || (end->all_left.find("sample") != std::string::npos && said.count(end->all_left));
            for (unsigned r : s.at) {
                if (!r) continue;
                const bool came = std::filesystem::exists(folder + "/" + s.to + " Audio/" + melodee::audio_take_name(number[r]));
                if (!came && (absent.count(r) || (end->left.find("not copied") != std::string::npos && (said.count(end->left) || said.count(end->all_left))))) there.told.insert(r);
            }
        }
        if (out.empty()) return;
        out.clear();
        const std::string is = h->c().project_path;
        open = is.empty() ? "" : std::filesystem::path(is).stem().string();
        if (!well && changed && !h->c().dirty) wrong("a save that did not end well, and the project counts as saved");
        if (well && last != open) wrong("saved as " + last + ", open is " + open);
        home = open;
        lacks = lacks || std::any_of(now.begin(), now.end(), [&](unsigned r) { return absent.count(r) > 0; }); // or are by now
        if (well && stale.empty() && ((message.find("take") != std::string::npos && !(lacks && message.find("missing") != std::string::npos)) || message.find("not save") != std::string::npos)) stale = "the Project page still says '" + message + "' after " + story.back();
    }
    std::string any(bool there) { // a project's name: one on the card, or any
        std::vector<std::string> names;
        if (there) for (const auto& [name, s] : saved) names.push_back(name);
        else names = {"K", "L", "M"};
        return names[roll(unsigned(names.size()))];
    }
    void save(bool as) {
        std::string name = as ? any(false) : open;
        if (name.empty()) name = any(false);
        CardFault fault;
        const unsigned how = roll(8);
        fault.under = folder;
        if (how == 0) { fault.room = int64_t(roll(400)) * 1000; tell("(room for " + std::to_string(fault.room / 1000) + " kB)"); }
        if (how == 1 || how == 2) {
            std::vector<std::string> takes;
            for (const auto& e : std::filesystem::directory_iterator(folder)) {
                if (!e.is_directory() || e.path().filename().string().find(" Audio") == std::string::npos) continue;
                if (how == 2) takes.push_back(e.path().string());
                else for (const auto& t : std::filesystem::directory_iterator(e.path())) takes.push_back(t.path().string());
            }
            std::sort(takes.begin(), takes.end());
            if (!takes.empty()) (how == 2 ? fault.folder : fault.file) = takes[roll(unsigned(takes.size()))];
            if (!takes.empty()) tell("(cannot read " + std::filesystem::path(how == 2 ? fault.folder : fault.file).lexically_relative(folder).string() + ")");
        }
        unread = !fault.file.empty();
        const bool held = roll(2);
        if (held) fault.hold(int(roll(16)));
        ask(name);
        if (held) {
            until("held back, or done", [&] { return fault.holding() || !h->c().file_save_out(); });
            tell(fault.holding() ? "  held back" : "  (done already)");
            for (unsigned n = 1 + roll(3); n; --n) {
                const unsigned what = roll(12);
                if (what < 5) record(roll(clips));
                else if (what < 6) undo(true);
                else if (what < 7) undo(false);
                else if (what < 8) roll(2) ? edit() : load();
                else if (what < 9) { if (const auto to = roll(2) ? any(false) : open; !renamed.count(to)) ask(to); }
                else if (what < 10) remove();
                else if (what < 11) rename();
                else if (h->c().file_save_out()) plays(roll(clips), "while it is saved");
                pass();
            }
            tell("  let go");
            fault.release();
        }
        ends();
        if (how == 1 || how == 2) h->c().audio_stale = 0xffff; // the card is read again: as the project opened again
        renamed.clear();
    }
    void leave(const std::string& name) {
        tell("open " + name);
        h->c().project_path.clear(); // so one opened again is told apart
        h->store->load(path(name));
        opened(name);
    }
    void opened(const std::string& name) {
        until("opened", [&] { return h->c().project_path == path(name) && !h->shell->ui().loading; });
        settle(20);
        open = home = name;
        now = saved.at(name).at;
        pad = saved.at(name).pad;
        pad_lost = saved.at(name).pad_told && sample_at(h->c().project.samples[0].path) != int(pad);
        absent.clear();
        for (unsigned r : saved.at(name).told) if (!std::filesystem::exists(folder + "/" + name + " Audio/" + melodee::audio_take_name(number[r]))) absent.insert(r);
        done.clear();
        undone.clear();
    }
    bool remove() {
        const std::string name = any(true);
        if (name == open || saved.size() < 2 || melodee::project_in_use(h->c(), path(name))) return false;
        for (const auto& s : out) if (s.to == name) return false; // about to be there again
        tell("delete " + name);
        h->store->remove(path(name));
        saved.erase(name);
        settle(10);
        return true;
    }
    bool rename() {
        const std::string name = any(true);
        for (const auto& s : out) if (s.to == name) return false;
        unsigned n = 1;
        const auto taken = [&](const std::string& to) { // or what is left of one the card could not delete whole
            return saved.count(to) || std::filesystem::exists(path(to)) || std::filesystem::exists(folder + "/" + to + " Audio") || std::filesystem::exists(folder + "/" + to + " Samples");
        };
        while (taken("R" + std::to_string(n))) ++n;
        const std::string to = "R" + std::to_string(n);
        for (const auto& s : out) if (s.to == to) return false;
        tell("rename " + name + " to " + to);
        h->store->rename(path(name), to);
        saved[to] = saved[name];
        saved.erase(name);
        renamed.insert(name);
        if (open == name) open = to;
        if (home == name) home = to;
        if (out.empty()) until("renamed", [&] { return !h->store->moving(); });
        settle(10);
        return true;
    }
    bool copy() {
        const std::string name = any(true);
        if (saved.size() > 5 || std::filesystem::exists(path(name + " copy"))) return false;
        tell("duplicate " + name);
        h->store->duplicate(path(name));
        saved[name + " copy"] = saved[name];
        until("duplicated", [&] { return std::filesystem::exists(path(name + " copy")) && !copying(); });
        settle(10);
        return true;
    }

    void run(unsigned steps) {
        h = make();
        opened("K");
        h->serve(true);
        for (unsigned n = 0; n < steps && recorded < 90; ++n) {
            tell("-- " + std::to_string(n) + "  " + (open.empty() ? "no file" : open) + " [" + text(now) + "]");
            said.clear();
            const unsigned what = roll(100);
            bool any_done = true;
            if (what < 30) { any_done = record(roll(clips)); settle(4); }
            else if (what < 42) any_done = undo(true);
            else if (what < 48) any_done = undo(false);
            else if (what < 54) any_done = edit();
            else if (what < 56) any_done = load();
            else if (what < 64) save(false);
            else if (what < 84) save(true);
            else if (what < 88) leave(any(true));
            else if (what < 90) fresh();
            else if (what < 94) any_done = remove();
            else if (what < 97) any_done = rename();
            else any_done = copy();
            if (!any_done) continue;
            settle(6);
            if (!in_gain && recorded) {
                for (const auto& at : all()) // one recorded as a SAVE AS was on its way lies in the project before
                    if (at.filename() == melodee::audio_take_name(number[1])) in_gain = std::max(in_gain, in_file(at.string()) / level(1));
                if (!(in_gain > 0)) wrong("the first recording is not there");
            }
            if (in_gain) look();
            if (what >= 56) all_play("after it");
            else plays(roll(clips), "after it");
        }
        story.push_back("-- the end");
        while (undo(true)) { settle(6); all_play("undone"); }
        while (undo(false)) { settle(6); all_play("done again"); }
        for (std::vector<std::string> names; names.empty();) {
            for (const auto& [name, s] : saved) names.push_back(name);
            for (const auto& name : names) { leave(name); all_play("opened"); look(); }
        }
        h.reset();
        if (!stale.empty()) wrong(stale);
    }
};
