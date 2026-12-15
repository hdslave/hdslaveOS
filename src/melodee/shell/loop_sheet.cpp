// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/loop_sheet.h"
#include "melodee/shell/input_route.h"

namespace melodee {
using S = Looper::State;

bool loop_going(const Looper::View& v) {
    return v.state == S::Armed || v.state == S::Recording || v.state == S::Playing || v.state == S::Overdub;
}

bool loop_job_can(LoopJob job, const Looper::View& v, CommitTo to) {
    bool audio = v.length > 0;
    bool still = audio && (v.state == S::Playing || v.state == S::Stopped);
    switch (job) {
    case LoopJob::Back: return true;
    case LoopJob::Commit: return to != CommitTo::None && still;
    case LoopJob::CommitNote: return to == CommitTo::Pad && still;
    case LoopJob::Toggle: return audio;
    case LoopJob::Clear: return v.state != S::Empty;
    case LoopJob::Now: return loop_going(v) || (audio && v.state == S::Stopped);
    case LoopJob::Count: break;
    }
    return false;
}

int commit_pad(const Track& t) {
    if (t.engine != EngineKind::Sampler) return -1;
    for (unsigned k = 1; k <= sampler_pads; ++k) {
        unsigned n = (t.last_pad + k) % sampler_pads;
        if (!t.pads[n].used()) return int(n);
    }
    return -1;
}

CommitTo commit_to(const Track& t, bool saved) {
    if (t.is_audio()) return saved ? CommitTo::Take : CommitTo::None;
    return commit_pad(t) >= 0 ? CommitTo::Pad : CommitTo::None;
}

unsigned adc_side(InputSource source) {
    return from_rear(source) ? InputRoute::need_line : source == InputSource::Mic ? InputRoute::need_mic : 0;
}

namespace {
// The ADC side of a loop's own input, 0 none.
unsigned adc_of(uint8_t source) { return looper::source_is_direct(source) ? adc_side(looper::direct_input(source)) : 0; }
constexpr unsigned other_side(unsigned side) {
    return side == InputRoute::need_line ? InputRoute::need_mic : side == InputRoute::need_mic ? InputRoute::need_line : 0;
}
} // namespace

unsigned loop_side(const LooperSettings& lp, const LoopClaim& claim, unsigned loop) {
    const uint8_t source = lp.loops[loop % loop_tracks].source;
    return source == looper::source_input ? adc_side(claim.source) : adc_of(source);
}

bool loop_source_clashes(const LooperSettings& lp, unsigned loop, uint8_t source) {
    unsigned adc = adc_of(source);
    if (!adc) return false;
    for (unsigned n = 0; n < loop_tracks; ++n)
        if (n != loop % loop_tracks && adc_of(lp.loops[n].source) && adc_of(lp.loops[n].source) != adc) return true;
    return false;
}

unsigned loop_input_needs(const LooperSettings& lp, const LoopClaim& claim) {
    if (!lp.on) return 0;
    unsigned keep = claim.held | claim.midi; // the sides a loop at rest must leave routed
    for (unsigned n = 0; n < loop_tracks; ++n) if ((claim.busy >> n) & 1) keep |= loop_side(lp, claim, n);
    if (!keep && claim.in_hand >= 0) keep = loop_side(lp, claim, unsigned(claim.in_hand));
    if (!keep) keep = adc_side(claim.source);
    unsigned needs = 0;
    for (unsigned n = 0; n < loop_tracks; ++n) {
        const uint8_t source = lp.loops[n].source;
        const unsigned side = adc_of(source);
        if (((claim.busy >> n) & 1) || !keep || (keep & side)) needs |= side;
        if (looper::source_is_direct(source) && from_usb(looper::direct_input(source))) needs |= InputRoute::need_usb;
    }
    if ((needs & InputRoute::need_line) && (needs & InputRoute::need_mic)) needs &= ~InputRoute::need_mic; // never both (a file from elsewhere)
    return needs;
}

bool loop_yields(const LooperSettings& lp, const LoopClaim& claim) {
    if (!lp.on) return false;
    const unsigned needs = loop_input_needs(lp, claim);
    for (const auto& l : lp.loops) if (adc_of(l.source) & ~needs) return true;
    return false;
}

int loop_holding(const LooperSettings& lp, const LoopClaim& claim, InputSource source) {
    const unsigned other = other_side(adc_side(source));
    for (unsigned n = 0; lp.on && other && n < loop_tracks; ++n)
        if (((claim.busy >> n) & 1) && loop_side(lp, claim, n) == other) return int(n);
    return -1;
}

bool loop_blocked(const LooperSettings& lp, const LoopClaim& claim, unsigned loop) {
    const unsigned other = other_side(loop_side(lp, claim, loop));
    if (claim.held & other) return true;
    for (unsigned n = 0; other && n < loop_tracks; ++n)
        if (n != loop % loop_tracks && ((claim.busy >> n) & 1) && loop_side(lp, claim, n) == other) return true;
    return false;
}

unsigned loop_sources(const Project& project, unsigned loop, std::array<uint8_t, looper::source_count>& out, unsigned& at) {
    loop %= loop_tracks;
    uint8_t own = project.looper.loops[loop].source;
    unsigned count = 0;
    at = 0;
    for (unsigned n = 0; n < looper::source_count; ++n) {
        auto source = uint8_t(n);
        if (source != own) {
            if (looper::source_is_track(source) && !project.tracks[source - 1].used()) continue;
            if (source == looper::source_loop(loop) || loop_source_clashes(project.looper, loop, source)) continue;
        } else {
            at = count;
        }
        out[count++] = source;
    }
    return count;
}

} // namespace melodee
