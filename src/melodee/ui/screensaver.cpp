// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/ui/screensaver.h"
#include "melodee/shell/screensaver.h"
#include "melodee/ui/covers.h"
#include "melodee/ui/paint.h"
#include "melodee/ui/tokens.h"
#include <algorithm>
#include <cmath>

namespace melodee::ui {
namespace {
float brightness(const juce::PixelARGB& p) { return 0.3f * p.getRed() + 0.59f * p.getGreen() + 0.11f * p.getBlue(); } // premultiplied
}

bool Screensaver::shows(uint8_t choice, uint32_t now, uint32_t touched, bool busy) {
    bool due = screensaver::due(choice, now, touched, busy);
    if (due && !on) { // somewhere new each time, from the clock
        if (!loaded) load();
        began = now;
        x0 = int(now * 2654435761u >> 7);
        y0 = int(now * 2246822519u >> 9);
    }
    on = due;
    return on && logo.isValid();
}

// hdslaveOS: the name hdslaveOS, not Melodee's boot logo, which a fork's public build may not carry (THIRD_PARTY.md,
// Boot film). Set in Rubik Bold, light at the top falling to a shade at the bottom so tint() has a range to keep, and
// cropped to its pixels: about the size of upstream's logo at two thirds (135 x 23).
void Screensaver::load() {
    loaded = true;
    constexpr int room_w = 220, room_h = 48;
    juce::Image art(juce::Image::ARGB, room_w, room_h, true);
    {
        juce::Graphics g(art);
        use_face(0); // the screen thread's; every page frame sets the face picked again before it draws
        g.setFont(font(28, Weight::Bold));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffffffffu), 0, 10, juce::Colour(0xff7a7a7au), 0, 36, false));
        g.drawText("hdslaveOS", 0, 0, room_w, room_h, juce::Justification::centred, false);
    }
    juce::Rectangle<int> used;
    {
        juce::Image::BitmapData pixels(art, juce::Image::BitmapData::readOnly);
        int left = art.getWidth(), right = 0, top = art.getHeight(), bottom = 0;
        for (int y = 0; y < art.getHeight(); ++y)
            for (int x = 0; x < art.getWidth(); ++x)
                if (pixels.getPixelColour(x, y).getAlpha()) {
                    left = std::min(left, x); right = std::max(right, x + 1);
                    top = std::min(top, y); bottom = std::max(bottom, y + 1);
                }
        if (left >= right || top >= bottom) return;
        used = {left, top, right - left, bottom - top};
    }
    logo = art.getClippedImage(used).createCopy().convertedToFormat(juce::Image::ARGB);
    tinted = logo.createCopy();
    tinted_argb = ground_argb = 0;
    juce::Image::BitmapData pixels(logo, juce::Image::BitmapData::readOnly);
    darkest = 255, lightest = 0;
    for (int y = 0; y < logo.getHeight(); ++y) {
        auto* line = reinterpret_cast<const juce::PixelARGB*>(pixels.getLinePointer(y));
        for (int x = 0; x < logo.getWidth(); ++x)
            if (line[x].getAlpha() > 128) { // the edges' blend left out
                float b = brightness(line[x]) * 255.0f / line[x].getAlpha();
                darkest = std::min(darkest, b); lightest = std::max(lightest, b);
            }
    }
}

// The logo in `colour`, its light and shade kept: its darkest pixel takes one end, its lightest the other. On a dark
// screen the shade is the colour at a third and the light the colour lifted toward white; on a light one (DAY, LCD)
// the shade is the colour itself, as ink, and the light the colour half way to the ground, so the letters keep apart.
void Screensaver::tint(juce::Colour colour, juce::Colour ground, bool light_ground) {
    if (colour.getARGB() == tinted_argb && ground.getARGB() == ground_argb) return;
    tinted_argb = colour.getARGB();
    ground_argb = ground.getARGB();
    const juce::Colour shade = light_ground ? colour : colour.withMultipliedBrightness(0.35f);
    const juce::Colour lit = light_ground ? colour.interpolatedWith(ground, 0.55f) : colour.interpolatedWith(juce::Colours::white, 0.12f);
    juce::Image::BitmapData from(logo, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData to(tinted, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < logo.getHeight(); ++y) {
        auto* in = reinterpret_cast<const juce::PixelARGB*>(from.getLinePointer(y));
        auto* out = reinterpret_cast<juce::PixelARGB*>(to.getLinePointer(y));
        for (int x = 0; x < logo.getWidth(); ++x) {
            const float a = in[x].getAlpha() / 255.0f;
            if (a <= 0) { out[x].setARGB(0, 0, 0, 0); continue; }
            const float t = std::clamp((brightness(in[x]) / a - darkest) / std::max(lightest - darkest, 1.0f), 0.0f, 1.0f);
            const auto c = shade.interpolatedWith(lit, t);
            auto channel = [&](uint8_t v) { return uint8_t(float(v) * a + 0.5f); }; // premultiplied
            out[x].setARGB(in[x].getAlpha(), channel(c.getRed()), channel(c.getGreen()), channel(c.getBlue()));
        }
    }
}

void Screensaver::draw(juce::Graphics& g, uint32_t now, const std::string& cover) {
    g.fillAll(colour::bg);
    if (!cover.empty()) { // a cover 100 px square, at the screen's own pixels, its corners rounded
        constexpr int side = 100;
        const float scale = std::max(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int pixels = int(std::lround(side * scale));
        const juce::Image art = cover_image(cover, pixels, pixels);
        if (art.isValid()) {
            const auto at = screensaver::place(now - began, side, side, zone::width, zone::height, x0, y0);
            juce::Path shape;
            shape.addRoundedRectangle(float(at.x), float(at.y), float(side), float(side), 4.0f);
            g.saveState();
            g.reduceClipRegion(shape);
            g.drawImage(art, juce::Rectangle<float>(float(at.x), float(at.y), float(side), float(side)));
            g.restoreState();
            return;
        }
    }
    if (!logo.isValid()) return;
    auto at = screensaver::place(now - began, logo.getWidth(), logo.getHeight(), zone::width, zone::height, x0, y0);
    // A track colour a bounce, five tracks on each time (well apart from the last), the greys left out unless the
    // palette has nothing else.
    unsigned vivid[16], count = 0;
    for (unsigned k = 0; k < 16; ++k)
        if (slot_colour(k * 5).getSaturation() >= 0.3f) vivid[count++] = k * 5;
    tint(slot_colour(count ? vivid[at.bounces % count] : at.bounces * 5), colour::bg, palette().light);
    g.drawImageAt(tinted, at.x, at.y);
}

} // namespace melodee::ui
