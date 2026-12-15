// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/console/console.h"
#include "melodee/shell/snapshot.h"
#include "drivers/display_canvas.h"
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <functional>

// The console's frame on a panel larger than the MPC's (the Brick's 1024 x
// 768, D2): the page and its overlays at the screen's place on the canvas
// (x3, 960 x 720, 32 px in), the focus and the Actions sheet over it, a hint
// bar the panel's width under it (the keys that do something now), the
// track's colour in the left margin and the main level's meters in the
// right. Screen thread.
namespace melodee::console {

// One hint: a key (a letter in a ring, a name in a pill, or the D-pad with the arms that act lit) and its verb.
struct Hint {
    juce::String keys;   // "A", "L1 R1", "MENU"; empty: the D-pad
    uint8_t arms = 0;    // the D-pad's arms that act: 1 up, 2 down, 4 left, 8 right
    juce::String verb;
};
constexpr unsigned hint_max = 8;
// The hints for what has focus now: the layer, a sheet or the MENU open, Select held, the focus zone.
// `keys` and `cards` are the soft row's and the cards' names as the page drew them.
unsigned hints(const Snapshot& s, const View& v, const SoftRow& row, const std::array<juce::String, 3>& keys,
               const std::array<juce::String, 3>& cards, std::array<Hint, hint_max>& out);

struct Levels { float left = 0, right = 0; }; // the main mix's peaks, 0..1
constexpr int hint_bar_height = 48;

// The frame drawn a frame at a time. Drawing the page at x3 costs four to five times its 320 x 240 (11 to 32 ms a
// page on the Brick's A133), so each frame is drawn at 320 x 240 first, compared with the last, and drawn at the
// panel's scale only inside what changed (a moving playhead, a card's value): the image keeps the rest. The hint
// bar is drawn again only when its hints change.
class Frame {
public:
    // `page` paints the screen at 320 x 240 (the transform set); `paged`: it is the page (the boot animation and the
    // screensaver go to the panel at 320 x 240, scaled); `whole`: the image holds something else, all of it again.
    // Returns the soft row the page drew, for the console's tabs.
    SoftRow draw(juce::Graphics& g, const DisplayCanvas& canvas, const Snapshot& s, const View& v, Levels levels,
                 const std::function<void(juce::Graphics&)>& page, bool paged, bool whole);
    // The area of the screen (320 x 240 pixels) the last draw() painted at the panel's scale.
    int redrawn() const { return redrawn_area; }

private:
    juce::Image small {juce::Image::ARGB, 320, 240, true}, shown {juce::Image::ARGB, 320, 240, true};
    bool valid = false;
    std::array<Hint, hint_max> hints_shown {};
    unsigned hints_count = ~0u;
    bool live_shown = false;
    uint32_t accent_shown = 0;
    int redrawn_area = 0;
};

// The whole canvas at once (the previews).
SoftRow draw_frame(juce::Graphics& g, const DisplayCanvas& canvas, const Snapshot& s, const View& v, Levels levels,
                   const std::function<void(juce::Graphics&)>& page);

} // namespace melodee::console
