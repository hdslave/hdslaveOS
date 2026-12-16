// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// The Device View (shell/device_view.h).
#include "melodee/shell/device_view.h"
#include "melodee/shell/track_copy.h"
#include "melodee/pages/page.h"
#include "melodee/shell/context.h"
#include "melodee/shell/features.h"
#include "melodee/shell/mute_mode.h"
#include "melodee/plugin/plugin_rack.h"
#include "melodee/shell/screen_view.h"
#include "melodee/shell/stage_map.h"
#include <algorithm>

namespace melodee {

namespace {
using Kind = DeviceItem::Kind;

void effects(std::vector<DeviceItem>& out, const Chain& chain, Kind kind) {
    const unsigned count = chain.count();
    for (unsigned n = 0; n < count; ++n) out.push_back({kind, uint8_t(n), false});
    if (count < chain.size) out.push_back({kind, uint8_t(count), true});
}

// Stage on the first page of `kind` for the track, if its engine has one.
bool stage_on(Context& c, StageKind kind) {
    if (!stage_find(c.track().engine, kind).found) return false;
    if (c.ui.page != PageId::Stage) c.open(PageId::Stage);
    stage_go(c.ui, c.track().engine, kind);
    return true;
}

DeviceItem in_focus(const Context& c, std::vector<DeviceItem>& items) {
    items = device_items(c.project, c.ui);
    return items.empty() ? DeviceItem {} : items[std::min<size_t>(c.ui.device_focus, items.size() - 1)];
}

// The item's page, so K1-K3 turn it.
void show(Context& c, const DeviceItem& item) {
    const auto& t = c.track();
    const bool kit = t.engine == EngineKind::Sampler;
    switch (item.kind) {
    case Kind::Track: if (!stage_on(c, StageKind::Preset) && !stage_on(c, StageKind::PluginSound)) stage_on(c, StageKind::Mix); break;
    case Kind::Arp: stage_on(c, StageKind::Arp); break;
    case Kind::Chord: stage_on(c, StageKind::Chord); break;
    case Kind::Sound:
        if (kit) stage_on(c, StageKind::Trim);
        else if (!stage_on(c, StageKind::Params) && !stage_on(c, StageKind::PluginEdit)) stage_on(c, StageKind::Preset);
        break;
    case Kind::PadFx:
        c.ui.fx_cursor[UiState::cursor_of(pad_chain(c.ui.track, t.last_pad % sampler_pads))] = item.slot;
        if (c.ui.page != PageId::PadFx) c.open(PageId::PadFx);
        break;
    case Kind::TrackFx:
        stage_on(c, StageKind::Fx);
        c.ui.fx_cursor[UiState::cursor_of(c.ui.track)] = item.slot;
        break;
    }
}
} // namespace

std::vector<DeviceItem> device_items(const Project& project, const UiState& ui) {
    std::vector<DeviceItem> out;
    const auto& t = project.tracks[ui.track % track_count];
    out.push_back({Kind::Track, 0, false});
    if (!t.used()) return out;
    const bool kit = t.engine == EngineKind::Sampler;
    if (!kit && stage_find(t.engine, StageKind::Arp).found) out.push_back({Kind::Arp, 0, false});
    if (!kit && stage_find(t.engine, StageKind::Chord).found) out.push_back({Kind::Chord, 0, false});
    out.push_back({Kind::Sound, 0, false});
    if (kit) effects(out, project.chain(pad_chain(ui.track % track_count, t.last_pad % sampler_pads)), Kind::PadFx);
    effects(out, t.fx, Kind::TrackFx);
    return out;
}

void device_focus(Context& c, int delta) {
    auto items = device_items(c.project, c.ui);
    c.ui.device_focus = uint8_t(std::clamp(int(std::min<size_t>(c.ui.device_focus, items.size() - 1)) + delta, 0, int(items.size()) - 1));
    show(c, items[c.ui.device_focus]);
}

void device_page(Context& c, int delta) {
    auto& t = c.track();
    if (!t.used()) return;
    const auto& g = stage_groups(t.engine);
    const StageSkip skip = stage_skip(c.project, c.ui, t);
    std::vector<StageAt> pages;
    for (unsigned group = 0; group < 3; ++group) {
        if (!stage_has(g, group) || stage_opens_edit(t, group)) continue;
        for (unsigned sub = 0; sub < stage_count(g, group); ++sub) if (!stage_skips(g, group, sub, skip)) pages.push_back({group, sub});
    }
    if (pages.empty()) return;
    const StageAt at = stage_at(c.ui, t, skip);
    int now = 0;
    for (size_t n = 0; n < pages.size(); ++n) if (pages[n].group == at.group && pages[n].sub == at.sub) now = int(n);
    const int next = std::clamp(now + (c.ui.page == PageId::Stage ? delta : 0), 0, int(pages.size()) - 1);
    if (c.ui.page != PageId::Stage) c.open(PageId::Stage);
    stage_go(c.ui, pages[size_t(next)].group, pages[size_t(next)].sub);
}

bool device_push(Context& c) {
    std::vector<DeviceItem> items;
    const DeviceItem item = in_focus(c, items);
    if (!item.plus) return false;
    show(c, item); // its FX page at the plus: the page's own push picks there
    page_spec(c.ui.page).push(c);
    return true;
}

void device_remove(Context& c) {
    std::vector<DeviceItem> items;
    const DeviceItem item = in_focus(c, items);
    auto& t = c.track();
    if (item.kind == Kind::Sound) {
        if (t.engine == EngineKind::Sampler) { if (t.pads[t.last_pad % sampler_pads].used()) c.delete_pad(t.last_pad % sampler_pads); }
        else remove_sound(c, c.ui.track); // the module out, the track stays: one undo step
        return;
    }
    if ((item.kind != Kind::TrackFx && item.kind != Kind::PadFx) || item.plus) return;
    const unsigned chain = item.kind == Kind::TrackFx ? c.ui.track : pad_chain(c.ui.track, t.last_pad % sampler_pads);
    c.set_effect(chain, item.slot, EffectKind::None); // the rest close up
    items = device_items(c.project, c.ui);
    c.ui.device_focus = uint8_t(std::min<size_t>(c.ui.device_focus, items.size() - 1));
}

void device_copy(Context& c) {
    std::vector<DeviceItem> items;
    const DeviceItem item = in_focus(c, items);
    auto& t = c.track();
    if (item.kind != Kind::TrackFx && item.kind != Kind::PadFx) return;
    const unsigned chain = item.kind == Kind::TrackFx ? c.ui.track : pad_chain(c.ui.track, t.last_pad % sampler_pads);
    if (c.ui.fx_copied_chain < 0) { // the first push: the effect kept
        if (item.plus) return;
        c.ui.fx_copied_chain = int32_t(chain);
        c.ui.fx_copied_slot = item.slot;
        c.notice(ui::Icon::Copy, "Copied");
        return;
    }
    const EffectSlot copied = c.project.chain(unsigned(c.ui.fx_copied_chain)).slots[c.ui.fx_copied_slot % max_slots];
    if (!copied.used()) return;
    auto& to = c.project.chain(chain);
    if (unsigned(chain) == unsigned(c.ui.fx_copied_chain) && item.slot == c.ui.fx_copied_slot) return; // onto itself
    if (item.slot >= to.size) return;
    to.slots[item.slot] = copied; // over the one there, or onto the plus: after the last
    c.split_shared_plugins();     // a plug-in's copy plays one of its own
    c.sync_chain(chain);
    c.dirty = true;
    c.notice(ui::Icon::Copy, "Pasted");
}

namespace {
// Whether `entry`'s plug-in is open and draws its own screen, with plug-in screens on (Settings > SCREEN).
bool draws_screen(const Context& c, unsigned entry) {
    if (!c.plugins || entry >= max_plugins || !c.ui.settings.plugin_skins) return false;
    PluginPanel panel;
    c.plugins->panel(entry, 0, panel);
    return panel.has_screen && panel.status == PluginStatus::Ready;
}
} // namespace

bool device_enter(Context& c) {
    std::vector<DeviceItem> items;
    const DeviceItem item = in_focus(c, items);
    const auto& t = c.track();
    if (item.kind == Kind::Sound && t.engine == EngineKind::Plugin && draws_screen(c, t.plugin)
        && stage_find(t.engine, StageKind::PluginScreen).found) {
        if (c.ui.page != PageId::Stage) c.open(PageId::Stage);
        stage_go(c.ui, t.engine, StageKind::PluginScreen);
        return true;
    }
    if (item.kind != Kind::TrackFx || item.plus) return false;
    const auto& slot = t.fx.slots[item.slot % max_slots];
    if (slot.kind != plugin_effect_kind || slot.bypass || !draws_screen(c, unsigned(slot.params[0]))) return false;
    c.ui.fx_loop = c.ui.fx_sub = -1; // the selected track's chain
    c.open(PageId::Rack);
    c.ui.fx_cursor[UiState::cursor_of(c.ui.track)] = item.slot;
    c.ui.fx_panel = c.ui.fx_panel_device = true;
    return true;
}

void device_bypass(Context& c) {
    std::vector<DeviceItem> items;
    const DeviceItem item = in_focus(c, items);
    auto& t = c.track();
    switch (item.kind) {
    case Kind::Arp: c.set_arp(!t.arp); c.dirty = true; break;
    case Kind::Chord: t.chord = !t.chord; c.dirty = true; break;
    case Kind::Sound:
        if (t.engine == EngineKind::Sampler) { // a kit's pad in focus: muted or back, as Mute held + the pad
            const unsigned kit = t.last_pad % sampler_pads;
            if (!t.pads[kit].used()) break;
            const bool off = !t.pad_muted(kit);
            set_pad_mute(c, c.ui.track, kit, off);
            char label[4]; pad_label(kit, label);
            c.notice(ui::Icon::Speaker, std::string(label) + (off ? " muted" : " on"));
            break;
        }
        if (t.engine == EngineKind::Plugin && c.plugins && t.plugin < max_plugins) {
            const bool off = !c.plugins->unheard(t.plugin);
            c.plugins->set_unheard(t.plugin, off);
            c.notice(ui::Icon::Power, off ? "Bypassed" : "Back on");
        }
        break;
    case Kind::PadFx: case Kind::TrackFx:
        if (item.plus) break;
        c.toggle_bypass(item.kind == Kind::TrackFx ? c.ui.track : pad_chain(c.ui.track, t.last_pad % sampler_pads), item.slot);
        break;
    case Kind::Track: break;
    }
}

void device_swap(Context& c) {
    std::vector<DeviceItem> items;
    const DeviceItem item = in_focus(c, items);
    const auto& t = c.track();
    if (item.kind == Kind::TrackFx && !item.plus && t.fx.slots[item.slot % max_slots].kind == plugin_effect_kind) {
        c.open_plugin_picker(UiState::PluginTarget::Effect, c.ui.track, item.slot);
        return;
    }
    if (t.engine == EngineKind::Sampler) { c.open(PageId::Samples); return; }
    c.open_plugin_picker(UiState::PluginTarget::Instrument);
}

} // namespace melodee
