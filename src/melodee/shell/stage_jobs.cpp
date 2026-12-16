// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Stage's jobs on the MIDI thread (pages/stage_page.cpp draws it): PRESET's
// sound (and a plug-in's PRESETS) loading once the turning stops, and an empty track becoming a synth,
// a kit or a MIDI track.
#include "melodee/shell/context.h"
#include "melodee/engine/midi_engine.h"
#include "melodee/plugin/plugin_rack.h"
#include "melodee/shell/sample_library.h"
#include "melodee/shell/sound_list.h"
#include "melodee/shell/stage_map.h"
#include <algorithm>

namespace melodee {

void Context::preset_turn(int at) {
    std::array<uint16_t, max_listed> list {};
    unsigned count = sound_list(track(), ui, list);
    if (!count || !track().used()) return;
    if (frozen_edit(UndoScope {UndoScope::Kind::Sound, uint8_t(ui.track % track_count), 0})) return; // freeze plan F2c
    ui.preset_cursor = uint16_t(std::clamp(at, 0, int(count) - 1));
    ui.preset_due = std::max<uint32_t>(now + stage_preset_ms, 1);
}

// The plug-in's presets as PRESETS lists them; the wheel walks from the one under the cursor (still
// turning) or the one it plays (none yet: to the first, either way), and the one turned to loads once the turning
// has stopped stage_preset_ms. Against an end of the list nothing moves, and nothing while the plug-in opens (a
// user preset opens it again) or still looks for its presets (said): the list is not whole, so a place in it would
// name another preset once it is. Nothing either for one that would not open, or that the page shows stopped (a
// bridge that died). A frozen track asks only for a turn that would load, or once a deep freeze let its plug-in go.
// False: an open plug-in that has no presets (its face).
bool Context::plugin_preset_turn(int delta) {
    const auto& t = track();
    if (!plugins || t.engine != EngineKind::Plugin || t.plugin >= max_plugins) return false;
    const UndoScope sound {UndoScope::Kind::Sound, uint8_t(ui.track % track_count), 0};
    const auto status = plugins->status(t.plugin);
    if (status == PluginStatus::None) { // let go by a deep freeze: thawed first, as any change of its sound (F2c)
        frozen_edit(sound);
        return true;
    }
    if (status != PluginStatus::Ready) return true; // opening, or would not open: no preset to walk to, nor the octave
    if (ui.plugin_panel.entry == t.plugin && ui.plugin_panel.status == PluginStatus::Crashed) return true; // STOPPED
    auto programs = plugins->programs(t.plugin);
    if (programs.finding) { notice(ui::Icon::Ban, "Still loading"); return true; }
    if (programs.list.empty()) return false;
    int at = -1;
    if (ui.preset_due && ui.turn_entry == t.plugin) at = ui.turn_at; // still turning
    else for (size_t n = 0; n < programs.list.size(); ++n) if (programs.list[n].index == programs.current) at = int(n);
    const int to = std::clamp(at + delta, 0, int(programs.list.size()) - 1);
    if (to == at) return true;
    if (frozen_edit(sound) || frozen_plugin_edit(t.plugin)) return true; // the track in hand first, then any it shares with
    ui.turn_entry = t.plugin;
    ui.turn_at = uint16_t(to);
    ui.preset_due = std::max<uint32_t>(now + stage_preset_ms, 1);
    return true;
}

void Context::remote_preset(int steps) {
    const auto& t = track();
    if (t.engine == EngineKind::Plugin && t.plugin < max_plugins && plugins) {
        const bool still = frozen(ui.track); // asks "Unfreeze track N?" first (plugin_preset_turn)
        plugin_preset_turn(steps);
        if (still) return;
        const auto programs = plugins->programs(t.plugin);
        if (ui.preset_due && ui.turn_entry == t.plugin && ui.turn_at < programs.list.size())
            notice(ui::Icon::Plug, notice_name(programs.list[ui.turn_at].name)); // its name now, wherever you are; it loads once the knob rests
        else if (programs.list.empty())
            notice(ui::Icon::Ban, programs.finding ? "Still loading" : "No presets"); // still looking for them, or none
        return;
    }
    if (t.engine == EngineKind::Midi) { // PROGRAM 1-128 (0: none sent), sent as the PROGRAM page sends it
        const int was = t.params[midi_track::Program], next = std::clamp(was + steps, 1, 128);
        if (next == was) return;
        apply({Binding::Kind::Param, midi_track::Program, 0, 128, was}, next);
        notice(ui::Icon::Din, "Program " + std::to_string(t.params[midi_track::Program]));
        return;
    }
    notice(ui::Icon::Ban, "Plug-in or MIDI"); // the preset knob: plug-in and MIDI tracks
}

void Context::stage_tick(uint32_t at) {
    if (!ui.preset_due || at < ui.preset_due) return;
    ui.preset_due = 0;
    if (track().engine == EngineKind::Plugin) { // PRESETS: the plug-in's own
        if (!plugins || track().plugin != ui.turn_entry) return;
        const auto programs = plugins->programs(ui.turn_entry);
        if (programs.finding) return; // opened again since the turn: the place is in the list as it was whole
        const size_t to = ui.turn_at;
        // Turned away and back to the one it plays: it stays as it was edited, as a synth's sound below.
        if (to < programs.list.size() && programs.list[to].index == programs.current) return;
        choose_plugin_program(ui.turn_entry, int(to));
        return;
    }
    std::array<uint16_t, max_listed> list {};
    unsigned count = sound_list(track(), ui, list);
    if (!count || !track().used()) return;
    unsigned sound = list[std::min<unsigned>(ui.preset_cursor, count - 1)];
    if (sound != track().preset) load_sound(ui.track, track().engine, sound);
}

void Context::stage_new() {
    auto& t = track();
    if (t.used()) return;
    const auto& page = stage_page_now(ui, t, false); // an empty track: no pad
    switch (page.kind) {
    case StageKind::NewSynth: {
        std::array<EngineKind, size_t(EngineKind::Count)> engines {};
        unsigned count = new_engines(engines);
        if (!count) return;
        auto kind = engines[ui.new_engine % count];
        // A plug-in from the card first: the track turns PLUGIN only when one is picked (choose_plugin), so
        // CANCEL, or a card with no plug-ins, leaves it empty.
        if (kind == EngineKind::Plugin) { open_plugin_picker(UiState::PluginTarget::Instrument); return; }
        load_sound(ui.track, kind, std::min<unsigned>(ui.new_sound, std::max(engine_info(kind).sound_count, 1u) - 1));
        stage_go(ui, 0, 0); // PRESET
        break;
    }
    case StageKind::NewKit:
        load_sound(ui.track, EngineKind::Sampler, 0);
        t.name_from("KIT");
        stage_go(ui, 0, 0); // TRIM
        switch (ui.new_source % new_sources) {
        case 0: open(PageId::Samples); if (library) library->rescan(); break; // Sample Select
        default: open(PageId::Record); break;                                 // Sample Record
        }
        break;
    case StageKind::NewMidi:
        load_sound(ui.track, EngineKind::Midi, 0);
        set_param(ui.track, midi_track::Port, ui.new_port % midi_track::PortCount);
        set_param(ui.track, midi_track::Channel, std::clamp<int>(ui.new_channel, 1, midi_track::channel_multi));
        stage_go(ui, 0, 0); // DEVICE
        break;
    default: return;
    }
    dirty = true;
}

} // namespace melodee
