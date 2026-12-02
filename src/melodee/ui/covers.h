// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/ui/paint.h"
#include <juce_graphics/juce_graphics.h>
#include <string>

// Cover art on the screen (shell/packs.h finds where it is): read, decoded and scaled on a thread of its own, kept
// at the sizes drawn. Screen thread: nothing here waits for the card; a cover not in yet draws as nothing (the page
// draws what stands for it) and comes in a frame or so later.
namespace melodee::ui {

// The cover of `path` (a folder, an .xpn, a program, a sample) at w x h pixels, cropped from its middle to fill;
// invalid until it is in, and for a path with none.
juce::Image cover_image(const std::string& path, int w, int h);
// Draws it in the box with rounded corners, at the screen's own pixels; false when there is nothing to draw (yet).
bool draw_cover(Paint& p, const std::string& path, float x, float y, float w, float h, float radius);
// What stands for a missing cover: the name's monogram (packs::monogram) in the background colour on a track colour
// picked by the name, so each pack keeps its own.
void draw_monogram(Paint& p, const juce::String& name, float x, float y, float size, float radius);

// The preview tool: decode on the calling thread (a frame drawn once has its covers), and covers of its own for the
// made-up paths it lists.
void covers_at_once(bool now);
void put_cover(const std::string& path, const juce::Image& image);

} // namespace melodee::ui
