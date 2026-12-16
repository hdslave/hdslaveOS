// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Plug-ins on the MIDI thread (docs/MELODEE.md, Plug-ins): the PLUG-INS picker
// opened for a PLUGIN track's instrument or for a chain's slot, Push on a
// plug-in there, PRESETS (its programs) and a pick there, the cards of the
// plug-in in view, and the rack kept in step with the project
// (plugin/plugin_rack.h does the loading on its own thread).
//
// A plug-in is an entry of Project::plugins: its path on the card. A PLUGIN
// track names its entry; a Plugin effect names it in its first parameter. A
// track or slot that already has one keeps its entry for the new plug-in; a
// new one takes an entry nothing uses. An instrument loads onto the track in
// hand when Push comes: over another plug-in, or over a track's other sound,
// it asks first and is one undo step. The rack loads what is used and lets go
// of the rest, so undo, a project switch or a removed effect need nothing more.
#include "melodee/shell/mixer_channels.h"
#include "melodee/shell/context.h"
#include "melodee/shell/app_profile.h"
#include "melodee/shell/ask.h"
#include "melodee/shell/delete_jobs.h"
#include "melodee/shell/find_moved.h" // hdslaveOS: find moved files
#include "melodee/shell/device_view.h"
#include "melodee/engine/effect_info.h"
#include "melodee/engine/engine_host.h"
#include "melodee/model/scales.h"
#include "melodee/plugin/plugin_files.h"
#include "melodee/plugin/plugin_rack.h"
#include "melodee/plugin/preset_rows.h"
#include "melodee/shell/sample_library.h"
#include "melodee/shell/program_in.h"
#include "melodee/shell/screen_view.h"
#include "melodee/shell/stage_map.h"
#include "melodee/shell/track_copy.h"
#include "melodee/shell/undo_scope.h"
#include "melodee/ui/tokens.h"
#include <algorithm>
#include <utility>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>

