// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/ui/paint.h"
#include "melodee/ui/font_data.h"
#include "melodee/ui/hdslave_flare.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <unordered_map>

namespace melodee::ui {
namespace {
unsigned face_in_use = 0; // Settings > SCREEN > Font (use_face())
bool tight = false;       // an outline face's letters closed up a little, for a string a hair too wide (Paint::narrow_for)

// An app's own typeface (use_app_face()): when set, every string is drawn in it, whatever use_face() says.
struct AppFace {
    std::vector<FaceFile> files; // one variable font, or the four weights
    float scale = 1, tracking = 0;
    bool ligatures = true;
    bool set() const { return !files.empty(); }
} app_face;

// The four weights of a variable font, cloned from its wght axis.
void load_weights(std::array<juce::Typeface::Ptr, 4>& out, const unsigned char* data, size_t size, const char* name) {
    auto base = juce::Typeface::createSystemTypefaceFor(data, size);
    if (!base) throw std::runtime_error(std::string("Cannot load the embedded font ") + name);
    const float weights[] {400, 500, 600, 700};
    for (size_t n = 0; n < out.size(); ++n) {
        juce::FontVariableSetting setting {"wght", weights[n]};
        auto face = base->cloneWithVariableSettings(juce::Span<const juce::FontVariableSetting>(&setting, 1));
        out[n] = face ? face : base;
    }
}

// One typeface per weight, cloned from a face's variable wght axis; each face
// loaded on first use.
const std::array<juce::Typeface::Ptr, 4>& typefaces() {
    // Never freed: JUCE's own glyph caches, torn down at exit after this, still point at the typefaces.
    if (app_face.set()) {
        static auto& own = *new std::array<juce::Typeface::Ptr, 4>;
        if (!own[0] && app_face.files.size() == 1) {
            load_weights(own, app_face.files[0].data, app_face.files[0].size, "of the app");
        } else if (!own[0]) {
            for (size_t n = 0; n < own.size(); ++n) {
                const auto& file = app_face.files[std::min(n, app_face.files.size() - 1)];
                own[n] = juce::Typeface::createSystemTypefaceFor(file.data, file.size);
                if (!own[n]) throw std::runtime_error("Cannot load the embedded font of the app");
            }
        }
        return own;
    }
    static auto& loaded = *new std::array<std::array<juce::Typeface::Ptr, 4>, face_data.size()>;
    auto& out = loaded[face_in_use];
    if (!out[0]) {
        const auto& data = face_data[face_in_use];
        load_weights(out, data.start, size_t(data.end - data.start), faces[face_in_use].name);
    }
    return out;
}

bool pixel_face() { return !app_face.set() && faces[face_in_use].em > 0; }

// A pixel face's size: the whole multiple of its grid whose capitals come
// nearest Rubik's (0.7 em) at `size`, never under 1x.
float pixel_size(float size) {
    const auto& f = faces[face_in_use];
    return std::max(1.0f, std::round(0.7f * size / f.cap)) * f.em;
}

juce::Font make_font(float size, Weight weight, bool caps) {
    // JUCE's kerning factor is a share of the font height (ascent + descent,
    // about 1.185 em for Rubik); capitals get type::caps_tracking. A pixel
    // face keeps its own one-pixel spacing, which tracking would smear.
    if (pixel_face()) return juce::Font(juce::FontOptions(typefaces()[size_t(weight)]).withPointHeight(pixel_size(size)));
    if (app_face.set()) { // the app's face: its own scale and spacing, the kerning factor a share of its own height
        auto options = juce::FontOptions(typefaces()[size_t(weight)]).withPointHeight(size * app_face.scale);
        if (!app_face.ligatures) options = options.withFeatureDisabled("liga");
        float tracking = app_face.tracking + (caps ? type::caps_tracking : 0) - (tight ? 0.04f : 0);
        if (tracking != 0) {
            const float height = juce::Font(juce::FontOptions(typefaces()[0]).withPointHeight(100)).getHeight() / 100;
            options = options.withKerningFactor(tracking / height);
        }
        return juce::Font(options);
    }
    auto options = juce::FontOptions(typefaces()[size_t(weight)]).withPointHeight(size * faces[face_in_use].scale);
    float tracking = (caps ? type::caps_tracking : 0) - (tight ? 0.04f : 0);
    if (tracking != 0) options = options.withKerningFactor(tracking / 1.185f);
    return juce::Font(options);
}

// `value` with each character the face in use has no glyph for put as plain
// text it has (most faces lack the arrow; the pixel faces some signs).
juce::String shown(const juce::String& value) {
    bool plain = true;
    for (auto c : value) if (c > 0x7e) { plain = false; break; }
    if (plain) return value;
    const auto& face = typefaces()[0];
    juce::String out;
    for (auto c : value) {
        if (c <= 0x7e || face->getNominalGlyphForCodepoint(c)) { out << juce::String::charToString(c); continue; }
        switch (c) {
        case 0x2192: out << "->"; break;
        case 0x2265: out << ">="; break;
        case 0x2264: out << "<="; break;
        case 0x00BD: out << "1/2"; break;
        case 0x00BE: out << "3/4"; break;
        case 0x2212: case 0x2013: case 0x2014: out << "-"; break;
        case 0x00D7: out << "x"; break;
        case 0x203A: out << ">"; break;
        case 0x2039: out << "<"; break;
        case 0x00B7: out << "."; break;
        default: out << juce::String::charToString(c); break;
        }
    }
    return out;
}

// Text costs most of a frame: JUCE shapes each string with HarfBuzz, and its
// own layout cache compares whole Fonts (names, features, variations) on every
// lookup. These caches key on plain values instead. They hold fonts, string
// widths and justified layouts, are used from one thread at a time (the screen
// thread, or a host tool) and are dropped whole when they grow past `most`,
// since a page reuses the same few hundred strings frame after frame.
struct Style {
    int size_hundredths; Weight weight; bool caps; unsigned face; bool tight;
    bool operator==(const Style& o) const { return size_hundredths == o.size_hundredths && weight == o.weight && caps == o.caps && face == o.face && tight == o.tight; }
    size_t hash() const { return size_t(size_hundredths) * 31u + size_t(weight) * 7u + size_t(caps) + size_t(face) * 1009u + size_t(tight) * 7919u; }
};
Style style_of(float size, Weight weight, bool caps) { return {int(std::lround(size * 100)), weight, caps, face_in_use, tight}; }

struct FontHash { size_t operator()(const Style& s) const { return s.hash(); } };

struct WidthKey {
    juce::String text; Style style;
    bool operator==(const WidthKey& o) const { return style == o.style && text == o.text; }
};
struct WidthHash { size_t operator()(const WidthKey& k) const { return size_t(k.text.hashCode64()) ^ (k.style.hash() << 1); } };

struct LayoutKey {
    juce::String text; Style style; float w, h; int justify;
    bool operator==(const LayoutKey& o) const {
        return style == o.style && w == o.w && h == o.h && justify == o.justify && text == o.text;
    }
};
struct LayoutHash {
    size_t operator()(const LayoutKey& k) const {
        return size_t(k.text.hashCode64()) ^ (k.style.hash() << 1) ^ (std::hash<float>()(k.w) << 3)
             ^ (std::hash<float>()(k.h) << 5) ^ (size_t(k.justify) << 7);
    }
};

std::vector<TextIssue>* audit = nullptr;

// The frame the audit sees (audit_text() starts one): each string's ink as drawn and not covered since, and the
// strings measured, for the checks Paint::text makes beside the box's (TextIssue's `why`).
struct Inked { juce::String text; juce::Rectangle<float> ink; std::vector<TextIssue> pending; }; // pending: reported at the frame's end unless covered
struct Measured { juce::String text; float size; Weight weight; bool caps; };
std::vector<Inked> inked;
std::vector<Measured> measured;
constexpr size_t measured_kept = 256;

template <typename Map> void bound(Map& map, size_t most) { if (map.size() >= most) map.clear(); }

const juce::Font& cached_font(float size, Weight weight, bool caps) {
    static std::unordered_map<Style, juce::Font, FontHash> fonts;
    auto key = style_of(size, weight, caps);
    auto found = fonts.find(key);
    if (found != fonts.end()) return found->second;
    bound(fonts, 256);
    return fonts.emplace(key, make_font(size, weight, caps)).first->second;
}

float cached_width(const juce::String& value, float size, Weight weight, bool caps) {
    static std::unordered_map<WidthKey, float, WidthHash> widths;
    WidthKey key {value, style_of(size, weight, caps)};
    auto found = widths.find(key);
    if (found != widths.end()) return found->second;
    bound(widths, 4096);
    float w = juce::GlyphArrangement::getStringWidth(cached_font(size, weight, caps), value);
    widths.emplace(std::move(key), w);
    return w;
}

// The layout juce::Graphics::drawText() builds, laid out once per string,
// style and box size.
const juce::GlyphArrangement& cached_layout(const juce::String& value, float size, Weight weight, bool caps,
                                            float w, float h, juce::Justification justify) {
    static std::unordered_map<LayoutKey, juce::GlyphArrangement, LayoutHash> layouts;
    LayoutKey key {value, style_of(size, weight, caps), w, h, justify.getFlags()};
    auto found = layouts.find(key);
    if (found != layouts.end()) return found->second;
    bound(layouts, 2048);
    juce::GlyphArrangement arrangement;
    arrangement.addCurtailedLineOfText(cached_font(size, weight, caps), value, 0, 0, w, false);
    arrangement.justifyGlyphs(0, arrangement.getNumGlyphs(), 0, 0, w, h, justify);
    return layouts.emplace(std::move(key), std::move(arrangement)).first->second;
}

bool word_char(juce::juce_wchar c) { return juce::CharacterFunctions::isLetterOrDigit(c); }

// The audit's checks on a string as drawn at x, y (its layout's ink, the clip and the screen, the strings drawn and
// measured before it in the frame), each a TextIssue with its `why`; then its ink is kept for the next.
void check_drawn(juce::Graphics& g, const juce::String& value, const juce::GlyphArrangement& layout, float x, float y,
                 float w, float h, const Paint::Text& style) {
    juce::Path path;
    layout.createPath(path);
    if (path.isEmpty()) return; // spaces
    const auto ink = path.getBounds().translated(x, y);
    const auto clip = g.getClipBounds().toFloat();
    const auto screen = juce::Rectangle<float>(0, 0, float(zone::width), float(zone::height));
    const float size = std::max(style.size, type::floor);
    if (!screen.intersects(ink) || !clip.intersects(ink)) return; // not seen at all
    std::vector<TextIssue> found;
    if (!screen.expanded(0.5f).contains(ink)) found.push_back({value, style.size, ink.getWidth(), ink.getWidth(), "off the screen"});
    else if (!clip.expanded(0.5f).contains(ink)) found.push_back({value, style.size, ink.getWidth(), ink.getWidth(), "cut by the clip"});
    if (h + 0.5f < size) found.push_back({value, style.size, size, h, "box shorter"});
    // A longer string in this style, the same up to the middle of a word, measured since the string drawn before and
    // too wide for the box: this one is it cut to fit (a loop dropping letters, an abbreviation by prefix).
    for (auto m = measured.rbegin(); m != measured.rend(); ++m) {
        if (m->size != size || m->weight != style.weight || m->caps != style.caps || m->text.length() <= value.length()) continue;
        if (!m->text.startsWith(value) || !word_char(value.getLastCharacter()) || !word_char(m->text[value.length()])) continue;
        if (juce::CharacterFunctions::isDigit(value.getLastCharacter()) && juce::CharacterFunctions::isDigit(m->text[value.length()])) continue; // 1 and 128: two numbers
        const float whole = cached_width(m->text, size, style.weight, style.caps);
        if (whole > w + 0.5f) {
            found.push_back({value, style.size, whole, ink.getWidth(), "shortened", m->text});
            break;
        }
    }
    const auto seen = ink.getIntersection(clip);
    for (const auto& other : inked) {
        if (other.text == value && other.ink.getPosition().getDistanceFrom(seen.getPosition()) < 0.5f) continue; // drawn again in place
        const auto both = other.ink.getIntersection(seen);
        if (both.getWidth() > 1 && both.getHeight() > 1) { found.push_back({value, style.size, both.getWidth(), both.getHeight(), "overlaps", other.text}); break; }
    }
    inked.push_back({value, seen, std::move(found)});
    measured.clear(); // what the next string's own fit measures
}

// A fill over strings drawn before it: opaque, it covers them (gone from the overlap check; one only partly under
// it is reported); a see-through one over the whole string dims it into the background, out of the check too. A
// line (under 3 px across: a playhead, a mark) crossing a string covers nothing.
void check_fill(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour c) {
    area = area.getIntersection(g.getClipBounds().toFloat());
    if (area.isEmpty()) return;
    const bool opaque = c.isOpaque() && area.getWidth() >= 3 && area.getHeight() >= 3;
    for (auto it = inked.begin(); it != inked.end();) {
        const auto both = area.getIntersection(it->ink);
        if (area.contains(it->ink)) { it = inked.erase(it); continue; }
        if (opaque && both.getWidth() > 1 && both.getHeight() > 1) {
            for (auto& issue : it->pending) audit->push_back(std::move(issue));
            audit->push_back({it->text, 0, both.getWidth(), both.getHeight(), "partly covered"});
            it = inked.erase(it);
            continue;
        }
        ++it;
    }
}
} // namespace

void use_face(unsigned face) { face_in_use = face % face_choices; }
void use_app_face(std::vector<FaceFile> files, float scale, float tracking, bool ligatures) { app_face = {std::move(files), scale, tracking, ligatures}; }
unsigned face_count() { return face_choices; }
const char* face_name(unsigned face) { return faces[face % faces.size()].name; }

juce::Font font(float size, Weight weight, bool caps) { return cached_font(std::max(size, type::floor), weight, caps); }

void audit_text(std::vector<TextIssue>* sink) {
    if (audit) // the frame's end: what is still seen reports what was found on it
        for (auto& drawn : inked) for (auto& issue : drawn.pending) audit->push_back(std::move(issue));
    audit = sink;
    inked.clear();
    measured.clear();
}
namespace { ControlsSeen* seen_controls = nullptr; }
void audit_controls(ControlsSeen* sink) { seen_controls = sink; }
ControlsSeen* controls_sink() { return seen_controls; }
void report_text_issue(const TextIssue& issue) { if (audit) audit->push_back(issue); }

float Paint::width(const juce::String& asked, const Text& style) const {
    auto value = shown(asked);
    if (audit && value.isNotEmpty()) { // a string measured: a shorter one drawn after it may be it cut to fit
        if (measured.size() >= measured_kept) measured.erase(measured.begin(), measured.begin() + measured_kept / 2);
        measured.push_back({value, std::max(style.size, type::floor), style.weight, style.caps});
    }
    return cached_width(value, std::max(style.size, type::floor), style.weight, style.caps);
}

// When `value` is wider than `w` in the face in use: a pixel face's narrow
// companion (it cannot shrink between its multiples), else an outline face
// other than Rubik a little tighter. Undone by the caller (restore_face).
unsigned Paint::narrow_for(const juce::String& value, const Text& style, float w) const {
    unsigned was = face_in_use;
    tight = false;
    if (width(value, style) <= w + 0.5f) return was;
    int narrow = app_face.set() ? -1 : faces[face_in_use].narrow;
    if (narrow >= 0) face_in_use = unsigned(narrow);
    else if ((face_in_use != 0 || app_face.set()) && !pixel_face()) tight = true;
    return was;
}

Paint::Text Paint::fit(const juce::String& value, Text style, float w, float smallest) const {
    smallest = std::max(smallest, type::floor);
    style.size = std::max(style.size, type::floor);
    while (style.size > smallest && width(value, style) > w) style.size = std::max(smallest, style.size - 0.5f);
    return style;
}

juce::StringArray Paint::wrap(const juce::String& value, Text& style, float w, int most) const {
    juce::StringArray words;
    words.addTokens(value, " ", "");
    words.removeEmptyStrings();
    style.size = std::max(style.size, type::floor);
    for (;;) {
        juce::StringArray lines;
        for (const auto& word : words) {
            if (lines.isEmpty()) { lines.add(word); continue; }
            auto joined = lines[lines.size() - 1] + " " + word;
            if (width(joined, style) <= w || lines.size() >= most) lines.set(lines.size() - 1, joined);
            else lines.add(word);
        }
        bool fits = true;
        for (const auto& line : lines) fits = fits && width(line, style) <= w;
        if (fits || style.size <= type::floor) return lines;
        style.size = std::max(type::floor, style.size - 0.5f);
    }
}

float Paint::text(const juce::String& original, float x, float y, float w, float h, const Text& asked,
                  juce::Justification justify) {
    auto value = shown(original);
    Text style = asked;
    style.size = std::max(style.size, type::floor);
    struct Back { unsigned face; ~Back() { face_in_use = face; tight = false; } } back {narrow_for(value, style, w)};
    if (audit && value.isNotEmpty()) {
        float needed = width(value, style);
        // Under the floor, wider than its box, or an ellipsis standing in for what does not fit: all fail the check.
        bool ellipsis = value.contains(juce::String::fromUTF8("\xe2\x80\xa6")) || value.contains("...");
        if (asked.size < type::floor || needed > w + 0.5f || ellipsis) audit->push_back({value, asked.size, needed, w});
    }
    // Colour and font stay set on g, as drawText() callers expect.
    g.setColour(style.colour);
    g.setFont(cached_font(style.size, style.weight, style.caps));
    if (value.isEmpty()) return 0;
    juce::Rectangle<float> area(x, y, w, h);
    if (g.clipRegionIntersects(area.getSmallestIntegerContainer()))
    {
        const auto& layout = cached_layout(value, style.size, style.weight, style.caps, w, h, justify);
        if (audit) check_drawn(g, value, layout, x, y, w, h, style);
        if (pixel_face() && layout.getNumGlyphs() > 0) { // the first glyph's corner and baseline on whole pixels, so every square is sharp
            const auto& first = layout.getGlyph(0);
            float gx = x + first.getLeft(), gy = y + first.getBaselineY();
            x += std::round(gx) - gx;
            y += std::round(gy) - gy;
        }
        layout.draw(g, juce::AffineTransform::translation(x, y));
    }
    return width(value, style);
}

// The HDSLAVE flare, decoded on first use (the screen thread's first HDSLAVE frame): an opaque, device-sized image
// for later blits; invalid if it does not decode to 320 x 240. Most of it is one flat colour, so it is kept with its
// commonest colour and, for each band of `band` rows, the columns where any pixel differs from it: background()
// fills the band flat and copies only those columns, the same pixels for a fraction of the work.
namespace {
struct Flare {
    static constexpr int band = 4;  // rows a band
    static constexpr int join = 64; // columns: runs closer than this are copied as one (a copy's own cost is about that)
    juce::Image image;
    juce::Colour flat;
    struct Piece { int x = 0; juce::Image image; }; // columns of a band to copy, as their own image
    std::vector<std::vector<Piece>> bands;          // per band: its pieces, none when it is all flat
};
} // namespace

static const Flare& hdslave_flare() {
    static const Flare flare = []() -> Flare {
        Flare made;
        juce::MemoryOutputStream png;
        if (!juce::Base64::convertFromBase64(png, hdslave_flare_png)) return made;
        auto image = juce::ImageFileFormat::loadFrom(png.getData(), png.getDataSize());
        if (image.getWidth() != zone::width || image.getHeight() != zone::height) return made;
        made.image = image.convertedToFormat(juce::Image::RGB);
        const int w = made.image.getWidth(), h = made.image.getHeight();
        const juce::Image::BitmapData pixels(made.image, juce::Image::BitmapData::readOnly);
        auto rgb = [&](int x, int y) {
            const auto* p = reinterpret_cast<const juce::PixelRGB*>(pixels.getPixelPointer(x, y));
            return (uint32_t(p->getRed()) << 16) | (uint32_t(p->getGreen()) << 8) | p->getBlue();
        };
        std::unordered_map<uint32_t, int> counts;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) ++counts[rgb(x, y)];
        uint32_t flat = 0;
        int most = -1;
        for (const auto& [value, n] : counts) if (n > most || (n == most && value < flat)) { most = n; flat = value; }
        made.flat = juce::Colour(uint8_t(flat >> 16), uint8_t(flat >> 8), uint8_t(flat), uint8_t(255));
        for (int top = 0; top < h; top += Flare::band) {
            const int rows = std::min(Flare::band, h - top);
            std::vector<Flare::Piece> pieces;
            int run_from = -1, run_to = -1; // the run being gathered, [from, to)
            auto close = [&] {
                if (run_from >= 0) pieces.push_back({run_from, made.image.getClippedImage({run_from, top, run_to - run_from, rows})});
                run_from = run_to = -1;
            };
            for (int x = 0; x < w; ++x) {
                bool differs = false;
                for (int y = top; y < top + rows && !differs; ++y) differs = rgb(x, y) != flat;
                if (!differs) continue;
                if (run_from >= 0 && x - run_to >= Flare::join) close();
                if (run_from < 0) run_from = x;
                run_to = x + 1;
            }
            close();
            made.bands.push_back(std::move(pieces));
        }
        return made;
    }();
    return flare;
}

