// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/context.h"
#include "melodee/shell/features.h"
#include "melodee/shell/sample_library.h"

// The note of the part of its sample a pad plays (PadSound::note): looked for in those frames alone once START and
// END are still, on the library's threads, and kept on every pad that plays the same part.
namespace melodee {

namespace {
constexpr uint32_t part_still_ms = 120;   // START and END still this long
constexpr uint32_t part_retry_ms = 2000;  // a part that could not be read: asked for again
} // namespace

void Context::part_notes_tick(uint32_t now) {
    if (!library || stock_sample_mode()) return;
    if (SampleLibrary::PartFound found; library->part_note(found)) {
        const auto& ref = project.samples[found.slot];
        if (found.root != root_unread && ref.used() && found.path == ref.path) {
            for (auto& tr : project.tracks)
                for (auto& pad : tr.pads) {
                    if (pad.sample != found.slot || pad.start != found.from || pad.end != found.to) continue;
                    const bool keyed = pad.part_noted() && pad.note.keyed;
                    pad.note = {found.from, found.to, found.root, found.cents, keyed};
                }
        }
    }
    auto wants = [&](const Track& tr, unsigned n, bool seen) {
        const auto& pad = tr.pads[n % sampler_pads];
        if (!tr.sampled() || !pad.used()) return false;
        const auto& ref = project.samples[pad.sample % sample_slots];
        if (!ref.used() || ref.instrument() || !ref.frames || !pad.part(ref.frames)) return false;
        return pad.part_noted() ? pad.note.root == root_unread && (seen || pad.note.keyed) : seen;
    };
    const PadSound* next = nullptr;
    const auto& shown = project.tracks[ui.track % track_count];
    if (wants(shown, shown.last_pad, true)) next = &shown.pads[shown.last_pad % sampler_pads];
    for (const auto& tr : project.tracks) {
        if (next) break;
        const unsigned n = tr.engine == EngineKind::Keygroup ? 0 : tr.levels_pad % sampler_pads;
        if (wants(tr, n, false)) next = &tr.pads[n];
    }
    if (!next) { part_wanted = {}; return; }
    auto& w = part_wanted;
    if (w.slot != next->sample || w.start != next->start || w.end != next->end) w = {next->sample, next->start, next->end, now, false};
    if (now - w.since < (w.asked ? part_retry_ms : part_still_ms)) return;
    if (library->find_part_note(w.slot, w.start, w.end)) { w.asked = true; w.since = now; }
}

} // namespace melodee