namespace melodee {
using Type = Command::Type;

namespace {
// The entries a track names: its instrument's, and its chain's plug-in effects'.
void mark_track(const Track& t, std::array<bool, max_plugins>& out) {
    if (t.engine == EngineKind::Plugin && t.plugin < max_plugins) out[t.plugin] = true;
    for (const auto& s : t.fx.slots) if (s.kind == plugin_effect_kind && unsigned(s.params[0]) < max_plugins) out[size_t(s.params[0])] = true;
}
void mark_chain(const Chain& chain, std::array<bool, max_plugins>& out) {
    for (const auto& s : chain.slots) if (s.kind == plugin_effect_kind && unsigned(s.params[0]) < max_plugins) out[size_t(s.params[0])] = true;
}
// The entries an undo or a redo could point a track or a chain at again, or swap a plug-in in; `pending`: an edit
// still being made, not kept yet.
std::array<bool, max_plugins> named_by_history(const History& edits, const Edit* pending) {
    std::array<bool, max_plugins> named {};
    auto mark = [&](const Edit& e) {
        if (e.track_before) mark_track(e.track_before->track, named);
        if (e.track_after) mark_track(e.track_after->track, named);
        if (e.chain_before) mark_chain(*e.chain_before, named);
        if (e.chain_after) mark_chain(*e.chain_after, named);
        if (e.plugin) named[e.plugin->entry % max_plugins] = true;
    };
    edits.each(mark);
    if (pending) mark(*pending);
    return named;
}
} // namespace

// An entry for a new plug-in: one never set first, else one nothing uses now. Never one an undo or a redo still names
// (a cleared track's, a copy undone): its plug-in would come back as the new one. When every entry is used or named,
// and `may_drop`, the redo steps go, then the oldest undo steps, until one is free; never for an entry only `pending`
// names, which no step let go can free (-1: none to be had). The entry taken starts clean: its old name and path, and
// the rack's state kept for it, go.
int Context::take_plugin_entry(const Edit* pending, bool may_drop) {
    // What letting history go could ever free: an entry nothing uses now that the edit being made does not name.
    // When there is none, nothing is dropped (dropping would only empty the history and free nothing).
    std::array<bool, max_plugins> kept_by_pending {};
    if (pending) kept_by_pending = named_by_history(History {}, pending);
    for (;;) {
        const auto named = named_by_history(edits, pending);
        for (unsigned e = 0; e < max_plugins; ++e) if (!project.plugins[e].used() && !named[e]) return fresh_entry(e);
        for (unsigned e = 0; e < max_plugins; ++e) if (!plugin_used_by(project, e) && !named[e]) return fresh_entry(e);
        bool freeable = false;
        for (unsigned e = 0; e < max_plugins; ++e) freeable |= !plugin_used_by(project, e) && !kept_by_pending[e];
        if (!freeable || !may_drop) return -1;
        if (edits.can_redo()) { edits.clear_redo(); continue; } // a new step clears them anyway
        if (!edits.drop_oldest()) return -1;
        ++undo_dropped; // said with the pick's or the copy's notice (undo_dropped_note)
    }
}

// The notice for a pick or a copy that let undo steps go: that, in place of its own ("" none; once).
std::string Context::undo_dropped_note() {
    if (!undo_dropped) return {};
    const std::string note = undo_dropped == 1 ? "Undo step dropped" : "Undo steps dropped"; // the oldest let go
    undo_dropped = 0;
    return note;
}

int Context::fresh_entry(unsigned e) {
    project.plugins[e] = PluginRef {};
    if (plugins) plugins->restore(e, {}); // nothing of what was let go here comes back
    return int(e);
}

// A track copied onto track `t` names the same entries as the track copied: `t` gets entries of its own, with the
// same plug-ins and their state as they are now, and the track copied keeps its own (and is not opened again).
void Context::own_plugins(unsigned t, const Edit* pending) {
    t %= track_count;
    auto shared = [&](unsigned entry) {
        unsigned users = 0;
        for (const auto& tr : project.tracks) users += tr.engine == EngineKind::Plugin && tr.plugin == entry;
        for (unsigned n = 0; n < mix_chain_count; ++n)
            for (const auto& s : project.chain(n).slots) users += s.kind == plugin_effect_kind && unsigned(s.params[0]) == entry;
        return users > 1;
    };
    auto copy_of = [&](unsigned entry) -> int {
        if (entry >= max_plugins || !shared(entry)) return -1;
        const PluginRef from = project.plugins[entry];
        const int copy = take_plugin_entry(pending);
        if (copy < 0) return -1; // none free: it stays shared until split_shared_plugins finds one
        project.plugins[size_t(copy)] = from;
        if (plugins) plugins->clone(entry, unsigned(copy));
        return copy;
    };
    auto& tr = project.tracks[t];
    if (tr.engine == EngineKind::Plugin)
        if (int copy = copy_of(tr.plugin); copy >= 0) {
            tr.plugin = uint8_t(copy);
            send({Type::TrackPlugin, uint8_t(t), 0, 0, int16_t(copy)});
        }
    for (unsigned k = 0; k < tr.fx.size; ++k) {
        const auto& s = tr.fx.slots[k];
        if (s.kind != plugin_effect_kind) continue;
        if (int copy = copy_of(unsigned(s.params[0])); copy >= 0) set_effect_param(t, k, 0, copy);
    }
}

// One instance plays one place: a track copy (or a copied chain) leaves two users on an entry, and the second and
// after each get an entry of their own with the same plug-in and its state as it is now.
void Context::split_shared_plugins() {
    std::array<bool, max_plugins> seen {};
    auto claim = [&](unsigned entry) -> int { // -1: keep it; else the entry to move to
        if (entry >= max_plugins) return -1;
        if (!seen[entry]) { seen[entry] = true; return -1; }
        const PluginRef from = project.plugins[entry];
        // Every tick, so no undo step is let go for it: with none free it stays shared (and is heard twice).
        int copy = take_plugin_entry(nullptr, false);
        if (copy < 0 || seen[size_t(copy)]) return -1;
        project.plugins[size_t(copy)] = from;
        seen[size_t(copy)] = true;
        if (plugins) plugins->clone(entry, unsigned(copy));
        return copy;
    };
    for (unsigned t = 0; t < track_count; ++t) {
        auto& tr = project.tracks[t];
        if (tr.engine != EngineKind::Plugin) continue;
        int copy = claim(tr.plugin);
        if (copy < 0) continue;
        tr.plugin = uint8_t(copy);
        send({Type::TrackPlugin, uint8_t(t), 0, 0, int16_t(copy)});
    }
    for (unsigned n = 0; n < mix_chain_count; ++n) // every chain but the kit pads' (no plug-ins there)
        for (unsigned k = 0; k < project.chain(n).size; ++k) {
            const auto& s = project.chain(n).slots[k];
            if (s.kind != plugin_effect_kind) continue;
            int copy = claim(unsigned(s.params[0]));
            if (copy >= 0) set_effect_param(n, k, 0, copy);
        }
}

void Context::open_plugin_picker(UiState::PluginTarget target, unsigned chain, unsigned slot) {
    if (!plugins) { notice(ui::Icon::PlugBroken, "No plug-ins"); return; }
    ui.plugin_target = target;
    ui.plugin_chain = uint8_t(chain);
    ui.plugin_slot = uint8_t(slot);
    ui.plugin_back = target == UiState::PluginTarget::Instrument ? PageId::Stage : ui.page; // an instrument: Stage's B1 EDIT once loaded
    take_plugin_view(); // the rows as they are listed now, until the new listing is in (never none: NO CARD)
    plugins->set_browsing(true); // open: that listing's plug-ins are asked their kind at once (plugins_tick keeps it)
    plugins->relist(); // where the picker was left, listed afresh, on the row it was on
    if (ui.page != PageId::Plugins) ui.plugin_from = ui.page;
    open(PageId::Plugins);
}

// The picker's rows as the rack listed them, taken here and in plugins_tick() only, and the cursor with them: onto the
// row asked for once its own listing is in (going up, a web page change), to the top of a folder newly opened, else
// on the row it was on.
void Context::take_plugin_view() {
    if (!plugins) return;
    plugin_view_seen = plugins->changes();
    auto view = plugins->view();
    const bool other = view.folder != plugin_view.folder;
    plugin_view = std::move(view);
    ui.plugins_count = uint16_t(plugin_view.files.size());
    if (plugin_landing && plugin_view.request == plugin_landing) {
        if (plugin_view.came_from >= 0) ui.plugins_cursor = uint16_t(plugin_view.came_from);
        else if (other) ui.plugins_cursor = 0;
        plugin_landing = 0;
    } else {
        // A later listing than the one to land on (another asked for since, and in before the shell looked): that one
        // is never shown now, so its landing goes too. Kept, a web page change would list again onto its old row.
        if (plugin_landing && int32_t(plugin_view.request - plugin_landing) > 0) plugin_landing = 0;
        if (other) ui.plugins_cursor = 0;
    }
    if (ui.plugins_cursor >= ui.plugins_count) ui.plugins_cursor = uint16_t(ui.plugins_count ? ui.plugins_count - 1 : 0);
}

void Context::choose_plugin(const PluginFile& file) {
    if (!plugins) return;
    // A folder, or a bundle's plug-ins: listed on the rack's thread; the cursor goes to its top once they show (plugins_tick)
    if (file.folder || file.several()) { plugins->browse(file.path); return; }
    if (!file.loadable()) { notice(ui::Icon::PlugBroken, "Cannot load"); return; } // why: on its row (file.why)
    bool instrument = ui.plugin_target == UiState::PluginTarget::Instrument;
    if (instrument && file.instrument == 0) { notice(ui::Icon::Ban, "Instruments only"); return; } // an effect
    if (!instrument && file.instrument == 1) { notice(ui::Icon::Ban, "Effects only"); return; }    // an instrument
    if (file.path.size() + 1 > plugin_path_length) { notice(ui::Icon::Ban, "Path too long"); return; }

    int entry = -1;
    unsigned n = ui.plugin_chain, k = ui.plugin_slot;
    if (instrument) {
        const auto& t = track();
        if (t.engine == EngineKind::Plugin && t.plugin < max_plugins) entry = t.plugin;
    } else {
        if (n >= mix_chain_count || k >= project.chain(n).size) return;
        const auto& s = project.chain(n).slots[k];
        if (s.kind == plugin_effect_kind && unsigned(s.params[0]) < max_plugins) entry = s.params[0];
    }
    bool replace_asked = ui.plugin_replace;
    ui.plugin_replace = false;
    // The picker loads onto the track in hand, which may not be the one it was opened on (Pad Bank + pad, MIDI
    // Remote). A kit, a keygroup, a MIDI or an audio track there would turn PLUGIN: its sound and settings go too.
    const bool over_sound = instrument && track().used() && track().engine != EngineKind::Plugin;
    const std::string sound_name = track().name[0] ? std::string(track().name) : "Track " + std::to_string(ui.track % track_count + 1);
    const bool over_plugin = entry >= 0 && project.plugins[size_t(entry)].used()
        && !(file.path == project.plugins[size_t(entry)].path && file.id == project.plugins[size_t(entry)].id);
    if ((over_plugin || over_sound) && !replace_asked && !acts_at_once(UiState::Ask::ReplacePlugin, asks_before_undoable())) {
        // Another plug-in over one in use, or over a track's other sound: its sound and settings go (undo brings them
        // back); the stock profile asks first, and for this track only (shell/ask.cpp)
        std::snprintf(ui.ask_name.data(), ui.ask_name.size(), "%s", over_sound ? sound_name.c_str() : project.plugins[size_t(entry)].name);
        plugin_asked_track = instrument ? int(ui.track % track_count) : -1;
        plugin_asked = file; // REPLACE loads this one, wherever its row is by then
        ask(*this, UiState::Ask::ReplacePlugin, int(ui.plugins_cursor));
        return;
    }
    if (entry < 0) entry = take_plugin_entry();
    if (entry < 0) { notice(ui::Icon::Plug, "Plug-ins full"); return; } // every plug-in entry in use

    close_gesture();
    // An empty track turned PLUGIN: one undo step, as the carousel's KIT and MIDI ("New track"; shell/new_track.h).
    std::unique_ptr<Edit> made;
    if (instrument && !track().used()) {
        made = std::make_unique<Edit>(begin_edit("New track", ui.track, -1, false));
        made->motion_before.reset();
        made->track_before = std::make_unique<TrackState>(track_state(*this, ui.track));
    }
    auto& ref = project.plugins[size_t(entry)];
    bool same = file.path == ref.path && file.id == ref.id;
    // Over a track's other sound: one undo step, the whole track back as it was (the plug-in takes an entry of its own).
    if (!made && over_sound) {
        made = std::make_unique<Edit>(begin_edit(("Replace " + sound_name).c_str(), ui.track, -1, false));
        made->motion_before.reset();
        made->track_before = std::make_unique<TrackState>(track_state(*this, ui.track));
    }
    // Another plug-in over one in use: one undo step, the old plug-in back with its state (swap_plugin); on a
    // track, its name and pads too.
    if (!made && !same && ref.used()) {
        made = std::make_unique<Edit>(begin_edit(("Replace " + notice_name(ref.name)).c_str(), ui.track, -1, false));
        made->motion_before.reset();
        made->plugin = std::make_unique<PluginSwap>();
        made->plugin->entry = uint8_t(entry);
        made->plugin->before = ref;
        made->plugin->state_before = plugins->state(unsigned(entry));
        if (instrument) made->track_before = std::make_unique<TrackState>(track_state(*this, ui.track));
    }
    std::snprintf(ref.path, plugin_path_length, "%s", file.path.c_str());
    std::snprintf(ref.name, sizeof(ref.name), "%s", file.name.c_str());
    ref.id = file.id;
    if (!same) ref.preset[0] = 0; // another plug-in: none of its presets picked yet
    if (same) plugins->reload(unsigned(entry)); // picked again: opened afresh (after it failed or stopped working)
    if (instrument) {
        unsigned t = ui.track % track_count;
        auto& tr = project.tracks[t];
        tr.plugin = uint8_t(entry);
        send({Type::TrackPlugin, uint8_t(t), 0, 0, int16_t(entry)});
        if (tr.engine != EngineKind::Plugin) load_sound(t, EngineKind::Plugin, 0);
        if (!file.drums.empty()) use_drum_pads(tr); // a drum machine (8W8, 9W9...): its pads as a kit's, 36 up
        else if (tr.layout == PadLayout::Drums) tr.layout = PadLayout::Scale; // a drum machine's pads, gone with it
        std::string name = file.name;
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char ch) { return char(std::toupper(ch)); });
        tr.name_from(name.c_str());
        if (made) {
            if (!made->plugin) stage_go(ui, 0, 0); // a new track: B1's first page (PANEL, else PRESETS or its face), as a new kit's TRIM
            made->track_after = std::make_unique<TrackState>(track_state(*this, t));
        }
    } else {
        unsigned count = project.chain(n).count();
        if (k > count) k = count;
        // Into an empty slot, or over a built-in effect: one undo step, the chain (and the lanes its effects' moves
        // leave) as it was, as a chain page's edits keep. Over another plug-in the swap above is the step.
        std::unique_ptr<Edit> slot;
        if (!made) {
            const auto& was = project.chain(n).slots[k];
            const std::string what = was.kind == 0 ? "Add " + file.name : std::string("Replace ") + effect_info(EffectKind(was.kind)).name;
            slot = scope_edit(UndoScope {UndoScope::Kind::Chain, uint8_t(ui.track % track_count), uint16_t(n)}, what);
        }
        if (project.chain(n).slots[k].kind != plugin_effect_kind) set_effect(n, k, EffectKind::Plugin);
        set_effect_param(n, k, 0, entry);
        ui.fx_cursor[UiState::cursor_of(n)] = uint8_t(k);
        ui.fx_row[UiState::cursor_of(n)] = 0;
        if (slot && finish_scope(*slot)) edits.push(std::move(*slot));
    }
    if (made) {
        if (made->plugin) made->plugin->after = ref;
        edits.push(std::move(*made));
    }
    ui.plugin_row[size_t(entry)] = 0;
    dirty = true;
    plugins->sync(project, plugins_asleep());
    const auto dropped = undo_dropped_note();
    const bool replacing = over_plugin || over_sound;
    if (!dropped.empty()) notice(ui::Icon::Undo, dropped);
    else if (replacing) undo_notice(ui::Icon::Plug, notice_name(file.name), UiState::NoticeUndo::Changed); // undo: the one before, as it was heard
    else notice(ui::Icon::Plug, notice_name(file.name));
    if (instrument && ui.plugin_back == PageId::Stage) { // its parameters, and its own screen once it says it draws one
        stage_go(ui, EngineKind::Plugin, StageKind::PluginEdit);
        ui.plugin_screen_due = uint8_t(entry);
    }
    open(ui.plugin_back);
    if (!instrument) picker_done(); // from the mixer's plus: back there
}