bool hdslave_flare_ready() { return hdslave_flare().image.isValid(); }

void Paint::background(int y, int height) {
    if (palette().backdrop == Backdrop::HdslaveFlare) {
        const auto& flare = hdslave_flare();
        if (flare.image.isValid()) {
            // The flare is opaque: for the text audit it covers the band as a fill of BG would.
            if (audit) check_fill(g, juce::Rectangle<float>(0, float(y), float(zone::width), float(height)), colour::bg.withAlpha(1.0f));
            juce::Graphics::ScopedSaveState state(g);
            g.reduceClipRegion(0, y, zone::width, height);
            g.setOpacity(1.0f);
            // Drawn 1:1 the split is exact: a flat fill writes the very pixels the copy would. Scaled, the image
            // is resampled, so it is copied whole as before.
            if (g.getInternalContext().getPhysicalPixelScaleFactor() != 1.0f) {
                g.drawImageAt(flare.image, 0, 0);
                return;
            }
            const int bottom = std::min(zone::height, y + height);
            g.setColour(flare.flat);
            for (int top = std::max(0, y) / Flare::band * Flare::band; top < bottom; top += Flare::band) {
                const auto& pieces = flare.bands[size_t(top / Flare::band)];
                if (pieces.size() != 1 || pieces[0].x != 0 || pieces[0].image.getWidth() != zone::width)
                    g.fillRect(0, top, zone::width, std::min(Flare::band, zone::height - top));
                for (const auto& piece : pieces) g.drawImageAt(piece.image, piece.x, top);
            }
            return;
        }
    }
    if (y == 0 && height == zone::height) {
        if (audit) check_fill(g, juce::Rectangle<float>(0, 0, float(zone::width), float(zone::height)), colour::bg);
        g.fillAll(colour::bg);
    } else fill(0, y, zone::width, height, colour::bg);
}

void Paint::fill(float x, float y, float w, float h, juce::Colour c, float radius) {
    if (audit) check_fill(g, {x, y, w, h}, c);
    g.setColour(c);
    radius = corner(radius);
    if (radius > 0) g.fillRoundedRectangle(x, y, w, h, radius);
    else g.fillRect(juce::Rectangle<float>(x, y, w, h));
}

void Paint::ring(float x, float y, float w, float h, juce::Colour c, float radius, float thickness) {
    g.setColour(c);
    float half = thickness / 2;
    g.drawRoundedRectangle(x + half, y + half, w - thickness, h - thickness, corner(radius), thickness);
}

void Paint::circle(float cx, float cy, float r, juce::Colour c) {
    g.setColour(c);
    g.fillEllipse(cx - r, cy - r, 2 * r, 2 * r);
}

void Paint::dim_zone(int y, int h, float amount) { fill(0, float(y), float(zone::width), float(h), colour::bg.withAlpha(amount)); }

} // namespace melodee::ui
