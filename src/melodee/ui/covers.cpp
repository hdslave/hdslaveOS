// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/ui/covers.h"
#include "melodee/shell/packs.h"
#include "melodee/ui/tokens.h"
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <list>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace melodee::ui {
namespace {

constexpr int master_side = 512;      // a cover is kept no larger than this before it is cut to the sizes drawn
constexpr size_t masters_kept = 8;    // the covers last read, whole
constexpr size_t sizes_kept = 96;     // and the pieces drawn
constexpr size_t wants_kept = 32;     // covers asked for and not made yet; the oldest go first
constexpr size_t largest_file = 32u << 20;

// Half the size, each pixel the mean of four: scaling down by halves first keeps a cover's detail from aliasing.
juce::Image halved(const juce::Image& in) {
    const int w = std::max(1, in.getWidth() / 2), h = std::max(1, in.getHeight() / 2);
    juce::Image out(juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
    juce::Image::BitmapData from(in, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData to(out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int x0 = std::min(2 * x, in.getWidth() - 1), x1 = std::min(2 * x + 1, in.getWidth() - 1);
            const int y0 = std::min(2 * y, in.getHeight() - 1), y1 = std::min(2 * y + 1, in.getHeight() - 1);
            const juce::Colour a = from.getPixelColour(x0, y0), b = from.getPixelColour(x1, y0), c = from.getPixelColour(x0, y1), d = from.getPixelColour(x1, y1);
            auto mean = [](int p, int q, int r, int s) { return uint8_t((p + q + r + s + 2) / 4); };
            to.setPixelColour(x, y, juce::Colour(mean(a.getRed(), b.getRed(), c.getRed(), d.getRed()), mean(a.getGreen(), b.getGreen(), c.getGreen(), d.getGreen()),
                                                 mean(a.getBlue(), b.getBlue(), c.getBlue(), d.getBlue()), mean(a.getAlpha(), b.getAlpha(), c.getAlpha(), d.getAlpha())));
        }
    return out;
}

// The middle of `master` with the box's shape, scaled to w x h.
juce::Image fitted(const juce::Image& master, int w, int h) {
    const int mw = master.getWidth(), mh = master.getHeight();
    const double want = double(w) / double(h), have = double(mw) / double(mh);
    juce::Rectangle<int> part = have > want ? juce::Rectangle<int>((mw - int(mh * want)) / 2, 0, std::max(1, int(mh * want)), mh)
                                            : juce::Rectangle<int>(0, (mh - int(mw / want)) / 2, mw, std::max(1, int(mw / want)));
    juce::Image image = master.getClippedImage(part).createCopy();
    while (image.getWidth() >= 2 * w && image.getHeight() >= 2 * h) image = halved(image);
    return image.rescaled(w, h, juce::Graphics::highResamplingQuality);
}

// A picture's bytes, from its file or from inside its .xpn, decoded and brought down to master_side.
juce::Image read(const packs::Art& art) {
    juce::MemoryBlock data;
    if (art.entry.empty()) {
        const juce::File file(art.file);
        if (file.getSize() <= 0 || size_t(file.getSize()) > largest_file || !file.loadFileAsData(data)) return {};
    } else {
        juce::ZipFile zip {juce::File(art.file)};
        const int n = zip.getIndexOfFileName(art.entry, true);
        const auto* entry = n >= 0 ? zip.getEntry(n) : nullptr;
        if (!entry || size_t(entry->uncompressedSize) > largest_file) return {};
        std::unique_ptr<juce::InputStream> in(zip.createStreamForEntry(n));
        if (!in) return {};
        in->readIntoMemoryBlock(data);
    }
    if (!data.getSize()) return {};
    juce::Image image = juce::ImageFileFormat::loadFrom(data.getData(), data.getSize());
    if (!image.isValid()) return {};
    image = image.convertedToFormat(juce::Image::ARGB);
    while (std::max(image.getWidth(), image.getHeight()) >= 2 * master_side) image = halved(image);
    const int side = std::max(image.getWidth(), image.getHeight());
    if (side > master_side)
        image = image.rescaled(image.getWidth() * master_side / side, image.getHeight() * master_side / side, juce::Graphics::highResamplingQuality);
    return image;
}

template <typename Map> void keep_recent(Map& map, std::list<std::string>& order, const std::string& key, size_t most) {
    order.remove(key);
    order.push_front(key);
    while (order.size() > most) { map.erase(order.back()); order.pop_back(); }
}

class Covers {
public:
    juce::Image get(const std::string& path, int w, int h) {
        const std::string key = path + '|' + std::to_string(w) + 'x' + std::to_string(h);
        std::unique_lock<std::mutex> guard(lock);
        if (auto it = sized.find(key); it != sized.end()) return it->second;
        if (none.count(path)) return {};
        if (at_once) {
            guard.unlock();
            make(path, w, h);
            guard.lock();
            auto it = sized.find(key);
            return it == sized.end() ? juce::Image() : it->second;
        }
        auto same = [&](const Want& q) { return q.path == path && q.w == w && q.h == h; };
        if (!same(making) && std::none_of(wanted.begin(), wanted.end(), same)) {
            wanted.push_back({path, w, h});
            while (wanted.size() > wants_kept) wanted.pop_front(); // scrolled past: drawn again, it is asked again
            if (!started) { started = true; std::thread([this] { run(); }).detach(); }
            wake.notify_one();
        }
        return {};
    }
    void set_at_once(bool now) { std::lock_guard<std::mutex> guard(lock); at_once = now; }
    void put(const std::string& path, const juce::Image& image) {
        std::lock_guard<std::mutex> guard(lock);
        own[path] = image.convertedToFormat(juce::Image::ARGB);
        none.erase(path);
    }

private:
    struct Want { std::string path; int w = 0, h = 0; };
    std::mutex lock;
    std::condition_variable wake;
    std::deque<Want> wanted; // the last asked at the back, made first: the cover in view before those scrolled past
    Want making;             // the one being made now
    bool started = false, at_once = false;
    std::map<std::string, juce::Image> sized, masters, own;
    std::list<std::string> sized_order, master_order;
    std::set<std::string> none, unreadable;

    void run() {
        for (;;) {
            {
                std::unique_lock<std::mutex> guard(lock);
                wake.wait(guard, [this] { return !wanted.empty(); });
                making = wanted.back();
                wanted.pop_back();
            }
            make(making.path, making.w, making.h); // only this thread writes `making`: read here without the lock
            std::lock_guard<std::mutex> guard(lock);
            making = {};
        }
    }
    // Reads the card (packs::art_for, the picture): this thread, or the preview tool's.
    juce::Image master_for(const std::string& path) {
        {
            std::lock_guard<std::mutex> guard(lock);
            if (auto it = own.find(path); it != own.end()) return it->second;
        }
        const packs::Art art = packs::art_for(path);
        if (art.empty()) return {};
        const std::string key = art.key();
        {
            std::lock_guard<std::mutex> guard(lock);
            if (auto it = masters.find(key); it != masters.end()) { keep_recent(masters, master_order, key, masters_kept); return it->second; }
            if (unreadable.count(key)) return {};
        }
        juce::Image image = read(art);
        std::lock_guard<std::mutex> guard(lock);
        if (!image.isValid()) { unreadable.insert(key); return {}; }
        masters[key] = image;
        keep_recent(masters, master_order, key, masters_kept);
        return image;
    }
    void make(const std::string& path, int w, int h) {
        const juce::Image master = master_for(path);
        juce::Image piece = master.isValid() && w > 0 && h > 0 ? fitted(master, w, h) : juce::Image();
        std::lock_guard<std::mutex> guard(lock);
        if (!piece.isValid()) { none.insert(path); return; }
        const std::string key = path + '|' + std::to_string(w) + 'x' + std::to_string(h);
        sized[key] = piece;
        keep_recent(sized, sized_order, key, sizes_kept);
    }
};

Covers& covers() {
    static Covers* kept = new Covers; // left at exit: its thread may be reading
    return *kept;
}

} // namespace

juce::Image cover_image(const std::string& path, int w, int h) { return path.empty() ? juce::Image() : covers().get(path, w, h); }

bool draw_cover(Paint& p, const std::string& path, float x, float y, float w, float h, float radius) {
    if (path.empty() || w < 1 || h < 1) return false;
    const float s = std::max(1.0f, p.g.getInternalContext().getPhysicalPixelScaleFactor());
    const int pw = std::max(1, int(std::lround(w * s))), ph = std::max(1, int(std::lround(h * s)));
    const juce::Image image = cover_image(path, pw, ph);
    if (!image.isValid()) return false;
    const float rx = std::round(x * s) / s, ry = std::round(y * s) / s, rw = float(pw) / s, rh = float(ph) / s;
    juce::Path shape;
    shape.addRoundedRectangle(rx, ry, rw, rh, radius);
    p.g.saveState();
    p.g.reduceClipRegion(shape);
    p.g.setOpacity(1.0f);
    p.g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    p.g.drawImage(image, juce::Rectangle<float>(rx, ry, rw, rh));
    p.g.restoreState();
    return true;
}

void draw_monogram(Paint& p, const juce::String& name, float x, float y, float size, float radius) {
    uint32_t hash = 2166136261u;
    for (auto c : name.toLowerCase()) hash = (hash ^ uint32_t(c)) * 16777619u;
    p.fill(x, y, size, size, slot_colour(hash % 15), radius); // the sixteenth, grey, left out
    const juce::String letters(packs::monogram(name.toStdString()));
    p.text(letters, x, y, size, size, {std::max(type::floor, std::round(size * 0.36f)), Weight::SemiBold, colour::bg, false}, juce::Justification::centred);
}

void covers_at_once(bool now) { covers().set_at_once(now); }
void put_cover(const std::string& path, const juce::Image& image) { covers().put(path, image); }

} // namespace melodee::ui