void Context::swap_plugin(Edit& e, bool after) {
    if (!e.plugin) return;
    auto& swap = *e.plugin;
    const unsigned entry = swap.entry % max_plugins;
    if (plugins) (after ? swap.state_before : swap.state_after) = plugins->state(entry); // the side left, as heard now
    project.plugins[entry] = after ? swap.after : swap.before;
    ui.plugin_row[entry] = 0;
    dirty = true;
    if (!plugins) return;
    plugins->restore(entry, after ? swap.state_after : swap.state_before);
    plugins->sync(project, plugins_asleep());
}

// Before each sync(): a plug-in the rack holds that nothing in the project uses any more is let go at that sync, and
// its state with it. When an edit was kept since the last look, that edit is what let it go (an effect erased, a track
// or kit pad cleared): the state goes into it, so undo opens the plug-in again as it was heard. A project opened, an
// undo or a redo keeps nothing here.
void Context::keep_let_go() {
    if (edits.pushes == let_go_pushes) return;
    let_go_pushes = edits.pushes;
    Edit* e = edits.latest();
    if (!e || !plugins) return;
    for (unsigned n = 0; n < max_plugins; ++n) {
        if (!plugins->holds(n) || plugin_used_by(project, n)) continue;
        if (std::any_of(e->kept_plugins.begin(), e->kept_plugins.end(), [n](const KeptPlugin& k) { return k.entry == n; })) continue;
        KeptPlugin kept;
        kept.entry = uint8_t(n);
        kept.ref = project.plugins[n];
        kept.state = plugins->state(n);
        const size_t bytes = sizeof(KeptPlugin) + kept.state.size();
        e->kept_plugins.push_back(std::move(kept));
        edits.grew(bytes);
    }
}

