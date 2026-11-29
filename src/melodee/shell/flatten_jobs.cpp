// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Flatten (engine/pad_flatten.h), the MPC's Flatten Pad: Shift + B1 on the
// pad EFFECTS page (or FLATTEN PAD in its MENU) renders the kit pad in hand
// once on the print engine, hit at velocity 127 with nothing else playing,
// into Samples/Flattened/<sample> FLAT.wav. Once the file is read it plays on
// that pad: its layers, tune, warp, envelopes, filter, Cloud and chain are in
// the file and back as a new pad has them, its chain empty; its level, pan,
// sends, output, velocity, offset, mute group, mono, Pad Link and colour stay
// as they were. A loop goes on from its second turn. The Motion lanes of what
// it baked go (their values would move the new sample again). One undo puts
// the pad, its chain and its lanes back; the old sample stays in the project.
// Shift + B1 again while it renders calls it off.
#include "melodee/engine/pad_flatten.h"
#include "melodee/plugin/plugin_rack.h"
#include "melodee/shell/context.h"
#include "melodee/shell/print_engine.h"
#include "melodee/shell/sample_library.h"
#include <cstdio>
#include <cstring>
#include <filesystem>

namespace melodee {
namespace fs = std::filesystem;
namespace {
constexpr uint8_t flatten_land = 7; // pending_files' land for a flatten's file (stems take 3 to 6)

// The sample's name with room after it for " FLAT" (and a number), as the file's and the slot's name, no character
// a card's file system refuses.
std::string flatten_base(const SampleRef& ref) {
    std::string base;
    for (const char* c = ref.name[0] ? ref.name : "SAMPLE"; *c; ++c)
        base += std::strchr("/\\:\"*?<>|", *c) ? '-' : *c;
    base = base.substr(0, sizeof(ref.name) - 1 - 8); // " 99 FLAT"
    while (!base.empty() && (base.back() == ' ' || base.back() == '.')) base.pop_back();
    return base.empty() ? std::string("SAMPLE") : base;
}

bool same_bytes(const PadSound& a, const PadSound& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; } // model copies, as undo compares them
bool same_bytes(const Chain& a, const Chain& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }
} // namespace

void Context::flatten_pad() {
    if (ui.flatten_track >= 0) { // the one under way: called off (what comes of it, "stopped", says so)
        if (printer) printer->cancel();
        return;
    }
    const auto& t = track();
    const unsigned k = t.last_pad % sampler_pads;
    const auto& sound = t.pads[k];
    if (t.engine != EngineKind::Sampler || !sound.used()) { notice("Flatten: no sample"); return; }
    if (refuse_instrument("Flatten")) return;
    if (!printer || !library) return;
    if (frozen_edit(ui.track)) return; // a frozen kit asks to be unfrozen first
    if (printer->busy()) { notice("A print is under way"); return; }
    for (unsigned n = 0; n < pad_layers; ++n) {
        const PadLayer layer = sound.layer(n);
        if (layer.used() && !project.samples[layer.sample % sample_slots].frames) { notice("Flatten: still loading"); return; }
    }
    const auto& ref = project.samples[sound.sample % sample_slots];
    if (region_frames(sound, ref.frames) > flatten_most_frames) { notice("Flatten: over 2 minutes"); return; }
    const std::string root = library->root();
    if (root.empty()) { notice("No card"); return; }
    // Samples/Flattened/<name> FLAT.wav, a number before FLAT when that is taken.
    const fs::path folder = fs::path(root) / "Flattened";
    const std::string base = flatten_base(ref);
    std::string path;
    std::error_code e;
    for (unsigned n = 1; n < 100 && path.empty(); ++n) {
        const fs::path at = folder / (base + (n > 1 ? " " + std::to_string(n) : std::string()) + " FLAT.wav");
        if (!fs::exists(at, e)) path = at.string();
    }
    if (path.empty()) { notice("Flatten: no free name"); return; }
    PrintJob job;
    job.project_path = project_path;
    job.track = ui.track;
    job.flatten = true;
    job.pad = uint8_t(k);
    job.flatten_path = path;
    job.project = std::make_unique<Project>(project);
    job.bank = std::make_unique<PatternBank>(patterns);
    if (plugins) job.states = plugins->states();
    job.card_top = library->card();
    if (!printer->start(std::move(job))) { notice("A print is under way"); return; }
    flatten_from = {uint8_t(ui.track), uint8_t(k), sound, t.pad_fx.at[k], project.tempo_of(t.pattern % pattern_count), false, 0};
    ui.flatten_track = int8_t(ui.track);
    ui.flatten_pad = uint8_t(k);
    notice(pad_text("Flattening", k));
}

void Context::flatten_tick() {
    if (!printer) return;
    FlattenResult r;
    while (printer->take_flattened(r)) {
        const bool ours = ui.flatten_track == int8_t(r.track) && ui.flatten_pad == r.pad;
        ui.flatten_track = -1;
        if (!r.error.empty()) { notice(r.error == "stopped" ? std::string("Flatten called off") : "Flatten: " + r.error); continue; }
        if (!ours || r.project_path != project_path) { notice("Saved Flattened/" + fs::path(r.path).filename().string()); continue; } // another project's
        unsigned held = 0;
        while (held < pending_files.size() && pending_files[held].slot >= 0) ++held;
        const int slot = held < pending_files.size() ? sample_slot(r.path, fs::path(r.path).stem().string()) : -1;
        if (slot < 0) { notice(held < pending_files.size() ? "Flatten: samples full" : "Flatten: busy"); continue; }
        flatten_from.loop = r.loop;
        flatten_from.loop_start = r.loop_start;
        pending_files[held] = {int16_t(slot), r.track, int16_t(r.pad), false, flatten_from.sound, flatten_land};
    }
}

// The flattened file, once read: onto its pad, if the pad is still as it was when the render started.
void Context::flatten_landed() {
    if (!library) return;
    for (auto& p : pending_files) {
        if (p.slot < 0 || p.land != flatten_land) continue;
        const auto loaded = library->slot(unsigned(p.slot));
        if (!loaded.ready && loaded.error.empty()) continue; // still being read
        const PendingFile was = p;
        p = PendingFile {};
        auto& ref = project.samples.edit(size_t(was.slot));
        if (!loaded.ready) { ref = SampleRef {}; notice("Flatten: file not read"); continue; }
        const unsigned t = was.track % track_count, k = unsigned(was.pad) % sampler_pads;
        auto& track = project.tracks[t];
        if (!same_bytes(track.pads[k], flatten_from.sound) || !same_bytes(track.pad_fx.at[k], flatten_from.chain)) {
            ref = SampleRef {};
            char label[4];
            pad_label(k, label);
            notice(std::string(label) + " changed: not flattened");
            continue;
        }
        std::snprintf(ref.path, sizeof(ref.path), "%s", loaded.path.c_str());
        std::snprintf(ref.name, sizeof(ref.name), "%s", loaded.name.c_str());
        ref.frames = loaded.frames;
        ref.root = loaded.root;
        close_gesture(); // a pot's turns came before it
        Edit edit;
        edit.what = pad_text("Flatten", k);
        edit.track = uint8_t(t);
        edit.pad = int16_t(k);
        edit.pad_before = pad_state(track, k);
        PadState now = edit.pad_before;
        now.sound = flattened_pad(track, flatten_from.sound, uint16_t(was.slot), flatten_from.loop, flatten_from.loop_start, flatten_from.tempo);
        now.chain = Chain {};
        now.chain.size = pad_slots;
        now.trims.clear();
        restore_pad(t, k, now);
        edit.pad_after = now;
        // Its baked lanes: gone from every pattern of the track, in the same undo.
        auto before = std::make_unique<TrackMotion>(track_motion(t));
        const unsigned gone = drop_flattened_lanes(patterns.at[t], k, flatten_from.sound);
        if (gone) {
            for (unsigned q = 0; q < pattern_count; ++q)
                if (patterns.at[t][q].motion != before->lanes[q]) sync_pattern(t, q);
            edit.motion_before = std::move(before);
            edit.motion_after = std::make_unique<TrackMotion>(track_motion(t));
        }
        notice(gone ? edit.what + ", its Motion cleared" : edit.what);
        edits.push(std::move(edit));
        dirty = true;
    }
}

} // namespace melodee
