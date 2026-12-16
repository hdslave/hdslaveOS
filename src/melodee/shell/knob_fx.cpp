// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Knob FX (parity phase 7), as on the MPC: Knob FX turns the mode on and
// off; while on, K1-K3 (Shift: the second row) are the effect's, on every
// page. The Knob FX page walks the effects (wheel or Minus / Plus, Push
// loads), its pads switch the effect on per kit pad (a kit track) or per
// track, Shift + B2 switches it on for all, B3 bypasses. Rec Input FX puts
// it on the input during a take. Round 2 (knob fx C): K1-K3 keep two
// settings, A (B1) and B (B2); the pots change the one in hand, and the
// fader on the page slides the effect from A to B.
#include "melodee/engine/effect_info.h"
#include "melodee/engine/stock_knob_fx.h"
#include "melodee/shell/app_profile.h"
#include "melodee/shell/context.h"
#include "melodee/shell/knob_fx_names.h"
#include "melodee/shell/sample_library.h"
#include "melodee/shell/stock_vst2.h"
#include "melodee/plugin/plugin_rack.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace melodee {
using Type = Command::Type;

bool Context::knob_fx_kit() { return track().engine == EngineKind::Sampler; }

void Context::knob_fx_button() {
    auto& k = project.knob_fx;
    k.on = !k.on;
    if (stock_knob_fx()) { // the stock app's: the mode alone (its insert plays either way), a pop-up naming the effect
        ui.knob_cursor = project.stock_knob.fx;
        const unsigned fx = project.stock_knob.fx;
        const auto& vsts = stock_vst2_list(); // a card VST2 effect's own name (phase 9)
        const std::string name = stock_knob_is_vst2(fx) ? (fx - stock_knob_fx_count < vsts.size() ? vsts[fx - stock_knob_fx_count].name : std::string())
                                                       : std::string(stock_knob_fx(fx).name);
        if (k.on) notice(ui::Icon::Knob, notice_name(name), "Knob FX: " + name);
        send_knob_state();
        return;
    }
    if (k.on) {
        if (!k.kind) knob_fx_load(k.choice);
        ui.knob_cursor = k.choice;
        if (!stock_controls()) open(PageId::KnobFx); // the stock app: K1-K3 take the effect, the page stays
        notice(ui::Icon::Knob, notice_name(knob_fx_name(k.choice)), "Knob FX: " + knob_fx_name(k.choice));
    } else {
        if (ui.page == PageId::KnobFx && !stock_controls()) back();
        notice(ui::Icon::Knob, "Knob FX off", "Knob FX off");
    }
    send_knob_state();
}

void Context::knob_fx_load(unsigned entry) {
    if (stock_knob_fx()) { // the stock app's insert: the effect picked at its defaults (the same one again: as it is)
        auto& s = project.stock_knob;
        if (entry >= stock_knob_list_count()) return;
        if (s.on && s.fx == entry) return;
        // A card VST2 effect (phase 9): its plug-in in the entry the insert keeps for one (kept while one of the 28
        // plays, unused then), else a free one, opened at its own defaults.
        unsigned plugin = s.plugin;
        for (unsigned e = 0; stock_knob_is_vst2(entry) && plugin >= max_plugins && e < max_plugins; ++e)
            if (!project.plugins[e].used()) plugin = e;
        if (stock_knob_is_vst2(entry) && plugin >= max_plugins) { notice(ui::Icon::Plug, "Plug-ins full"); return; }
        s.on = true; s.fx = uint8_t(entry); s.plugin = uint8_t(plugin);
        s.values = stock_knob_defaults(entry);
        if (stock_knob_is_vst2(entry)) stock_vst_plugin(true);
        ui.stock_vst_text = {};
        send_stock_knob();
        dirty = true;
        return;
    }
    auto& k = project.knob_fx;
    const auto& e = knob_fx_entry(entry);
    k.choice = uint8_t(entry);
    k.kind = uint8_t(e.kind);
    const auto& info = effect_info(e.kind);
    for (unsigned q = 0; q < effect_params; ++q) k.params[q] = info.params[q].label ? info.params[q].initial : 0;
    send({Type::KnobFx, 0, 0, 0, int16_t(k.kind)});
    k.settle();
    if (e.param >= 0 && unsigned(e.param) < effect_params) knob_fx_param(unsigned(e.param), e.value);
    k.settle(); // the entry's own value in both A and B
    dirty = true;
}