// Undo (`after` false, once the edit's users are back): each plug-in it let go of opens again with its state, while its
// entry still names the same plug-in. Redo (`after` true, before the edit is made again): each one's state as heard
// now, for the next undo.
void Context::restore_let_go(Edit& e, bool after) {
    if (!plugins || e.kept_plugins.empty()) return;
    bool restored = false;
    for (auto& k : e.kept_plugins) {
        const auto& ref = project.plugins[k.entry % max_plugins];
        if (std::strcmp(ref.path, k.ref.path) != 0 || ref.id != k.ref.id) continue; // the entry holds another plug-in now
        if (after) {
            if (!plugins->holds(k.entry)) continue;
            const size_t was = k.state.size();
            k.state = plugins->state(k.entry);
            if (k.state.size() > was) edits.grew(k.state.size() - was); // edits.redo() made it the newest again
            continue;
        }
        plugins->restore(k.entry, k.state);
        restored = true;
    }
    if (restored) plugins->sync(project, plugins_asleep());
}

void Context::set_plugin_param(int32_t id, int value) {
    if (!plugins) return;
    unsigned entry = plugin_binding_entry(id), shown = plugin_binding_shown(id);
    auto& panel = ui.plugin_panel;
    if (plugin_binding_indexed(id)) { // a companion screen's own edit (plugin/companion_screen.h), by its index
        plugins->set_param_index(entry, plugins->live_generation(entry), int(shown - plugin_index_slot), value);
        dirty = true; // K1-K3's cards read it back at the panel's next tick
        return;
    }
    if (shown >= plugin_screen_slot) { // one of the three its own screen names
        unsigned k = shown - plugin_screen_slot;
        const bool relative = !ui.erase && ui.settings.knob_takeover != Takeover::Instant;
        if (panel.entry != entry || !plugins->set_screen_param(panel, k, value, relative)) return;
        panel.params[k].value = int16_t(std::clamp(value, 0, plugin_param_max));
        dirty = true;
        return;
    }
    plugins->set_param(entry, shown, value);
    if (panel.entry == entry && !panel.screen)
        for (unsigned k = 0; k < 3; ++k)
            if (panel.row * 3u + k == shown) panel.params[k].value = int16_t(std::clamp(value, 0, plugin_param_max));
    dirty = true;
}

namespace {
std::string presets_folder(const UiState& ui) { return std::string(ui.presets_folder.data()); }
void set_presets_folder(UiState& ui, const std::string& folder) {
    ui.presets_folder.fill(0);
    folder.copy(ui.presets_folder.data(), ui.presets_folder.size() - 1);
}
// A preset into a plug-in, however it was picked: its name kept with the project (shown again when it is opened), the
// project changed (the plug-in's state, saved with it, now holds it) and, with Send program change, out on MIDI as
// `place` in the list, unless it came in by MIDI (`send` false: never sent back). Picked here (`keep`): one undo
// step holding the plug-in's state before it (history.h preset_edit); a program in by MIDI keeps none. A user preset
// (hdslaveOS, plugin/user_presets.h) is a state file the rack reads: its name and the change are kept when it is in
// (plugins_tick's preset results).
void take_program(Context& c, unsigned entry, const PluginProgram& p, unsigned place, bool send, bool keep) {
    if (p.user()) {
        c.plugins->load_user_preset(entry, p.name);
        if (send) c.send_program(entry, place);
        return;
    }
    keep = keep && entry < max_plugins && c.project.plugins[entry].used() && c.plugins->status(entry) == PluginStatus::Ready;
    PluginRef before;
    std::vector<uint8_t> state;
    if (keep) {
        c.close_gesture(); // a pot's turns just made: their own step, before this one
        before = c.project.plugins[entry];
        state = c.plugins->state(entry);
    }
    c.plugins->select_program(entry, p.index);
    if (entry < max_plugins)
        std::snprintf(c.project.plugins[entry].preset, sizeof(c.project.plugins[0].preset), "%s", program_key(p).c_str());
    c.dirty = true;
    if (keep) c.edits.push(preset_edit(p.name, c.ui.track, entry, before, c.project.plugins[entry], std::move(state)));
    if (send) c.send_program(entry, place);
}
} // namespace

// PRESETS opens where the preset picked last is: its folder, its row (plugin/preset_rows.h).
void Context::toggle_plugin_transport(unsigned entry) {
    if (entry >= max_plugins || !project.plugins[entry].used()) return;
    // A frozen track's prints hold what the plug-in played hearing Play or not (its own sequence, a tempo-synced
    // effect): unfreeze first, as for any edit of a frozen track's sound. A chain's plug-in only in a Post FX print.
    // A freeze still being printed too: its pack takes TRANSPORT as it was when its job started (FreezePack::transport).
    for (unsigned t = 0; t < track_count; ++t) {
        if (!freeze_protects_track(t)) continue;
        const auto& tr = project.tracks[t];
        bool held = tr.engine == EngineKind::Plugin && tr.plugin == entry;
        bool post = false;
        for (const TrackFreeze* f : {&prints.freeze[t], &freeze_requested[t], &freeze_submitted[t]})
            post |= f->frozen() && f->tap == PrintTap::PostFx;
        if (post)
            for (const auto& slot : tr.fx.slots) held |= slot.kind == plugin_effect_kind && unsigned(slot.params[0]) == entry;
        if (held && frozen_edit(t)) return;
    }
    auto& ref = project.plugins[entry];
    ref.transport = !ref.transport;
    dirty = true;
    if (plugins) plugins->sync(project, plugins_asleep()); // heard from the next block
}

void Context::name_plugin_preset(unsigned entry) {
    name_preset_entry = entry;
    name_preset_generation = plugins ? plugins->preset_generation(entry) : 0;
    if (!name_preset_generation) { notice(ui::Icon::Ban, "Not ready yet"); return; }
    open_name(NameTarget::PluginPreset, "My Patch", NameEntry::capacity - 1, false);
}

