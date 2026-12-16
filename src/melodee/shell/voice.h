// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include <string>

// A device's voice: a screen reader that says what the screen shows (shell/screen_reader.h). Ableton Move speaks
// through Schwung's screen reader (melodee-move's drivers set it, before the app starts); the MPC and the Brick have
// none. The app's service thread asks it, nothing else.
namespace melodee {

struct Voice {
    bool (*enabled)() = nullptr;                    // the user's screen reader is on now
    bool (*say)(const std::string& text) = nullptr; // in place of whatever is being said; false: not now
    const char* (*state)() = nullptr;               // for `status`: "none", "waiting", "on", "off"
    unsigned (*said)() = nullptr;                   // utterances so far
    const char* quit_hint = "";                     // how to leave Melodee on that device, said at the start
};

inline Voice& device_voice() {
    static Voice voice;
    return voice;
}
// The device's, set once before the app starts (a static initializer of its driver).
inline void set_device_voice(const Voice& voice) { device_voice() = voice; }

} // namespace melodee
