// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/ui/icon.h"
#include "melodee/ui/paint.h"
#include <cstdint>

// Melodee's glyphs: small line drawings that stand in for words (a card, a
// computer, eject, the monitor, a cut, the effect families). Each is drawn on
// a 24 unit grid from SVG path data, so the screens and the design boards
// share one set. Screen thread (and the host preview tool) only.
namespace melodee::ui {

// Draws `icon` in a `size` square with its top left at x, y; lines `stroke`
// device pixels wide whatever the size.
void icon(Paint& p, Icon icon, float x, float y, float size, juce::Colour c, float stroke = 1.4f);
// Freeze plan F2d: the deep freeze glyph with its colours given (Icon::DeepSnow: a tile of `c`, the flake in the
// background's colour); on a filled pad, a tile of the background with the flake in the pad's colour.
void deep_snow(Paint& p, float x, float y, float size, juce::Colour tile, juce::Colour flake, float stroke = 1.4f);

// SVG path data (absolute M L H V C Q A Z) as a JUCE path: the part of
// juce_gui_basics' Drawable::parseSVGPath the glyphs need, kept here so the
// app links juce_graphics alone.
juce::Path svg_path(const char* data);

} // namespace melodee::ui