void Context::open_plugin_presets(unsigned entry) {
    if (!plugins || entry >= max_plugins) return;
    // A turn on Stage still to load (a plug-in's preset, or a synth's sound): now, onto the track it was turned on, as
    // Stage would have once the turning stopped, before this list takes the cursor and the entry over (it may be
    // an effect's). Left for later, it was dropped: the list's entry was no longer the track's.
    if (ui.preset_due) stage_tick(UINT32_MAX);
    auto programs = plugins->programs(entry);
    if (programs.list.empty()) { notice(ui::Icon::Ban, programs.finding ? "Still loading" : "No presets"); return; } // still looking for them, or none
    auto place = preset_place(programs.list, programs.current);
    ui.presets_entry = uint8_t(entry);
    ui.presets_back = ui.page;
    set_presets_folder(ui, place.folder);
    ui.presets_cursor = uint16_t(place.row);
    { // whose list it is: the track in hand's instrument, an effect on its chain, or no track's (presets_follow)
        const auto& t = track();
        presets_instrument = t.engine == EngineKind::Plugin && t.plugin == entry;
        bool effect = false;
        for (const auto& s : project.chain(ui.track % track_count).slots) effect |= s.kind == plugin_effect_kind && unsigned(s.params[0]) == entry;
        presets_track = presets_instrument || effect ? int8_t(ui.track % track_count) : int8_t(-1);
    }
    open(PageId::PluginPresets);
}

// PRESETS is open for a track's list (open_plugin_presets: presets_track), and that is no longer what it lists: another
// track was picked (select_track), or the track's plug-in moved to another entry (a Copy Track's copy gets its own at
// once, own_plugins; with every entry in use then, it shares the plug-in copied until one is free, and gets that at the
// tick after, split_shared_plugins). Left so, the list would go on loading into a plug-in the pads no longer play.
// An instrument's list turns to the plug-in of the track in hand, where the preset picked last is; with no presets
// there (another kind of track, a plug-in with none or still opening), and for an effect's list on a track's chain,
// the page goes back where it was opened from. An effect on a bus's, a submix's, the master's or a loop track's chain
// is no track's: its list stays.
void Context::presets_follow() {
    if (ui.page != PageId::PluginPresets || !plugins || presets_track < 0 || ui.presets_entry >= max_plugins) return;
    const unsigned owner = unsigned(presets_track) % track_count, here = ui.track % track_count;
    const auto& t = track();
    if (presets_instrument) {
        if (here == owner && t.engine == EngineKind::Plugin && t.plugin == ui.presets_entry) return; // still its own
        if (t.engine == EngineKind::Plugin && t.plugin < max_plugins) {
            auto programs = plugins->programs(t.plugin);
            if (!programs.list.empty()) {
                // The list is this track's PRESETS now: B1 brings it back to its Stage's PRESETS, not to PANEL (B1's
                // first page for a plug-in with its own screen). A list that cannot follow closes on the track's own
                // page, as any track change shows it.
                if (ui.presets_back == PageId::Stage) stage_go(ui, EngineKind::Plugin, StageKind::PluginSound);
                auto place = preset_place(programs.list, programs.current);
                ui.presets_entry = t.plugin;
                presets_track = int8_t(here);
                set_presets_folder(ui, place.folder);
                ui.presets_cursor = uint16_t(place.row);
                return;
            }
        }
    } else {
        bool there = false;
        for (const auto& s : project.chain(owner).slots) there |= s.kind == plugin_effect_kind && unsigned(s.params[0]) == ui.presets_entry;
        if (here == owner && there) return;
    }
    open(ui.presets_back);
}

void Context::choose_plugin_program(unsigned entry, int index) {
    if (!plugins || entry >= max_plugins) return;
    auto programs = plugins->programs(entry);
    if (index < 0 || size_t(index) >= programs.list.size()) return;
    take_program(*this, entry, programs.list[size_t(index)], unsigned(index), true, true);
}

void Context::push_plugin_preset() {
    if (!plugins) return;
    auto programs = plugins->programs(ui.presets_entry);
    auto inside = presets_folder(ui);
    auto rows = preset_rows(programs.list, inside, programs.current);
    if (rows.empty()) return;
    const auto& row = rows[std::min<size_t>(ui.presets_cursor, rows.size() - 1)];
    if (!row.folder) {
        // A frozen track's sound, or an effect on its chain, asks first, as a turn on Stage does (freeze plan F2c).
        if (frozen_plugin_edit(ui.presets_entry)) return;
        choose_plugin_program(ui.presets_entry, int(row.at));
        return;
    }
    std::string into = inside.empty() ? row.name : inside + "/" + row.name;
    if (into.size() >= ui.presets_folder.size()) { notice(ui::Icon::Ban, "Name too long"); return; }
    set_presets_folder(ui, into);
    ui.presets_cursor = 0;
    if (!row.current) return;
    auto in = preset_rows(programs.list, into, programs.current); // the preset picked last is in here: open on it
    for (size_t n = 0; n < in.size(); ++n)
        if (in[n].current) { ui.presets_cursor = uint16_t(n); break; }
}

void Context::back_plugin_presets() {
    auto inside = presets_folder(ui);
    if (inside.empty() || !plugins) { open(ui.presets_back); return; }
    auto programs = plugins->programs(ui.presets_entry);
    ui.presets_cursor = uint16_t(preset_row_of_folder(programs.list, inside, programs.current));
    set_presets_folder(ui, preset_folder_up(inside));
}

// An edit of plug-in `entry` (a program or preset, a parameter, its screen's input): "Unfreeze track N?" first when a
// frozen track's print holds it, as its sound or as an effect on its chain (freeze plan F2c, plugin_scope); true:
// asked, nothing to do now. Every track it plays on, not only the one in hand or the first: a copy made with no entry
// free shares its plug-in until one is; and only those, so the track in hand asks only when the plug-in plays there.
// The track in hand is asked about first, then the others by number, as Stage's PRESETS asks (plugin_preset_turn).
bool Context::frozen_plugin_edit(unsigned entry) {
    const unsigned hand = ui.track % track_count;
    for (unsigned n = 0; n < track_count; ++n) {
        const unsigned t = n == 0 ? hand : n <= hand ? n - 1 : n;
        if (const auto scope = plugin_scope(project, t, entry); !scope.none() && frozen_edit(scope)) return true;
    }
    return false;
}

void Context::pick_plugin_program(unsigned entry, int program) {
    if (!plugins || entry >= max_plugins) return;
    if (frozen_plugin_edit(entry)) return; // as PRESETS and Stage ask
    const auto programs = plugins->programs(entry);
    for (size_t n = 0; n < programs.list.size(); ++n) {
        if (programs.list[n].index != program) continue;
        take_program(*this, entry, programs.list[n], unsigned(n), true, true);
        return;
    }
}

void Context::send_program(unsigned entry, unsigned place) {
    if (!ui.settings.midi.send_program || entry >= max_plugins || programs_out.size() >= 64) return;
    const uint16_t channels = program_channels(project, ui.settings.midi, entry);
    for (unsigned ch = 1; ch <= 16; ++ch)
        if ((channels >> (ch - 1)) & 1) programs_out.push_back({uint8_t(ch), place});
}

