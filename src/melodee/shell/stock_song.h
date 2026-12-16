// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/engine/dsp.h"
#include <cstdint>

// The stock MPC Sample's Song for an app with app_profile stock_song (sample-purist's Purist; its
// reference/session-1/FINDINGS.md, "Song"): the Song page (Shift + Pad 12) as the stock app's list of steps
// (Project::stock_song, core model/stock_song.h) over Melodee's Song, which plays them. B1 Export (B1 Cancel, B2
// Mixdown, B3 Sequence), B2 Remove, B3 Insert the sequence in hand after the highlighted step; the wheel and Minus /
// Plus move the highlight; pads pick the sequence. Play plays the song from its first step, Shift + Play from the
// highlighted one; the highlight follows the step playing, and goes back to the first when the song ends by itself.
// Melodee never calls these.
namespace melodee {

class Context;

// Page handlers (pages/page.h PageSpec).
void stock_song_pad(Context& c, unsigned pad, uint8_t velocity, bool down);
void stock_song_wheel(Context& c, int delta);
void stock_song_push(Context& c);
void stock_song_soft(Context& c, int key);
void stock_song_nudge(Context& c, int delta);

// The steps laid out as Melodee's Song and sent to the engine (before Play, Shift + Play and the mixdown).
void stock_song_send(Context& c);
// Play on the Song page (`from_step`: Shift + Play, from the highlighted step; else the first): true when it played.
bool stock_song_play(Context& c, bool from_step, bool count);
// Often (Context::song_tick): the highlight with the step playing, and back to the first when the song has ended.
void stock_song_follow(Context& c);

// The stock app's song mixdown (sample-purist reference/session-1/FINDINGS.md, "Song"): its first note 89 frames in, and
// the file the song's length and 3 s; the engine host plays the tail (EngineHost::use_stock_song_tail).
constexpr uint32_t stock_mixdown_lead = 86; // the engine host's first note comes 3 frames after the render's start
constexpr uint32_t stock_mixdown_tail = 3 * uint32_t(dsp::model_rate) - stock_mixdown_lead;

// Export > Mixdown's name sheet, offering `name` (the stock app's offers "Song"; No on its overwrite question, the name
// typed).
void stock_song_rename(Context& c, const char* name);

// A new sequence's tempo (tenths): the settings' Project Defaults' (a step of a sequence not made yet plays at it).
unsigned stock_song_fresh_tempo(const Context& c);

} // namespace melodee
