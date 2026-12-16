// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/shell/ui_state.h"
#include <cstdint>
#include <string>

// The screen reader (a device's voice, shell/voice.h; Ableton Move's is Schwung's): what it says of Melodee, as
// melodee-move's own app said it (its src/app/screen_reader.*). Each service tick the app tells it what the screen
// shows; it says what changed once things have been still for a moment (Schwung's debounce, 300 ms: a knob turning
// says its last value):
//
//   at the start  "Melodee." the view, the track, and how to leave
//   a new view    the view and the track ("Tempo. Track 2, kit.")
//   a new track   the track
//   a knob        its name and value as it turns ("Tune, +2 ST.")
//   a message     the notice the screen shows ("Saved.")
//
// Text only: no thread, no lock, no clock of its own.
namespace melodee {

class ScreenReader {
public:
    struct View {
        std::string view;    // "Tempo", "Play"
        std::string track;   // "Track 2, kit"
        std::string knob;    // "Tune, +2 ST"; empty: no knob in hand
        std::string message; // the notice; empty: none
        bool operator==(const View& o) const { return view == o.view && track == o.track && knob == o.knob && message == o.message; }
    };
    static constexpr uint32_t debounce_ms = 300;

    // What to say now (ms), or nothing.
    std::string next(const View& now, uint32_t at_ms, const char* quit_hint = "");

    // A page as it is said ("Play" for the Device View).
    static std::string page_name(PageId page);
    // Words as eSpeak says them best: capitals of four letters or more in lower case (TUNE, LEVEL), shorter ones
    // kept to be spelled (DB, ST, FX), spaces collapsed.
    static std::string speakable(const std::string& text);

private:
    bool started = false;
    View said, seen;
    uint32_t changed = 0;
};

} // namespace melodee