void Context::midi_program(uint16_t tracks, unsigned place) {
    if (!plugins) return;
    uint32_t still = 0; // frozen tracks
    for (unsigned t = 0; t < track_count; ++t) if (frozen(t)) still |= 1u << t;
    const uint32_t entries = program_entries(project, tracks, still);
    std::string said;
    ui::Icon glyph = ui::Icon::Plug;
    for (unsigned e = 0; e < max_plugins; ++e) {
        if (!((entries >> e) & 1)) continue;
        const auto programs = plugins->programs(e);
        if (plugins->status(e) == PluginStatus::Loading || programs.finding) { // hdslaveOS: its list not whole: later
            program_waiting[e] = int32_t(std::min(place, unsigned(INT32_MAX)));
            if (said.empty()) said = "Looking for presets";
            continue;
        }
        program_waiting[e] = -1; // this one is the last asked
        if (place < programs.list.size()) {
            take_program(*this, e, programs.list[place], place, false, false); // in by MIDI: not sent back, no undo step
            said = "Program " + std::to_string(place + 1) + " \xc2\xb7 " + notice_name(programs.list[place].name);
            glyph = ui::Icon::Plug;
        } else if (said.empty()) { // still looking for its presets, none, or none at that place
            said = programs.list.empty() ? (programs.finding ? "Still loading" : "No presets") : "No preset " + std::to_string(place + 1);
            glyph = ui::Icon::Ban;
        }
    }
    if (!said.empty()) notice(glyph, said);
}

// hdslaveOS: a Program Change that came while its plug-in opened or looked for its presets, taken once the list is
// whole (in by MIDI: never sent back), or dropped when the plug-in went, would not open, or a frozen track now plays it.
void Context::programs_waiting_tick() {
    for (unsigned e = 0; e < max_plugins; ++e) {
        const int32_t place = program_waiting[e];
        if (place < 0) continue;
        const auto status = plugins->status(e);
        if (status == PluginStatus::Loading) continue;
        const auto programs = plugins->programs(e);
        if (status == PluginStatus::Ready && programs.finding) continue;
        program_waiting[e] = -1;
        if (status != PluginStatus::Ready || !project.plugins[e].used()) continue;
        bool still = false;
        for (unsigned t = 0; t < track_count; ++t)
            still |= frozen(t) && project.tracks[t].engine == EngineKind::Plugin && project.tracks[t].plugin == e;
        if (still) continue;
        if (size_t(place) < programs.list.size()) {
            take_program(*this, e, programs.list[size_t(place)], unsigned(place), false, false); // in by MIDI: no undo step
            notice(ui::Icon::Plug, "Program " + std::to_string(place + 1) + " \xc2\xb7 " + notice_name(programs.list[size_t(place)].name));
        } else notice(ui::Icon::Ban, programs.list.empty() ? "No presets" : "No preset " + std::to_string(place + 1));
    }
}

// Companion screens (plugin/companion_screen.h) ask; the shell makes the change as a pot turn on the plug-in's card
// makes it (apply(): a frozen track's question, one undo step per control) or as PRESETS picks a program. One asked of
// a plug-in replaced since is dropped. And whose screen stopped, said once (why: in the log).
void Context::companion_requests() {
    static std::vector<ScreenRequest> asked; // the MIDI thread's, its room kept
    asked.clear();
    plugins->take_screen_requests(asked);
    for (const auto& r : asked) {
        if (r.entry >= max_plugins || r.generation != plugins->live_generation(r.entry)) continue;
        if (r.program) { pick_plugin_program(r.entry, r.index); continue; }
        if (r.index < 0 || unsigned(r.index) >= plugin_screen_slot - plugin_index_slot) continue;
        Binding b {Binding::Kind::PluginParam, plugin_binding(r.entry, plugin_index_slot + unsigned(r.index)), 0, plugin_param_max, 0};
        apply(b, int(std::lround(std::clamp(r.value, 0.0f, 1.0f) * plugin_param_max)));
    }
    if (const auto name = plugins->screen_notice(); !name.empty()) notice(ui::Icon::Warn, notice_name(name) + " screen stopped");
    if (const auto name = plugins->reload_notice(); !name.empty()) notice(ui::Icon::Plug, notice_name(name) + " reloaded"); // its file changed on the card
}

// An input on a plug-in's own screen: handed to it. False when the page in view is not one (the page's own job then).
// The place says the page shows the plug-in's own screen (it offers one, open, and Settings let it): the input goes to
// it, though the screen may not have drawn for this page yet (just after Pad Bank + pad), so none is lost. A plug-in
// a frozen track plays (its sound, an effect on its chain; any track it plays on, frozen_plugin_edit) asks "Unfreeze
// track N?" first, as a turn of its parameters does: what its screen does with an input may change the sound the
// prints were made from, and the host cannot tell navigation from an edit. Asked: true, nothing handed on. Stage of a
// frozen track draws the print, not the screen: no place there (screen_view.h), so the page's own job takes it.
bool Context::plugin_screen_input(ScreenKey key, int value) {
    const auto at = plugin_screen_place(project, ui, prints.freeze);
    if (at.entry < 0 || !plugins) return false;
    if (frozen_plugin_edit(unsigned(at.entry))) return true;
    plugins->screen_input(unsigned(at.entry), {key, int32_t(value), ui.shift});
    return true;
}

// MUTE or ERASE tapped on a plug-in's own page (not an effect's strip, where the chain's own jobs act): handed to it
// when its page takes that button (sample_screen.h keys()), asked now rather than from the panel's last refresh.
bool Context::plugin_screen_key(ScreenKey key) {
    const auto at = plugin_screen_place(project, ui, prints.freeze);
    if (at.entry < 0 || at.area != 0 || !plugins) return false;
    const uint8_t bit = key == ScreenKey::Mute ? screen_key_mute : key == ScreenKey::Erase ? screen_key_erase : 0;
    if (!bit || !(plugins->screen_keys(unsigned(at.entry)) & bit)) return false;
    if (frozen_plugin_edit(unsigned(at.entry))) return true; // as plugin_screen_input()
    plugins->screen_input(unsigned(at.entry), {key, 1, ui.shift});
    return true;
}

bool Context::plugin_screen_knob(unsigned index, int delta) {
    const auto at = plugin_screen_place(project, ui, prints.freeze);
    if (at.entry < 0 || at.area != 0 || !plugins || !ui.plugin_panel.screen || index >= 8) return false;
    if (!(plugins->screen_keys(unsigned(at.entry)) & screen_key_knobs)) return false;
    ScreenInput in {ScreenKey::Knob, int32_t(delta), ui.shift, uint8_t(index)};
    plugins->screen_input(unsigned(at.entry), in);
    return true;
}

bool Context::plugin_screen_touch(unsigned index, bool down) {
    const auto at = plugin_screen_place(project, ui, prints.freeze);
    if (at.entry < 0 || at.area != 0 || !plugins || !ui.plugin_panel.screen || index >= 8) return false;
    if (!(plugins->screen_keys(unsigned(at.entry)) & screen_key_knobs)) return false;
    plugins->screen_input(unsigned(at.entry), {ScreenKey::Touch, down ? 1 : 0, ui.shift, uint8_t(index)});
    return true;
}