void Context::knob_fx_param(unsigned q, int value) {
    if (stock_knob_fx()) { // the stock app's: a knob's 0..127 as its value 0..1 (a list's choice)
        auto& s = project.stock_knob;
        const int at = ui.stock_vst_param(s.fx, q);
        if (at < 0) return;
        s.on = true;
        s.values[size_t(at)] = stock_knob_from_cc(s.fx, q, value);
        send_stock_knob_value(unsigned(at));
        if (s.vst2() && plugins) { // the plug-in's parameter, and its value as it shows it
            plugins->set_param_index(s.plugin, plugins->live_generation(s.plugin), at, int(std::lround(s.values[size_t(at)] * plugin_param_max)));
            std::snprintf(ui.stock_vst_text[q % 6].data(), ui.stock_vst_text[q % 6].size(), "%s", plugins->param_text(s.plugin, at).c_str());
        }
        dirty = true;
        return;
    }
    auto& k = project.knob_fx;
    const auto& info = effect_info(EffectKind(k.kind));
    auto heard = [&](unsigned p) { // K1-K3's value p where the fader has it, to the engine
        if (!info.params[p].label) return;
        k.params[p] = k.morphed(p);
        send({Type::KnobFx, 0, uint8_t(p), 1, k.params[p]});
    };
    if (q == knob_morph) { // the fader, A to B
        k.morph = uint8_t(std::clamp(value, 0, 127));
        for (unsigned p = 0; p < 3; ++p) heard(p);
        dirty = true;
        return;
    }
    if (q >= effect_params) return;
    const auto& pi = info.params[q];
    if (!pi.label) return;
    auto v = int16_t(std::clamp<int>(value, pi.min, pi.max));
    if (q < 3) { k.setting()[q] = v; heard(q); } // K1-K3: the setting in hand, heard where the fader has it
    else { k.params[q] = v; send({Type::KnobFx, 0, uint8_t(q), 1, k.params[q]}); }
    dirty = true;
}

void Context::knob_fx_edit(unsigned setting) {
    auto& k = project.knob_fx;
    k.editing = uint8_t(setting ? 1 : 0);
    knob_fx_param(knob_morph, k.editing ? 127 : 0); // heard at it, so the pots change what is heard
}

void Context::knob_fx_pad(unsigned pad) {
    if (stock_knob_fx() && knob_fx_kit()) { // the stock app's: the kit's 128 pads' routes through its insert
        auto& pads = track().pads;
        const unsigned kit = track().bank % sampler_banks * 16 + pad % 16;
        bool all = true;
        for (const auto& p : pads) all &= !p.stock_direct;
        for (unsigned n = 0; n < sampler_pads; ++n) {
            const bool direct = all ? n != kit : (n == kit ? !pads[n].stock_direct : pads[n].stock_direct);
            if (pads[n].stock_direct == direct) continue;
            pads[n].stock_direct = direct;
            send_pad(ui.track, n);
        }
        dirty = true;
        return;
    }
    auto& k = project.knob_fx;
    if (knob_fx_kit()) {
        unsigned kit = track().bank % sampler_banks * 16 + pad % 16;
        if (stock_controls()) { // the stock app: with every pad of the bank on, a pad leaves that pad alone on
            const unsigned first = kit - pad % 16;
            bool all = true;
            for (unsigned n = 0; n < 16; ++n) all &= k.pad_on(ui.track, first + n);
            if (all) {
                for (unsigned n = 0; n < 16; ++n) k.set_pad(ui.track, first + n, first + n == kit);
                send_knob_targets();
                return;
            }
        }
        k.set_pad(ui.track, kit, !k.pad_on(ui.track, kit));
    } else {
        k.set_track(pad % track_count, !k.track_on(pad % track_count));
    }
    send_knob_targets();
}

