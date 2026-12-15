// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <cstdint>

// The fader (0..127), parity phase 8. What it drives is shell/fader_job.h:
// the page's own job where it has one (Mix level, Sends send, Knob FX A to
// B, Compressor amount, Flex Beat mix), else the track's
// target from the Fader page (Shift + Pad 9). It takes over a value by the
// fader's takeover mode (Settings; Pickup by default, as on the MPC), goes
// through Context::apply so Seq Record writes its Motion lane (a pad's own
// lane, the kit's volume, the mod wheel's), and with Erase held asks to
// erase that lane.
namespace melodee {

class Context;
struct Binding;

void fader_move(Context& c, int value, bool syncing);
// Whether the fader still has to take over the value it drives now (a page
// or target changed without it moving): for the screen, before a snapshot.
void fader_check(Context& c);
// The Fader page: pick the selected track's target (pad targets on kit tracks only), B3 on / off.
void set_fader_target(Context& c, unsigned target);
void toggle_fader(Context& c);
// The stock app's Fader page (app_profile stock_fader, shell/stock_fader.h): Push makes row `target` (0-6) the target,
// B3 the fader on or off; both kept in the settings (the stock app's settings file).
void stock_fader_pick(Context& c, unsigned target);
void stock_fader_toggle(Context& c);
// Fader C (round 2): a pot turned on the selected track (`pot` 0..2) with
// card `b`: unless PIN holds what it has, the fader follows it where it is
// one of the track's values. The wheel on the Fader page walks the stock
// targets the track can take instead (the learned pot gives way); B2 PIN.
void learn_fader(Context& c, const Binding& b, unsigned pot);
void step_fader_target(Context& c, int delta);
void toggle_fader_pin(Context& c);
// Fader lock (Settings::fader_lock; the Fader page's B1 LOCK, or Settings > KNOBS): the fader on the last pad's volume.
void toggle_fader_lock(Context& c);
// A pitch bend the fader moved goes back to the middle once its track holds no note and the fader has been
// still for bend_rest_ms (shell/fader_job.h); the fader then picks it up from the middle. Called on the MIDI
// thread's beat (Shell::midi_output).
void fader_rest(Context& c);

} // namespace melodee