bool Context::plugin_screen_pad(bool pressure, unsigned index, int value) {
    const auto at = plugin_screen_place(project, ui, prints.freeze);
    if (at.entry < 0 || at.area != 0 || !plugins || !ui.plugin_panel.screen || index >= 32) return false;
    const uint8_t keys = plugins->screen_keys(unsigned(at.entry));
    if (!(keys & screen_key_knobs)) return false;
    const bool taken = keys & screen_key_pads;
    if (pressure && !taken) return false; // a pad pressed harder is the track's, unless the pads are the page's keys
    plugins->screen_input(unsigned(at.entry), {pressure ? ScreenKey::Pressure : ScreenKey::Pad, int32_t(value), ui.shift, uint8_t(index)});
    return taken;
}

// What a plug-in's own page asked of Melodee (a Schwung module's Module page), done to that plug-in while its page is
// still the one in view: Swap loads the file in its place (no REPLACE asked: it was picked on its own page; one undo
// step brings the old one back), Remove takes it out (one undo step), Sample opens the selected track's AUTO SAMPLE.
void Context::plugin_page_action(unsigned entry, const ScreenAction& action) {
    const auto at = plugin_screen_place(project, ui, prints.freeze);
    if (at.entry < 0 || unsigned(at.entry) != entry || at.area != 0) return;
    const bool instrument = ui.page == PageId::Stage; // PANEL on its PLUGIN track; else an effect's full page
    const unsigned chain = instrument ? 0u : page_chain(project, ui);
    const unsigned slot = instrument ? 0u : ui.fx_cursor[UiState::cursor_of(chain)];
    switch (action.kind) {
    case ScreenAction::Kind::Swap: {
        const PluginFile file = describe_plugin(action.path);
        ui.plugin_target = instrument ? UiState::PluginTarget::Instrument : UiState::PluginTarget::Effect;
        ui.plugin_chain = uint8_t(chain);
        ui.plugin_slot = uint8_t(slot);
        ui.plugin_back = instrument ? PageId::Stage : ui.page;
        ui.plugin_replace = true;
        const bool panel = ui.fx_panel, device = ui.fx_panel_device;
        choose_plugin(file);
        if (!instrument) { ui.fx_panel = panel; ui.fx_panel_device = device; } // the new one's full page, where its screen comes up
        break;
    }
    case ScreenAction::Kind::Remove:
        if (instrument) {
            plugin_screen_leave();
            remove_sound(*this, ui.track); // the plug-in out, the track stays: one undo step
            break;
        }
        { // the chain's undo step, made on its page; the rest close up, then out to where its page was entered from
            PageEdit step(*this, SurfaceButton::WheelPush, false);
            set_effect(chain, slot, EffectKind::None);
            step.finish();
        }
        plugin_screen_leave();
        ui.device_focus = uint8_t(std::min<size_t>(ui.device_focus, device_items(project, ui).size() - 1));
        break;
    case ScreenAction::Kind::Sample:
        if (!instrument) break;
        plugin_screen_leave();
        open_auto_sheet();
        break;
    case ScreenAction::Kind::None: break;
    }
}

bool Context::plugin_screen_back() {
    const auto at = plugin_screen_place(project, ui, prints.freeze);
    if (at.entry < 0 || at.area != 0) return false;
    if (plugins && ui.plugin_panel.screen && (plugins->screen_keys(unsigned(at.entry)) & screen_key_back)) {
        plugins->screen_input(unsigned(at.entry), {ScreenKey::Back, 1, ui.shift});
        return true;
    }
    plugin_screen_leave();
    return true;
}

// Out of a plug-in's own page: an effect's full page back to its chain (or to the Device View it was entered from),
// a PLUGIN track's PANEL to its EDIT, where the Device View's sound item shows it.
void Context::plugin_screen_leave() {
    if (ui.fx_panel) {
        ui.fx_panel = false;
        if (std::exchange(ui.fx_panel_device, false) && fx_chain_page(ui.page)) open(PageId::Stage);
        return;
    }
    const auto& t = track();
    if (ui.page == PageId::Stage && t.engine == EngineKind::Plugin && stage_find(t.engine, StageKind::PluginEdit).found)
        stage_go(ui, t.engine, StageKind::PluginEdit);
}

int Context::plugin_in_focus() const {
    const auto& t = project.tracks[ui.track % track_count];
    if (ui.page == PageId::PluginPresets && ui.presets_entry < max_plugins) return ui.presets_entry;
    // A door to a chain (the mixer's FX block, a chain page, Stage's FX: shell/bindings.h fx_door_chain): its effect in
    // hand, when that is a plug-in.
    if (const int n = fx_door_chain(project, ui); n >= 0) {
        const unsigned k = ui.fx_cursor[UiState::cursor_of(unsigned(n))];
        const auto& chain = project.chain(unsigned(n));
        if (k < chain.count() && chain.slots[k].kind == plugin_effect_kind && unsigned(chain.slots[k].params[0]) < max_plugins)
            return chain.slots[k].params[0];
        if (ui.page != PageId::Stage) return -1;
    }
    if (ui.page == PageId::Stage && t.engine == EngineKind::Plugin && t.plugin < max_plugins) return t.plugin; // B1 PRESETS, EDIT (and FX on no plug-in)
    return -1;
}

void Context::plugins_follow() {
    if (plugins) plugins->sync(project, plugins_asleep());
}