void Context::knob_fx_all() {
    if (stock_knob_fx() && knob_fx_kit()) { // the stock app's B2: every pad through the insert
        auto& pads = track().pads;
        for (unsigned n = 0; n < sampler_pads; ++n)
            if (pads[n].stock_direct) { pads[n].stock_direct = false; send_pad(ui.track, n); }
        dirty = true;
        return;
    }
    auto& k = project.knob_fx;
    if (knob_fx_kit()) { // the bank in view: all on, or (all on already) all off
        unsigned first = track().bank % sampler_banks * 16;
        bool all = true;
        for (unsigned n = 0; n < 16; ++n) all &= k.pad_on(ui.track, first + n);
        for (unsigned n = 0; n < 16; ++n) k.set_pad(ui.track, first + n, !all);
        notice(ui::Icon::Knob, all ? "No pads" : "All pads", all ? "Knob FX: no pads" : "Knob FX: all pads");
    } else {
        bool all = k.tracks == 0xffff;
        k.tracks = all ? 0 : 0xffff;
        notice(ui::Icon::Knob, all ? "No tracks" : "All tracks", all ? "Knob FX: no tracks" : "Knob FX: all tracks");
    }
    send_knob_targets();
}

void Context::knob_fx_bypass() {
    if (stock_knob_fx()) { // the stock app's B3: its insert off or on
        auto& s = project.stock_knob;
        s.on = true;
        s.bypass = !s.bypass;
        send_stock_knob();
        dirty = true;
        return;
    }
    auto& k = project.knob_fx;
    k.bypass = !k.bypass;
    notice(ui::Icon::Knob, k.bypass ? "Knob FX bypassed" : "Knob FX engaged", k.bypass ? "Knob FX bypassed" : "Knob FX engaged");
    send_knob_state();
    dirty = true;
}

int UiState::stock_vst_param(unsigned fx, unsigned k) const {
    const int at = stock_knob_param(fx, k);
    return stock_knob_is_vst2(fx) && stock_vst_params && at >= int(stock_vst_params) ? -1 : at;
}

void Context::stock_vst_plugin(bool fresh) {
    const auto& s = project.stock_knob;
    if (!s.vst2() || s.fx - stock_knob_fx_count >= stock_vst2_list().size()) return;
    const auto& vst = stock_vst2_list()[s.fx - stock_knob_fx_count];
    auto& ref = project.plugins[s.plugin];
    if (!fresh && vst.path == ref.path) return;
    ref = PluginRef {};
    std::snprintf(ref.path, sizeof(ref.path), "%s", vst.path.c_str());
    std::snprintf(ref.name, sizeof(ref.name), "%s", vst.name.c_str());
    if (plugins) plugins->restore(s.plugin, {}); // at its own defaults, not with the state the entry had
    stock_vst_synced = 0;                        // its values read once it is open
    ui.stock_vst_params = 0;
}

void Context::stock_vst_tick() {
    stock_vst2_scan(library ? library->card() : std::string()); // the card's VST2 effects, as the stock app reads them at its start
    auto& s = project.stock_knob;
    if (!s.on || !s.vst2() || !plugins) { ui.stock_vst_text = {}; ui.stock_vst_params = 0; return; }
    const uint32_t generation = plugins->live_generation(s.plugin);
    if (generation && generation != stock_vst_synced) { // newly open: the knobs show its values
        std::vector<float> values;
        if (plugins->param_values(s.plugin, values)) {
            for (size_t n = 0; n < values.size() && n < s.values.size(); ++n) s.values[n] = std::clamp(values[n], 0.0f, 1.0f);
            ui.stock_vst_params = uint8_t(std::min<size_t>(values.size(), 255));
            stock_vst_synced = generation;
        }
    }
    for (unsigned q = 0; q < 6; ++q) {
        const int at = ui.stock_vst_param(s.fx, q);
        const std::string text = at >= 0 && generation ? plugins->param_text(s.plugin, at) : std::string();
        std::snprintf(ui.stock_vst_text[q].data(), ui.stock_vst_text[q].size(), "%s", text.c_str());
    }
}

