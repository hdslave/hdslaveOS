// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/move/bindings.h"
#include "surface/leds.h"
#include "surface/move_lights.h"
#include <array>
#include <cstdint>

namespace melodee {

class Context;

namespace move {

// Ableton Move's own lights (docs/MOVE_CONTROLS.md, "Lights") from the shell's state, as the MPC's come from
// Shell::lights(): the 32 pads as what a press does there, the steps, the icons under them, the track buttons in
// their tracks' colours, the transport and the white buttons lit where they have a job (the table's rows,
// melodee/move/bindings.*). MIDI thread, under the shell's lock (MoveLayer::lights()); the tests call it too.
struct LightScene {
    const Context& c;
    bindings::Where where;
    uint16_t held = 0;               // what the layer holds (bindings::held)
    int held_track = -1;             // the track button held first (0-3), -1 none
    bool shift = false;              // Shift down (or locked)
    bool shift_locked = false;       // Shift locked (a double press): its light blinks
    uint32_t now = 0;                // ms
    const std::array<int8_t, move_surface::pads>* sounding = nullptr; // the shell pad a Move pad holds + 1
    const std::array<Rgb, 16>* mpc_pads = nullptr; // the MPC's sixteen as Shell::lights() lit them, for the pages that keep its pads
};

void move_lights(const LightScene& scene, MoveLights& out);

// The colours the Move's lights use, as RGB the driver puts on its palette.
namespace shades {
constexpr MoveRgb off {}, white {255, 255, 255}, light_grey {89, 89, 89}, dark_grey {26, 26, 26};
constexpr MoveRgb red {255, 0, 0}, green {0, 255, 0}, blue {0, 0, 255}, azure {0, 116, 252}, pink {255, 77, 196};
constexpr uint8_t white_dim = 32, white_mid = 128, white_bright = 248; // a white button's or icon's levels
constexpr float dim = 0.3f, dark = 0.1f;                                 // a colour's dim and dark versions
}

} // namespace move
} // namespace melodee