void Context::plugins_tick(uint32_t at) {
    if (!plugins) return;
    if (library) plugins->set_card(library->card()); // the card's top folder, as the sample library found it
    plugins->set_browsing(ui.page == PageId::Plugins); // the picker's rows probed in idle time only while it is open
    split_shared_plugins();
    presets_follow(); // a shared copy's plug-in in its own entry now: an open PRESETS list follows it
    if (stock_knob_fx()) stock_vst_tick(); // Purist's Knob FX on a card VST2 effect (phase 9)
    keep_let_go(); // before sync() lets go of what an edit no longer uses
    plugins->sync(project, plugins_asleep());
    programs_waiting_tick(); // hdslaveOS: a Program Change that came while its list was not whole
    { // hdslaveOS: find moved files: a plug-in found elsewhere on the card (the project names it there now, written by
      // the next save), or not at all
        PluginRack::FileNote note;
        while (plugins->take_file_note(note)) {
            if (note.entry >= max_plugins) continue;
            auto& ref = project.plugins[note.entry];
            if (note.from != ref.path) continue; // another plug-in there since
            if (!note.to.empty()) {
                if (note.to.size() < sizeof(ref.path)) std::snprintf(ref.path, sizeof(ref.path), "%s", note.to.c_str());
                continue;
            }
            const std::string name = ref.name[0] ? std::string(ref.name) : std::filesystem::path(note.from).stem().string();
            if (moved) moved->plugin_missing(name, at); // said once the rack has had its say: one name, or how many
        }
    }
    PluginRack::PresetResult result;
    while (plugins->take_preset_result(result)) {
        if (!result.error.empty()) { notice(ui::Icon::Warn, result.error); continue; }
        if (result.saving) notice(ui::Icon::Save, notice_name(result.name));
        if (result.entry == no_plugin) continue;
        auto& ref = project.plugins[result.entry];
        std::snprintf(ref.preset, sizeof(ref.preset), "/user/%s", result.name.c_str());
        if (!result.saving) plugins->restore(result.entry, std::move(result.state));
        plugins->sync(project, plugins_asleep());
        if (result.saving && ui.page == PageId::PluginPresets && ui.presets_entry == result.entry) {
            auto programs = plugins->programs(result.entry);
            auto place = preset_place(programs.list, programs.current);
            set_presets_folder(ui, place.folder);
            ui.presets_cursor = uint16_t(place.row);
        }
        plugin_panel_at = at - 50; // enable PRESETS immediately, including a synth's very first patch
        dirty = true;
    }
    delete_tick(*this); // the picker listed again once a plug-in is deleted (shell/delete_jobs.h)
    // The web page installed or deleted a plug-in: an open picker lists again, its cursor on the plug-in it was on.
    if (plugins->card_changes() != plugin_card_seen) {
        plugin_card_seen = plugins->card_changes();
        if (ui.page == PageId::Plugins) { // the folder asked for last, which may not be in yet: on the row under the cursor,
            // or, with a landing still to come (B1 not in yet), on the row that one was to land on
            const auto& view = plugin_view;
            if (!plugin_landing) {
                const PluginFile on = ui.plugins_cursor < view.files.size() ? view.files[ui.plugins_cursor] : PluginFile {};
                plugin_landing_row = on.path;
                plugin_landing_id = on.id;
            }
            plugin_landing = plugins->relist(plugin_landing_row, plugin_landing_id);
        }
    }
    if (ui.page == PageId::Plugins && plugins->changes() != plugin_view_seen) take_plugin_view();
    companion_requests();
    { // issue 99: the selected plug-in track's own pad colours, for the pad lights
        const auto& t = track();
        ui.plugin_pads_on = t.engine == EngineKind::Plugin && t.plugin < max_plugins && plugins->screen_pads(t.plugin, ui.plugin_pads);
    }
    // The cards' texts twenty times a second, and at once when the plug-in in view is another (refresh_plugin_panel).
    const int focus = plugin_in_focus();
    const bool moved = focus != (ui.plugin_panel.entry < max_plugins ? int(ui.plugin_panel.entry) : -1);
    if (moved || at - plugin_panel_at >= 50) {
        plugin_panel_at = at;
        { // the selected track's drum voices, for Keys and the pad lights (loaded after the pick, so asked each time)
            const auto& t = track();
            if (t.engine == EngineKind::Plugin && drum_pads(t)) plugins->drum_voices(t.plugin, ui.drum_voices);
            else if (ui.drum_voices.entry != no_plugin) ui.drum_voices = DrumVoices {};
        }
        refresh_plugin_panel();
    }
    tell_screen_view(); // after the panel: a page newly showing a screen is told in this tick
    // Back at the top of the page in view (plugin_screen_back()): out of it, if it is still the one in view.
    const uint32_t left = plugins->take_screens_left();
    if (const auto in_view = plugin_screen_place(project, ui, prints.freeze); in_view.entry >= 0 && in_view.area == 0 && ((left >> unsigned(in_view.entry)) & 1u))
        plugin_screen_leave();
    static std::vector<std::pair<unsigned, ScreenAction>> actions; // the MIDI thread's, its room kept
    actions.clear();
    plugins->take_screen_actions(actions);
    for (const auto& [entry, action] : actions) plugin_page_action(entry, action);
}

// A plug-in's own screen in view: what it is told, each tick, so a pot reaches its picture at once (and the rack takes
// input for that page only).
void Context::tell_screen_view() {
    if (!plugins) return;
    ScreenView view;
    if (const auto at = plugin_screen_place(project, ui, prints.freeze); at.entry >= 0) {
        view.entry = uint8_t(at.entry);
        view.area = at.area;
        view.rows = at.area ? app_profile().plugin_strip_rows : app_profile().plugin_page_rows; // the screen's area at the app's size
        view.shift = ui.shift;
        view.playing = host.playing();
        view.colour = ui::track_colour(ui.track).getARGB() & 0xffffffu;
        if (const auto& t = track(); t.engine == EngineKind::Plugin && drum_pads(t)) view.bank = uint8_t(drum_bank(t) + 1); // issue 99
        for (unsigned k = 0; k < 3; ++k) { view.pots[k] = ui.pots[k].position; view.live[k] = ui.pots[k].engaged ? 1 : 0; }
    }
    plugins->screen_view(view);
}

// Before a button, the wheel or K1-K3 acts (the shell): the panel read again only when the plug-in in view is another
// than the panel's (Pad Bank + pad, MIDI Remote, another page), with the rack told the page in view at once. Read on
// every press, a bridged plug-in's card texts would each cost a round trip under the lock its audio block takes. Its
// own screen in view now, the panel is read once more, the rack told: K1-K3 are then the three that screen names
// (PluginPanel::screen) from the first turn, not the rows Melodee's pages give it.
void Context::follow_plugin_focus() {
    if (!plugins) return;
    const int focus = plugin_in_focus();
    if (focus == (ui.plugin_panel.entry < max_plugins ? int(ui.plugin_panel.entry) : -1)) return;
    refresh_plugin_panel();
    tell_screen_view();
    if (plugin_screen_place(project, ui, prints.freeze).entry >= 0 && !ui.plugin_panel.screen) refresh_plugin_panel();
}

// The panel of the plug-in the page in view shows, read now: from plugins_tick (often), and by follow_plugin_focus
// before a button or the wheel acts when that is another plug-in. Stage passes over PANEL unless this panel says the track's plug-in draws its own screen
// (shell/features.h), so one twenty times a second, or another plug-in's (just after Pad Bank + pad, or back from the
// mixer), made − / +, the wheel and B1 act on PRESETS there and load a preset into a track that was on its PANEL.
void Context::refresh_plugin_panel() {
    if (!plugins) return;
    const int entry = plugin_in_focus();
    if (entry < 0) { ui.plugin_panel = PluginPanel {}; ui.plugin_screen_due = no_plugin; return; }
    plugins->panel(unsigned(entry), ui.plugin_row[size_t(entry)], ui.plugin_panel);
    ui.plugin_row[size_t(entry)] = ui.plugin_panel.row; // clamped to its rows
    plugin_screen_first(project, ui); // a plug-in just picked: its own screen once it is open (shell/screen_view.h)
}

} // namespace melodee