// The stock app's Knob FX insert to the engine: its effect and whether it is off (a VST2 effect's plug-in entry in bits
// 8-15), then its values.
void Context::send_stock_knob() {
    const auto& s = project.stock_knob;
    Command c {Type::KnobFx, 0, 0, 5, int16_t(s.fx)};
    c.position = (s.on ? 1u : 0u) | (s.bypass ? 2u : 0u) | uint32_t(s.plugin) << 8;
    send(c);
    for (unsigned n = 0; n < s.values.size(); ++n) send_stock_knob_value(n);
}

void Context::send_stock_knob_value(unsigned n) {
    uint32_t bits;
    std::memcpy(&bits, &project.stock_knob.values[n % project.stock_knob.values.size()], 4);
    send({Type::KnobFx, 0, uint8_t(n), 6, int16_t(uint16_t(bits & 0xffff))});
    send({Type::KnobFx, 0, uint8_t(n), 7, int16_t(uint16_t(bits >> 16))});
}

void Context::send_knob_state() {
    const auto& k = project.knob_fx;
    send({Type::KnobFx, 0, 0, 2, int16_t((k.active() ? 1 : 0) | (ui.settings.input.fx ? 2 : 0))});
}

void Context::send_knob_targets() {
    const auto& k = project.knob_fx;
    Command tracks {Type::KnobFx, 0, 0, 3};
    tracks.position = k.tracks;
    send(tracks);
    for (unsigned quarter = 0; quarter < 4; ++quarter) { // pads change only on the track in view
        Command pads {Type::KnobFx, ui.track, uint8_t(quarter), 4};
        pads.position = uint32_t(k.pads[ui.track % track_count][quarter / 2] >> (quarter % 2 * 32));
        send(pads);
    }
    dirty = true;
}

// The stock app's Compressor (AppProfile::stock_comp): value k (Attack, Release, Amount, In Boost, Color, Bypass), 0..1.
void Context::set_stock_comp(unsigned k, float value) {
    if (k >= 6) return;
    auto& c = project.stock_comp;
    c.on = true;
    c.values[k] = std::clamp(value, 0.0f, 1.0f);
    uint32_t bits;
    std::memcpy(&bits, &c.values[k], 4);
    send({Type::Compressor, 0, 0, uint16_t(16 + 2 * k), int16_t(uint16_t(bits & 0xffff))});
    send({Type::Compressor, 0, 0, uint16_t(17 + 2 * k), int16_t(uint16_t(bits >> 16))});
    dirty = true;
}

// The master compressor (Shift + Pad 5). Under the stock app's (AppProfile::stock_comp): attack, release, amount and
// boost are its knobs' 0..127 (value / 127 in hundredths), on its Bypass turned round and Color its Color.
void Context::set_compressor(unsigned what, int value) {
    if (stock_comp()) {
        // The stock app takes a knob's 0..127 as value / 127 in hundredths (CC 50: 0.39).
        if (what >= 2 && what <= 5) set_stock_comp(what - 2, float(std::lround(std::clamp(value, 0, 127) * 100.0 / 127.0)) / 100.0f);
        else if (what == 0) set_stock_comp(5, value ? 0.0f : 1.0f);
        else if (what == 1) set_stock_comp(4, value ? 1.0f : 0.0f);
        return;
    }
    auto& c = project.compressor;
    switch (what) {
    case 0: c.on = value != 0; break;
    case 1: c.color = value != 0; break;
    case 2: c.attack = uint8_t(std::clamp(value, 0, 100)); value = c.attack; break;
    case 3: c.release = uint8_t(std::clamp(value, 0, 100)); value = c.release; break;
    case 4: c.amount = uint8_t(std::clamp(value, 0, 100)); value = c.amount; break;
    case 5: c.boost = uint8_t(std::clamp(value, 0, 24)); value = c.boost; break;
    case 6: c.sidechain = value != 0; break;
    case 7: c.key = uint8_t(std::clamp<int>(value, 0, track_count - 1)); value = c.key; break;
    case 8: c.key_pad = value < 0 || value >= int(sampler_pads) ? MasterComp::whole_kit : uint8_t(value); value = c.key_pad == MasterComp::whole_kit ? -1 : c.key_pad; break;
    default: return;
    }
    send({Type::Compressor, 0, 0, uint16_t(what), int16_t(value)});
    dirty = true;
}

} // namespace melodee
