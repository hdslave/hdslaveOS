// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// A plug-in's own screen (sdk/sample-plugin-sdk/include/sample_screen.h, docs/PLUGIN_SCREENS_PLAN.md) as the shell and the
// pages see it: the picture it drew last, what the page in view tells it, and the inputs handed to it. The rack's
// screen thread does the drawing (plugin/plugin_rack.h); the snapshot carries the newest picture to the pages, shared,
// never in UiState (plain values only). No JUCE here.
#pragma once
#include "melodee/model/limits.h"
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace melodee {

// The picture's width, and the most rows it can have: an area's own rows come with the view (ScreenView::rows, the
// app's: shell/app_profile.h plugin_page_rows and plugin_strip_rows). A plug-in made for a smaller screen (a Schwung
// module's 128 x 64, one colour) draws at its own size (ScreenSource::screenSize()); each device shows it as it can
// (the MPC twice as large, the Move as it is).
constexpr unsigned picture_width = 320, picture_rows_most = 240;

struct ScreenPicture {
    uint8_t entry = no_plugin;     // whose (Project::plugins)
    uint8_t area = 0;              // 0 the page, 1 a strip (SAMPLE_SCREEN_PAGE, _STRIP)
    uint32_t serial = 0;           // a new number each new picture
    uint16_t width = picture_width, height = 0;
    std::vector<uint32_t> pixels;  // width x height, 0xffRRGGBB
};
using ScreenPicturePtr = std::shared_ptr<const ScreenPicture>;

// The page in view, as the shell tells the rack each tick: which entry's screen it shows (no_plugin none) and what the
// plug-in is told about it.
struct ScreenView {
    uint8_t entry = no_plugin;
    uint8_t area = 0;
    bool shift = false, playing = false;
    uint32_t colour = 0x808080;                 // the track's colour, 0xRRGGBB
    std::array<int16_t, 3> pots {-1, -1, -1};   // K1-K3: where each pot sits, 0..127, -1 not known
    std::array<uint8_t, 3> live {};             // and whether it drives its value yet
    uint16_t rows = 218;                        // the area's rows, the app's (shell/app_profile.h), at most picture_rows_most
    uint8_t bank = 0;                           // issue 99: the pad bank in view, 1 = A; 0 a track without banks
    bool operator==(const ScreenView& o) const {
        return entry == o.entry && area == o.area && shift == o.shift && playing == o.playing && colour == o.colour
            && pots == o.pots && live == o.live && rows == o.rows && bank == o.bank;
    }
    bool operator!=(const ScreenView& o) const { return !(*this == o); }
};

// An input on the page, numbered as SAMPLE_SCREEN_WHEEL, _PUSH, _STEP, _MUTE and _ERASE are. Back and the rest are
// Melodee's own, never handed to a plug-in through sample_screen.h: only a source that takes them (screenKeys()
// with screen_key_back, screen_key_knobs) gets them, through ScreenSource::screenEvent().
//   Back      the device's way up (the Move's Back): unused, the page is at its top and the shell leaves it
//   Knob      a knob turned on the page: `index` 0-2 the page's K1-K3, 3-5 their Shift cards, 6-7 the Move's
//             last two; `value` detents
//   Touch     a knob touched (`value` 1) or let go (0): `index` the device's knob, 0-7 on the Move
//   Pad       a pad pressed (`value` its velocity, 1-127) or let go (0): `index` the device's pad, 0-31 on the Move
//             (bottom left first, rows of eight); they play the track too, unless the page takes them (screen_key_pads)
//   Pressure  a pad pressed harder: `index` the pad, `value` 0-127
// Touch, Pad and Pressure go to a page that takes the knobs (a device's own page, a Schwung module's).
enum class ScreenKey : uint8_t { Wheel = 0, Push = 1, Step = 2, Mute = 3, Erase = 4, Back = 5, Knob = 6, Touch = 7, Pad = 8, Pressure = 9 };
// The printed buttons a plug-in's page takes (its keys(), as SAMPLE_SCREEN_KEY_MUTE and _ERASE are), and Melodee's
// own: Back, and the knobs as turns (its page shows and moves its own values) instead of K1-K3 on its controls; the
// pads as its own keys while it says so (Schwung's keyboard typing on them): they play nothing then.
constexpr uint8_t screen_key_mute = 1, screen_key_erase = 2, screen_key_back = 4, screen_key_knobs = 8, screen_key_pads = 16;
struct ScreenInput {
    ScreenKey key = ScreenKey::Wheel;
    int32_t value = 0;
    bool shift = false;
    uint8_t index = 0; // Knob, Touch, Pad, Pressure: which
};

// A page's own lights (a Schwung module's pages light the knobs' rings, and the pads while its keyboard has them), as
// 0xRRGGBB, `none` where it leaves the light to Melodee. Sized for the largest device that shows them (the Move's 32
// pads and 8 knobs).
struct ScreenLights {
    static constexpr uint32_t none = 0xffffffffu;
    std::array<uint32_t, 32> pads;
    std::array<uint32_t, 8> knobs;
    ScreenLights() { pads.fill(none); knobs.fill(none); }
};

// What a page asks of the host that is not its own to do (a Schwung module's Module page: Swap Module, Remove Module,
// Auto Sample): the shell does it to the plug-in whose page it is.
struct ScreenAction {
    enum class Kind : uint8_t { None, Swap, Remove, Sample } kind = Kind::None;
    std::string path; // Swap: the plug-in file loaded in its place
};

} // namespace melodee
