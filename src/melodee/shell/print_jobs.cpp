// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/context.h"
#include "melodee/engine/engine_host.h"
#include "melodee/engine/print_player.h"
#include "melodee/plugin/plugin_rack.h"
#include "melodee/plugin/plugin_sleep.h"
#include "melodee/shell/chain_notes.h"
#include "melodee/shell/print_engine.h"
#include "melodee/shell/project_store.h"
#include "melodee/shell/sample_library.h"
#include <filesystem>

// Freeze plan F2a: prints asked for (for now by `melodee-print`, before any page has them) and their records kept.
namespace melodee {

void Context::print(const PrintAsk& ask) {
    if (ask.mode == PrintAsk::Freeze) { freeze(ask); return; } // freeze plan F2b, `melodee-freeze` and `melodee-unfreeze`
    if (ask.mode == PrintAsk::Unfreeze) { unfreeze(ask.track); return; }
    if (ask.mode == PrintAsk::AutoSample) {
        if (ask.check) { if (!autosample_check(ask.track, ask.sampling)) notice(ui::Icon::Ban, "Print busy"); }
        else autosample(ask.track, ask.sampling, ask.probe_first);
        return;
    }
    if (!printer) return;
    if (project_path.empty()) { printer->note("save the project first: its prints go beside its file"); return; }
    const unsigned t = ask.track % track_count;
    PrintJob job;
    job.project_path = project_path;
    job.track = t;
    job.content = track_content[t];
    job.tap = ask.tap;
    job.tail = ask.tail;
    const ClipSet printable = clips_to_print(project, patterns, t);
    for (unsigned p = 0; p < pattern_count; ++p)
        if (has_clip(ask.all ? printable : ask.patterns, p)) job.patterns.push_back(uint8_t(p));
    bool none = !ask.all;
    for (auto bits : ask.patterns) none &= bits == 0;
    if (none) job.patterns.push_back(project.tracks[t].pattern); // the one it plays
    if (job.patterns.empty()) { printer->note("track " + std::to_string(t + 1) + " has no clip with notes"); return; }
    job.project = std::make_unique<Project>(project);
    if (ui.chop_sample < sample_slots && ui.slices.count) job.project->chops.edit(ui.chop_sample).slices = ui.slices; // slice hits as Chop has them (issue 24)
    job.bank = std::make_unique<PatternBank>(patterns);
    if (plugins) job.states = plugins->states();
    if (library) job.card_top = library->card();
    prints.use_rate(unsigned(std::lround(dsp::sample_rate())));
    job.known = prints;
    job.names = print_files_named();
    if (!printer->start(std::move(job))) printer->note("busy: a print is under way");
}

std::array<uint64_t, (pattern_count + 63) / 64> Context::freezable(unsigned track) const {
    const unsigned t = track % track_count;
    ClipSet bits {};
    for (unsigned p = 0; p < pattern_count; ++p)
        if (clip_can_print(project, t, p, !patterns.at[t][p].empty())) bits[p / 64] |= uint64_t(1) << (p % 64);
    return bits;
}

bool Context::freeze(const PrintAsk& ask) {
    if (!printer) return false;
    const unsigned t = ask.track % track_count;
    const auto& tr = project.tracks[t];
    if (clock_thawing & (1u << t)) { notice(ui::Icon::Ban, "Track " + std::to_string(t + 1) + " thawing"); return false; }
    if (project_path.empty()) { printer->note("save the project first: its prints go beside its file"); return false; }
    if (!tr.used() || tr.engine == EngineKind::Midi) { printer->note("track " + std::to_string(t + 1) + " has no sound to freeze"); return false; }
    if (tr.engine == EngineKind::Sampler) // a print holds the kit, not pads sent to submixes
        for (const auto& pad : tr.pads)
            if (pad.used() && pad.out) { printer->note("track " + std::to_string(t + 1) + " has pads sent to submixes: set them to KIT to freeze it"); return false; }
    TrackFreeze f;
    f.state = ask.deep ? FreezeState::Deep : FreezeState::Frozen;
    f.tap = ask.deep ? PrintTap::PostFx : ask.tap; // freeze plan F2d: the chain's plug-ins go too, so the print holds them
    f.tail = ask.tail;
    bool none = !ask.all;
    for (auto bits : ask.patterns) none &= bits == 0;
    // A deep freeze: the whole track, as nothing of it plays live. A clip that prints only when picked (freezable()),
    // when it is; a deep freeze naming none keeps those frozen now.
    bool named = false;
    for (auto bits : ask.patterns) named |= bits != 0;
    const ClipSet printable = clips_to_print(project, patterns, t), can = freezable(t);
    for (unsigned p = 0; p < pattern_count; ++p) {
        const bool picked = has_clip(ask.patterns, p) || (ask.deep && !named && pattern_frozen(t, p));
        if (has_clip(printable, p) ? none || ask.all || ask.deep || picked : picked && has_clip(can, p)) f.set(p, true);
    }
    bool any = false;
    for (auto bits : f.patterns) any |= bits != 0;
    if (!any) { printer->note("track " + std::to_string(t + 1) + " has no clip with notes to freeze"); return false; }
    keep_take(t); // once nothing refuses the freeze: a refused one changes nothing, the take's undo step included
    added_prints[t] = {};
    ClipSet again = f.patterns;
    for (size_t n = 0; n < again.size(); ++n) again[n] &= ~ask.untouched[n];
    request_freeze(t, f, again);
    return true;
}

// What is being written into track `t` is kept before its clips are frozen: frozen, the end of a knob's turn or of a take
// would put them back as they were before it (edit_gate()). What Seq Record wrote so far is one step; it stays on, for the
// clips not frozen.
void Context::keep_take(unsigned t) {
    close_gesture(); // a pot's turns and a held pad's step just before: steps of their own, as undo() keeps them
    close_hold(hold.pad);
    if (!ui.recording || !take_edit) return;
    const auto& muted = take_edit->patterns_before;
    if (take_track != int(t) && std::none_of(muted.begin(), muted.end(), [&](const Edit::PatternAt& k) { return k.track == t; })) return;
    if (free_take.track == int(t) && !free_take.audio) end_free(); // a Free clip's length, in the take
    const unsigned of = take_edit->track;
    const int clip = take_edit->pattern;
    const bool song = take_edit->song_before != nullptr;
    commit_edit(std::move(*take_edit));
    take_edit = std::make_unique<Edit>(begin_edit("Take", of, clip, song));
}

void Context::request_freeze(unsigned t, const TrackFreeze& selection, const ClipSet& again) {
    const uint32_t bit = 1u << t;
    finish_freeze_sheet(t);
    if (++freeze_serial[t] == 0) ++freeze_serial[t]; // zero means no active pack in the engine
    freeze_requested[t] = selection;
    freeze_again[t] = again;
    if (!held_prints[t].empty()) { held_prints[t].clear(); prints_sweep = true; } // one asked for before did not take over
    freeze_waiting |= bit;
    unfreeze_waiting &= ~bit;
    thawing &= ~bit;
    clock_thawing &= ~bit;
    clock_live_waiting &= ~bit;
}

void Context::finish_freeze_sheet(unsigned t) {
    auto& sheet = ui.print_sheet;
    if (!sheet.printing || sheet.track != t || sheet.serial != freeze_serial[t]) return;
    sheet.printing = false;
    if (ui.page == PageId::Print) back();
}

void Context::cancel_freeze_request(unsigned t) {
    finish_freeze_sheet(t);
    freeze_requested[t] = {};
    freeze_waiting &= ~(1u << t);
}

void Context::reject_freeze(unsigned t, const std::string& error, bool nothing) {
    const uint32_t bit = 1u << t;
    bool live = false; // nothing of it plays, and it stays frozen in the project
    // hdslaveOS: the player's freeze came while the track's prints were taken up again (it was moved, or its content came
    // back): refused, it leaves them to be taken up as before.
    const bool resumes = (freeze_restoring & bit) && !nothing && freeze_again[t] != ClipSet {};
    if ((freeze_restoring & bit) && !resumes) {
        // A project or track load dropped the old pack, so there is no old audio to keep.
        freeze_restoring &= ~bit;
        deep_hold &= ~bit;
        deep_serial[t] = deep_active_at[t] = 0;
        print_peaks[t].clear();
        if (nothing) {
            prints.freeze[t] = {};
            dirty = true;
        } else { // hdslaveOS: the player froze it, and only the player unfreezes it: a missing file may be back next time
            live = true;
            freeze_live |= bit;
        }
    }
    // Three words at most (N9-A): the why in the print log.
    const std::string name = "T" + std::to_string(t + 1);
    if (printer) printer->note("track " + std::to_string(t + 1) + (live ? " plays live, its freeze kept: " : frozen(t) ? " kept its print: " : " stays live: ") + error);
    if (error.rfind("a sample is not loaded", 0) == 0) notice(ui::Icon::Warn, name + " sample missing");
    else if (error.rfind("plug-in did not open", 0) == 0) notice(ui::Icon::PlugBroken, name + " plug-in missing");
    else notice(ui::Icon::Warn, name + (live ? " plays live" : frozen(t) ? " print kept" : " not frozen"));
    if (resumes) refreeze(t);
}

std::vector<std::string> Context::print_files_named() const {
    std::vector<std::string> out = prints_saved;
    const auto add = [&](const std::vector<PrintRecord>& list) { for (const auto& r : list) out.push_back(r.file); };
    add(prints.records);
    add(prints.others);
    add(export_prints.records);
    for (const auto& list : held_prints) for (const auto& h : list) out.push_back(h.record.file);
    edits.each([&](const Edit& e) { for (const auto* t : {e.track_before.get(), e.track_after.get()}) if (t) add(t->prints); });
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void Context::keep_print(const PrintRecord& record, bool standing) {
    if (standing) prints.add(record); // the one at another rate waits for it beside this one
    else {
        prints.drop_others(record.track, record.pattern);
        prints.put(record);
    }
    prints_sweep = true; // the one before it goes, once nothing names it
}

void Context::clear_submitted_freeze(unsigned t) {
    freeze_submitted[t] = {};
    freeze_submitted_serial[t] = 0;
    freeze_submitted_peaks[t].clear();
}

void Context::confirm_freeze(unsigned t) {
    const uint32_t bit = 1u << t;
    const auto selection = freeze_submitted[t];
    const bool hold = selection.state == FreezeState::Deep && (!deep(t) || (deep_hold & bit));
    if (hold) {
        deep_hold |= bit;
        deep_serial[t] = freeze_submitted_serial[t];
        deep_active_at[t] = now ? now : 1;
    } else {
        deep_hold &= ~bit;
        deep_serial[t] = deep_active_at[t] = 0;
    }
    dirty |= !(prints.freeze[t] == selection);
    for (const auto& h : held_prints[t]) if (h.serial == freeze_submitted_serial[t]) { keep_print(h.record, h.standing); dirty = true; } // they play now
    held_prints[t].clear();
    freeze_live &= ~bit;
    prints.freeze[t] = freeze_last[t] = selection;
    print_peaks[t] = std::move(freeze_submitted_peaks[t]);
    clear_submitted_freeze(t);
    if (!(freeze_restoring & bit)) {
        const ui::Icon glyph = deep(t) ? ui::Icon::DeepSnow : ui::Icon::Snow;
        notice(glyph, "Track " + std::to_string(t + 1) + " frozen");
    }
    freeze_restoring &= ~bit;
}

uint32_t Context::plugins_asleep() const {
    uint32_t out = 0;
    for (unsigned t = 0; t < track_count; ++t) {
        const uint32_t bit = 1u << t;
        if (deep(t) && !((deep_hold | thawing | freeze_live) & bit) && freeze_requested[t].state != FreezeState::Frozen &&
            freeze_submitted[t].state != FreezeState::Frozen) out |= bit;
    }
    return out;
}

void Context::refreeze(unsigned track) {
    const unsigned t = track % track_count;
    cancel_freeze_request(t);
    clear_submitted_freeze(t);
    if (!frozen(t)) { freeze_restoring &= ~(1u << t); return; } // (one moved away while it was taken up again)
    // A track load discards the engine's old pack. If the replacement fails there is no pack to fall back to.
    freeze_restoring |= 1u << t;
    if (deep(t)) {
        deep_hold |= 1u << t;
        deep_serial[t] = 0;
        deep_active_at[t] = 0;
    }
    added_prints[t].adding = {}; // asked for again after, so that what is to play now does not wait for them
    request_freeze(t, prints.freeze[t]);
}

static void begin_thaw(Context& context, unsigned t) {
    const uint32_t bit = 1u << t;
    if (!(context.thawing & bit)) {
        context.thawing |= bit;
        context.thaw_since[t] = context.now ? context.now : 1;
        context.thaw_ready[t] = 0;
    }
    // No notice: the header's job pill says "Thawing Tn" while it runs (Context::job_tick).
}

void Context::unfreeze(unsigned track) {
    const unsigned t = track % track_count;
    const uint32_t bit = 1u << t;
    const std::string name = "Track " + std::to_string(t + 1);
    if (clock_live_waiting & bit) return; // the ready plug-ins are already waiting for their first live pass
    cancel_freeze_request(t);
    clock_thawing &= ~bit;
    // A sleeping plug-in reloads beside its prints and goes live once ready (thaw_tick).
    if (deep(t) && !((deep_hold | freeze_live) & bit)) {
        begin_thaw(*this, t);
    } else if (go_live(t)) {
        notice(ui::Icon::Check, name + " live");
    } else {
        unfreeze_waiting |= bit;
        notice(ui::Icon::Clock, name + " unfreezing"); // waits for room in the audio queue
    }
}

bool Context::go_live(unsigned t) {
    if ((frozen(t) || freeze_submitted_serial[t]) && !host.send({Command::Type::Freeze, uint8_t(t)})) return false;
    finish_unfreeze(t);
    return true;
}

void Context::finish_unfreeze(unsigned t) {
    clear_submitted_freeze(t);
    const uint32_t bit = 1u << t;
    deep_hold &= ~bit;
    thawing &= ~bit;
    clock_thawing &= ~bit;
    clock_live_waiting &= ~bit;
    freeze_restoring &= ~bit;
    freeze_live &= ~bit;
    unfreeze_waiting &= ~bit;
    deep_serial[t] = deep_active_at[t] = 0;
    added_prints[t] = {};
    dirty |= frozen(t);
    prints.freeze[t] = {};
    print_peaks[t].clear();
}

void Context::print_tick() {
    if (reloading.pack) return; // the audio thread is parking for a reload, which drops what it holds: sent after it
    audio_tick(); // freeze plan F3: audio tracks' regions and takes (shell/audio_jobs.cpp)
    if (!printer) return;
    printer->set_loading(ui.loading);
    autosample_tick();
    const uint32_t lost = host.print_underruns();
    if (lost != last_print_underruns) {
        if (!last_print_underruns || now - last_print_loss_at > 3000) notice(ui::Icon::Warn, "Print underrun"); // frozen playback missed audio
        last_print_loss_at = now;
        last_print_underruns = lost;
    }
    flatten_tick(); // a kit pad's flatten made: its file read onto it (shell/flatten_jobs.cpp)
    // Freeze plan F2b: packs the audio thread is done with, freed on the print thread; prints ready to play, sent to
    // switch on the next bar; and the next track waiting for its prints, started once the print engine is free.
    FreezePack* done = nullptr;
    while (host.take_done_freeze(done)) {
        const unsigned t = done->track % track_count;
        if (done->clock_rejected && freeze_submitted_serial[t] == done->serial && done->serial) {
            clear_submitted_freeze(t);
            reject_freeze(t, "clock changed");
        }
        printer->discard(done);
    }
    for (unsigned t = 0; t < track_count; ++t) {
        if (freeze_submitted_serial[t] && freeze_submitted_serial[t] == host.active_freeze_serial(t)) confirm_freeze(t);
        if (((unfreeze_waiting >> t) & 1) && go_live(t))
            notice(ui::Icon::Check, "Track " + std::to_string(t + 1) + " live");
        const uint32_t bit = 1u << t;
        const uint32_t clock = host.freeze_clock_changed(t);
        if (clock && clock != clock_thaw_seen[t] && clock == host.active_freeze_serial(t) &&
            deep(t) && !freeze_pending(t) && !((thawing | unfreeze_waiting) & bit)) {
            clock_thaw_seen[t] = clock;
            // Even while the plug-ins are still loaded, the print has already taken over the pattern's notes.
            clock_thawing |= bit;
            begin_thaw(*this, t);
        }
    }
    bool delivery_blocked = false;
    FreezeReady ready;
    while (printer->take_ready(ready)) {
        const unsigned t = ready.track % track_count;
        // A freeze asked for, or new clips of a deep freeze that plays on meanwhile (added_prints).
        const bool freeze_job = freeze_requested[t].frozen();
        const PrintEnd end = print_end(ready.serial == freeze_serial[t] && print_wanted(freeze_job, frozen(t), ready.added), ready.project_path == project_path, ready.pack != nullptr);
        if (end != PrintEnd::Ready) {
            printer->discard(ready.pack);
            print_lost(end, added_prints[t], freeze_waiting, t, ready.added); // renamed meanwhile: asked for again
            if (end == PrintEnd::Failed && freeze_job) { // new clips: the prints before play on, no notice
                cancel_freeze_request(t);
                reject_freeze(t, ready.error);
            }
            continue;
        }
        if (!freeze_job) { // the new clips' prints, in one pack with those that play
            Command c {Command::Type::Freeze, uint8_t(t), 0, 0, 1};
            c.freeze = ready.pack;
            if (!host.send(c)) {
                printer->discard(ready.pack);
                print_lost(PrintEnd::NotSent, added_prints[t], freeze_waiting, t, ready.added);
                continue;
            }
            print_peaks[t] = std::move(ready.peaks);
            dirty |= prints_landed(prints.freeze[t], added_prints[t], ready.added, ready.in_pack);
            continue;
        }
        // Patterns without notes that printed silent (a plug-in that does not play by itself) are not frozen: they
        // play live, as silent. None left: nothing of this request is frozen.
        unsigned silent = 0;
        for (unsigned p = 0; p < pattern_count; ++p) {
            if (!((ready.silent[p / 64] >> (p % 64)) & 1)) continue;
            ++silent;
            freeze_requested[t].set(p, false); freeze_last[t].set(p, false);
            added_prints[t].failed[p / 64] |= uint64_t(1) << (p % 64); // a deep freeze does not print it again by itself
        }
        bool left = false;
        for (auto bits : freeze_requested[t].patterns) left |= bits != 0;
        if (silent && !left) {
            printer->discard(ready.pack);
            cancel_freeze_request(t);
            reject_freeze(t, "silent", true);
            continue;
        }
        Command c {Command::Type::Freeze, uint8_t(t), 0, 0, 1}; // on the next bar while playing
        c.freeze = ready.pack;
        if (!host.send(c)) {
            printer->return_ready(std::move(ready));
            delivery_blocked = true;
            break;
        }
        freeze_submitted[t] = freeze_requested[t];
        freeze_submitted_serial[t] = ready.serial;
        freeze_submitted_peaks[t] = std::move(ready.peaks);
        if (ready.left_out) { // hdslaveOS: a freeze taken up again, without all of its prints
            const std::string count = std::to_string(ready.left_out);
            printer->note("track " + std::to_string(t + 1) + ": " + count + " clip(s) without a print");
            notice(ui::Icon::Warn, count + (ready.left_out == 1 ? " print missing" : " prints missing"));
        }
        cancel_freeze_request(t);
        if (host.playing() && !(freeze_restoring & (1u << t)))
            notice(ui::Icon::Clock, "Track " + std::to_string(t + 1) + " waiting"); // for its bar
        if (silent) { // printed silent: those clips play live; the count here, the track in the print log
            printer->note("track " + std::to_string(t + 1) + ": " + std::to_string(silent) + " clip(s) printed silent, left live");
            notice(ui::Icon::SpeakerOff, std::to_string(silent) + (silent == 1 ? " clip live" : " clips live"));
        }
    }
    // Start both grace periods only when this request's pack is active, even if an earlier freeze was already playing.
    for (unsigned t = 0; t < track_count; ++t) {
        const uint32_t bit = 1u << t;
        if (!(deep_hold & bit) || !deep_serial[t] || host.active_freeze_serial(t) != deep_serial[t]) continue;
        auto& active = deep_active_at[t];
        if (!active) active = now ? now : 1;
        const uint32_t since = now ? now - active : 0;
        if (((host.sleeping_tracks() & bit) && since >= 200) || since >= 8000) deep_hold &= ~bit;
    }
    thaw_tick();
    uint32_t deep_bits = 0;
    for (unsigned t = 0; t < track_count; ++t) deep_bits |= uint32_t(deep(t)) << t;
    deep_now.store(deep_bits, std::memory_order_relaxed);
    thawing_now.store(thawing, std::memory_order_relaxed);
    thaw_took_now.store(thaw_took, std::memory_order_relaxed);
    // A clip without notes a deep-frozen track has come to play since (launched, put in the song, kept in a scene), under a
    // plug-in that plays by itself: printed too, the prints it has playing on meanwhile. The serial stays: prints ready
    // and not taken yet still land.
    for (unsigned t = 0; t < track_count; ++t) {
        const uint32_t bit = 1u << t;
        const bool asked = ui.print_sheet.printing && ui.print_sheet.track == t; // its sheet waits for the prints under way
        auto& more = added_prints[t];
        if (!deep(t) || asked || freeze_pending(t) || ((freeze_waiting | thawing | unfreeze_waiting | freeze_live) & bit) || project_path.empty() || printer->busy() || more.adding != ClipSet {}) continue;
        more.adding = clips_to_add(project, patterns, t, prints.freeze[t], more);
        if (more.adding != ClipSet {}) freeze_waiting |= bit;
    }
    uint32_t waiting = freeze_waiting;
    for (unsigned t = 0; t < track_count; ++t)
        if (freeze_submitted_serial[t]) waiting &= ~(1u << t);
    // Not while the card is lent or being put down (its files closed): the prints go beside the project's file. hdslaveOS:
    // nor while a sample just asked for (a kit loaded onto a frozen track) is read; a project's are waited for in the job.
    const bool reading = library && !ui.loading && (library->loads_waiting() || !slots_waiting.empty() || samples_to_load < sample_slots);
    if (waiting && !delivery_blocked && card_hold == CardHold::None && !printer->busy() && !project_path.empty() && !reading && !saving_as() && !(store && store->moving())) { // (its prints on their way there)
        const unsigned t = unsigned(next_to_print(waiting, added_prints));
        const bool freeze_job = freeze_requested[t].frozen(); // else new clips of the freeze that plays
        const auto& f = freeze_job ? freeze_requested[t] : prints.freeze[t];
        PrintJob job;
        job.project_path = project_path;
        job.track = t;
        job.tap = f.tap;
        job.tail = f.tail;
        job.freeze = true;
        job.deep = f.state == FreezeState::Deep; // freeze plan F2d
        job.serial = freeze_serial[t];
        job.content = track_content[t];
        job.opening = ui.loading;
        job.added = added_prints[t].adding;
        if (freeze_job) job.again = freeze_again[t];
        job.takes_over = freeze_job;
        job.restoring = freeze_job && ((freeze_restoring >> t) & 1);
        job.standing = f.patterns;
        for (size_t n = 0; n < job.standing.size(); ++n) job.standing[n] &= ~job.again[n];
        job.patterns = clips_in_job(project, patterns, t, f, job.added);
        job.project = std::make_unique<Project>(project);
        if (ui.chop_sample < sample_slots && ui.slices.count) job.project->chops.edit(ui.chop_sample).slices = ui.slices; // slice hits as Chop has them (issue 24)
        job.bank = std::make_unique<PatternBank>(patterns);
        if (plugins) job.states = plugins->states();
        if (library) job.card_top = library->card();
        prints.use_rate(unsigned(std::lround(dsp::sample_rate())));
        job.known = prints;
        job.fetch = prints_to_fetch(t);
        job.names = print_files_named();
        if (job.patterns.empty()) {
            if (freeze_job) { cancel_freeze_request(t); reject_freeze(t, "no clip with notes", true); }
            else { added_prints[t].adding = {}; freeze_waiting &= ~(1u << t); }
        } else if (printer->start(std::move(job))) freeze_waiting &= ~(1u << t);
    }
    const bool idle = !printer->busy(); // asked first: every print it made is among the results then
    PrintResult r;
    while (printer->take(r)) {
        if (r.project_path != project_path || !r.error.empty()) continue; // another project's, or not made
        if (r.made) files.made(r.record.file, prints_folder(project_path)); // hdslaveOS
        else files.add(r.record.file, prints_folder(project_path)); // found there
        const unsigned t = r.record.track % track_count;
        prints_sweep |= r.made; // where nothing below names it
        if (r.content != track_content[t]) continue; // hdslaveOS: of what the track held before it was moved, or another put in its place
        if (!r.freeze && export_waiting) export_prints.put(r.record);
        const auto* known = prints.find(t, r.record.pattern);
        if (known ? *known == r.record || (!r.made && known->file != r.record.file) : !r.made) continue; // one found unchanged brings its own record up to date, no newer one
        const bool plays = frozen(t) && prints.freeze[t].plays(r.record.pattern); // hdslaveOS: the freeze that plays has a print of it
        // An export's own (it takes them Post FX and as a loop): the clip keeps the one a freeze plays, or would play again.
        if (r.made && !r.freeze && known && (plays || known->tap != r.record.tap || known->tail != r.record.tail)) continue;
        if (r.made && plays && r.takes_over) { held_prints[t].push_back({r.record, r.serial, r.standing}); continue; }
        if (r.made) keep_print(r.record, r.standing);
        else prints.put(r.record);
        const auto& more = added_prints[t];
        if (has_clip(more.adding, r.record.pattern) || has_clip(more.failed, r.record.pattern)) continue; // not the freeze's yet, or no pack came
        if (!r.made) continue; // the same print, its samples in another place: nothing to save
        dirty = true; // its record goes with the project
    }
    for (unsigned t = 0; t < track_count; ++t) { // hdslaveOS: the freeze they were for was refused or called off
        if (held_prints[t].empty() || freeze_pending(t) || ((freeze_waiting >> t) & 1)) continue;
        if (!frozen(t)) for (const auto& h : held_prints[t]) { keep_print(h.record, h.standing); dirty = true; } // for the next one
        held_prints[t].clear();
        prints_sweep = true;
    }
    if (prints_sweep && idle && !printer->busy() && !project_path.empty() && card_hold == CardHold::None && !file_save_out() && !export_waiting && !(store && store->exporting())) {
        prints_sweep = false;
        printer->sweep(project_path, print_files_named(), prints_saved);
    }
}

// Freeze plan F2d: each thawing track goes live once every plug-in it uses (its own, its chain's, its MIDI FX's) has been open
// for 1.5 s (the audio thread has taken it, and work a plug-in does in the background after loading its state, such
// as TONE3000 preparing its models, is done before it plays: done while it played, it cost xruns on the MPC); one
// that fails to open, or 30 s without, an automatic clock thaw keeps the print. An explicit unfreeze goes live.
void Context::thaw_tick() {
    for (unsigned t = 0; t < track_count; ++t) {
        const uint32_t bit = 1u << t;
        if (!(thawing & bit)) continue;
        const std::string name = "Track " + std::to_string(t + 1);
        if (clock_live_waiting & bit) {
            if (!host.active_freeze_serial(t)) {
                finish_unfreeze(t);
                thaw_took = now - thaw_since[t];
                notice(ui::Icon::Check, name + " live");
            }
            continue;
        }
        if (!deep(t)) { thawing &= ~bit; clock_thawing &= ~bit; continue; }
        bool ready = true, failed = false;
        if (plugins) {
            auto check = [&](unsigned entry) {
                if (entry >= max_plugins || !project.plugins[entry].used()) return;
                auto st = plugins->status(entry);
                if (st == PluginStatus::Failed || st == PluginStatus::Crashed) failed = true;
                else if (st != PluginStatus::Ready || plugins->asleep(entry)) ready = false;
            };
            const uint32_t entries = track_plugins(project, t);
            for (unsigned e = 0; e < max_plugins; ++e) if ((entries >> e) & 1) check(e);
        }
        if (failed || now - thaw_since[t] > 30000) {
            if (clock_thawing & bit) {
                thawing &= ~bit;
                clock_thawing &= ~bit;
                notice(ui::Icon::PlugBroken, name + " kept"); // its print kept: a plug-in offline
                continue;
            }
            if (go_live(t)) notice(ui::Icon::PlugBroken, name + " live"); // live, with a plug-in that did not open
            continue;
        }
        if (!ready) { thaw_ready[t] = 0; continue; }
        if (!thaw_ready[t]) { thaw_ready[t] = now ? now : 1; continue; }
        if (now - thaw_ready[t] < 1500) continue;
        if (clock_thawing & bit) {
            if (host.send({Command::Type::Freeze, uint8_t(t), 0, 0, 1})) clock_live_waiting |= bit;
        } else if (go_live(t)) {
            thaw_took = now - thaw_since[t];
            notice(ui::Icon::Check, name + " live");
        }
    }
}

} // namespace melodee
