// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/engine/looper.h"
#include "melodee/model/project.h"
#include <array>
#include <cstdint>

// The Looper's loop sheet (B3 MORE on the Looper, docs/LOOPER.md) and the sources a loop can record: pure, for
// the shell, the page and the tests. One screen, no list: the pots set (K1 the loop's source, K2 its length, K3
// its level; Shift + K1-K3 feedback, Quantize and After take, as on the page), the keys act (B1 BACK, B2 COMMIT to
// a kit pad or an audio track's pattern, B3 PLAY or STOP on the next boundary; Shift held, B1 CLEAR, B2 + NOTE, B3
// STOP or PLAY at once), the wheel and
// -/+ pick the loop, Push keeps its one job (record, close, overdub, play) and the pads stay the loop grid.
namespace melodee {

// B1-B3, then Shift + B1-B3.
enum class LoopJob : uint8_t { Back, Commit, Toggle, Clear, CommitNote, Now, Count };
constexpr LoopJob loop_job(unsigned key, bool shift) { return LoopJob(key % 3 + (shift ? 3 : 0)); }
// The loop goes on: armed, recording, playing or overdubbing. B3 and Shift + B3 say STOP then, else PLAY.
bool loop_going(const Looper::View& v);
// Where COMMIT puts the loop: a kit's next empty pad, or (D13-A) an audio track's pattern in hand as its take, which
// needs a saved project (`saved`: the project has its folder for takes); None: a track of another kind, a full kit,
// an audio track in a project not saved yet.
enum class CommitTo : uint8_t { None, Pad, Take };
// Whether a job does anything for a loop in this state, with the selected track's commit `to`. BACK always; COMMIT
// a loop playing or stopped that has somewhere to go, + NOTE the same onto a pad; PLAY / STOP on the boundary a loop
// with audio (again cancels); CLEAR any loop but an empty one (it asks); STOP NOW a loop that goes on, PLAY NOW a
// stopped one.
bool loop_job_can(LoopJob job, const Looper::View& v, CommitTo to);
// The kit pad a commit lands on: the kit's next empty pad after its last one, round, as Context::next_empty_pad
// finds it; -1 when the track is no kit or has no empty pad.
int commit_pad(const Track& track);
CommitTo commit_to(const Track& track, bool saved);

// The mic and the rear line inputs share one ADC: one loop on each can never record at once.
bool loop_source_clashes(const LooperSettings& looper, unsigned loop, uint8_t source);
// Who else wants the ADC, for the loops' share of it. A loop that rests (empty, playing or stopped) holds nothing.
struct LoopClaim {
    InputSource source = InputSource::Rear; // Input Config's, or the selected audio track's
    uint8_t busy = 0;                       // a bit a loop: it waits for, records or overdubs a take
    uint8_t held = 0, midi = 0;             // the sides (InputRoute::need_*) that running takes and MIDI tracks are on
    int8_t in_hand = -1;                    // the loop selected while the Looper or its held grid is up: routed before it records
};
// What the loops' own hardware inputs need routed (InputRoute::need_*); none while the Looper is off. A loop gets its
// ADC side while it is busy; at rest it gives way to a take, a MIDI track, a busy loop, the loop in hand and the source.
unsigned loop_input_needs(const LooperSettings& looper, const LoopClaim& claim);
// A loop's own input gave way: it must not be heard (Monitor On), the ADC brings the other input.
bool loop_yields(const LooperSettings& looper, const LoopClaim& claim);
// The busy loop that keeps `source` off the ADC; -1 none.
int loop_holding(const LooperSettings& looper, const LoopClaim& claim, InputSource source);
// The loop cannot begin: a running take or another busy loop is on the ADC's other side.
bool loop_blocked(const LooperSettings& looper, const LoopClaim& claim, unsigned loop);
// The ADC side a source is on (InputRoute::need_line, need_mic), 0 neither; a loop's, the input source's with it.
unsigned adc_side(InputSource source);
unsigned loop_side(const LooperSettings& looper, const LoopClaim& claim, unsigned loop);
// The sources K1 turns through, in order: the input, the tracks that exist, the other loops, the mix, then the
// hardware inputs (Rear, Rear L/R, USB, USB L/R, Mic) that do not clash with another loop's; the loop's own source
// always among them. Returns how many, `at` where its own one is.
unsigned loop_sources(const Project& project, unsigned loop, std::array<uint8_t, looper::source_count>& out, unsigned& at);

} // namespace melodee
