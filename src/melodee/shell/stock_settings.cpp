// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/stock_settings.h"
#include "melodee/model/scales.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace melodee::stock_settings {

namespace {

// Where the value of entry `name` starts and ends (between its val quotes); npos when the file has no such entry.
std::pair<size_t, size_t> find_value(const std::string& xml, const std::string& name) {
    // The file breaks a long entry's line before val (AC5xAudioRecordingProperties.FixedLengthRecordingEnabled).
    const std::string key = "<VALUE name=\"" + name + "\"";
    const size_t at = xml.find(key);
    if (at == std::string::npos) return {std::string::npos, std::string::npos};
    size_t val = at + key.size();
    while (val < xml.size() && (xml[val] == ' ' || xml[val] == '\r' || xml[val] == '\n')) ++val;
    if (val == at + key.size() || xml.compare(val, 5, "val=\"") != 0) return {std::string::npos, std::string::npos};
    const size_t start = val + 5;
    const size_t end = xml.find('"', start);
    if (end == std::string::npos) return {std::string::npos, std::string::npos};
    return {start, end};
}

std::string escape(const std::string& text) {
    std::string out;
    for (const char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\n': out += "&#10;"; break;
        case '\r': out += "&#13;"; break;
        default: out += c;
        }
    }
    return out;
}

std::string unescape(const std::string& text) {
    std::string out;
    for (size_t n = 0; n < text.size(); ++n) {
        if (text[n] != '&') { out += text[n]; continue; }
        const size_t semi = text.find(';', n);
        if (semi == std::string::npos) { out += text[n]; continue; }
        const std::string entity = text.substr(n + 1, semi - n - 1);
        if (entity == "amp") out += '&';
        else if (entity == "lt") out += '<';
        else if (entity == "gt") out += '>';
        else if (entity == "quot") out += '"';
        else if (entity == "apos") out += '\'';
        else if (!entity.empty() && entity[0] == '#') out += char(std::strtol(entity.c_str() + 1, nullptr, 10));
        else { out += text.substr(n, semi - n + 1); }
        n = semi;
    }
    return out;
}

// An integer entry, or `otherwise` when the file has none or it is not a number.
int number(const std::string& xml, const char* name, int otherwise) {
    std::string text;
    if (!value(xml, name, text) || text.empty()) return otherwise;
    char* end = nullptr;
    const long v = std::strtol(text.c_str(), &end, 10);
    return end && *end == '\0' ? int(v) : otherwise;
}

bool put(std::string& xml, const char* name, int v) { return set_value(xml, name, std::to_string(v)); }

// MIDI Out Channel as the stock app shows it: the entry holds the channel, 1-16, and its factory 0 shows as 1 (stock
// 1.4.0.8 checked with 0, 4 and 16). 0 when the file has no such entry or holds no channel.
double real(const std::string& xml, const char* name, double otherwise) {
    std::string text;
    if (!value(xml, name, text) || text.empty()) return otherwise;
    char* end = nullptr;
    const double v = std::strtod(text.c_str(), &end);
    return end && *end == '\0' ? v : otherwise;
}

// A double as the file spells one: the shortest digits that read back as it ("0.5", "0.7079457640647888").
std::string spelled(double v) {
    char text[32];
    for (int digits = 1; digits <= 17; ++digits) {
        std::snprintf(text, sizeof(text), "%.*g", digits, v);
        if (std::strtod(text, nullptr) == v) break;
    }
    std::string out = text;
    if (out.find_first_of(".e") == std::string::npos) out += ".0";
    return out;
}

int out_channel(const std::string& xml) {
    const int v = number(xml, "AC50MidiProperties.ChannelOut", -1);
    return v == 0 ? 1 : v >= 1 && v <= 16 ? v : 0;
}

} // namespace

bool value(const std::string& xml, const std::string& name, std::string& out) {
    const auto [start, end] = find_value(xml, name);
    if (start == std::string::npos) return false;
    out = unescape(xml.substr(start, end - start));
    return true;
}

bool set_value(std::string& xml, const std::string& name, const std::string& text) {
    const auto [start, end] = find_value(xml, name);
    if (start == std::string::npos) return false;
    const std::string escaped = escape(text);
    if (xml.compare(start, end - start, escaped) == 0) return false;
    xml.replace(start, end - start, escaped);
    return true;
}

void read(const std::string& xml, Settings& s) {
    auto& m = s.midi;
    const int port = number(xml, "AC5xMidiProperties.MidiPort", -1);
    if (port >= 0 && port < int(MidiPort::Count)) m.port = MidiPort(port);
    const int in = number(xml, "AC50MidiProperties.ChannelIn", -1);
    if (in >= 0 && in <= 16) m.in_channel = uint8_t(in);
    const int out = out_channel(xml);
    if (out > 0) m.out_channel = uint8_t(out);
    const int pad_in = number(xml, "AC50MidiProperties.PadMidiIn", -1);
    if (pad_in >= 0) m.pad_in = pad_in != 0;
    const int pad_out = number(xml, "AC50MidiProperties.PadMidiOut", -1); // Never, Always
    if (pad_out == 0 || pad_out == 1) m.pad_out = PadMidiOut(pad_out);
    const int sync_in = number(xml, "AC5xMidiProperties.MidiSyncIn", -1); // Off, MIDI Clock
    if (sync_in == 0 || sync_in == 1) m.sync_in = MidiSync(sync_in);
    const int sync_out = number(xml, "AC5xMidiProperties.MidiSyncOut", -1);
    if (sync_out == 0 || sync_out == 1) m.sync_out = MidiSync(sync_out);
    const int thru = number(xml, "AC5xMidiProperties.MidiThru", -1);
    if (thru >= 0) m.thru = thru != 0;
    const int cv = number(xml, "AC5xMidiProperties.CVSyncOut", -1);
    if (cv >= 0) m.cv_out = cv != 0;
    const int base = number(xml, "AC5xMidiProperties.CVBase", -1); // 0-based: CV/Sync Base 1-8, Division 1-24
    if (base >= 0 && base < 8) m.cv_base = uint8_t(base + 1);
    const int division = number(xml, "AC5xMidiProperties.CVDivision", -1);
    if (division >= 0 && division < 24) m.cv_division = uint8_t(division + 1);
    auto takeover = [&](const char* name, Takeover& t) {
        const int v = number(xml, name, -1);
        if (v >= 0 && v < int(Takeover::Count)) t = Takeover(v);
    };
    takeover("AC5xSoftTakeoverProperties.Mode", s.knob_takeover);
    takeover("AC5xSoftTakeoverProperties.KnobFxMode", s.knob_fx_takeover);
    takeover("AC5xSoftTakeoverProperties.FaderMode", s.fader_takeover);
    // The fader (shell/stock_fader.h): on, and its target, the Fader page's row 0-6.
    const int fader_on = number(xml, "AC50FaderProperties.Enabled", -1);
    if (fader_on == 0 || fader_on == 1) s.stock_fader_on = fader_on == 1;
    const int fader_target = number(xml, "AC50FaderProperties.TargetMapping", -1);
    if (fader_target >= 0 && fader_target <= 6) s.stock_fader_target = uint8_t(fader_target);
    // 16 Levels: the scale by its name, the pad of the sample's own pitch. The stock app reads both at its start (its
    // SixteenLevelsType it does not: it starts on Tune whatever the entry holds).
    std::string scale;
    if (value(xml, "SixteenLevelsScale", scale)) {
        const int n = stock_scale_named(scale);
        if (n >= 0) s.stock_levels_scale = uint8_t(n);
    }
    const int origin = number(xml, "SixteenLevelsOriginalPad", -1);
    if (origin >= 0 && origin < 16) s.stock_levels_origin = uint8_t(origin);
    // Sample Record and Input Config (reference/session-1/FINDINGS.md in sample-purist, phase 4): the source 0-7 in
    // InputSource's order, Monitor 0-2 in Monitor's, the threshold in dB ("-40.0"), Free or Seq, Rec Input Effects.
    auto& rec = s.input;
    const int source = number(xml, "AC5xAudioRecordingProperties.InputSource", -1);
    if (source >= 0 && source < int(InputSource::Track)) rec.source = InputSource(source);
    const int monitor = number(xml, "AC5xAudioRecordingProperties.Monitor", -1);
    if (monitor >= 0 && monitor < int(Monitor::Count)) rec.monitor = Monitor(monitor);
    std::string db;
    if (value(xml, "AC5xAudioRecordingProperties.ThresholdInDecibels", db) && !db.empty()) {
        char* end = nullptr;
        const double v = std::strtod(db.c_str(), &end);
        if (end && *end == '\0') rec.threshold = int8_t(std::clamp<long>(std::lround(v), InputConfig::threshold_min, 0));
    }
    const int fixed = number(xml, "AC5xAudioRecordingProperties.FixedLengthRecordingEnabled", -1);
    if (fixed == 0 || fixed == 1) rec.length = uint8_t(fixed ? rec_seq : rec_free);
    s.preview = true; // the browser's Preview: on at every start, as the stock app's (the file has no entry for it)
    // The metronome (sample-purist reference/session-1/FINDINGS.md, "The sequencer"): Off, On or Rec, the count-in, its
    // level (Metro Vol, hundredths of 0..1: 40 log10 v + 6 dB). A sequence not made yet's length and time signature.
    const int play = number(xml, "metronomePlay", -1);
    if (play >= 0 && play <= 2) s.click = uint8_t(play);
    const int count = number(xml, "metronomeCountIn", -1);
    if (count == 0 || count == 1) s.count_in = count == 1;
    const double level = real(xml, "metronomeVolume", -1);
    if (level >= 0 && level <= 1) s.click_level = uint8_t(std::lround(level * 100));
    const int bars = number(xml, "ProjectDefaults.defaultSequenceLengthBars", -1);
    if (bars >= 1 && bars <= 128) s.stock_sequence_bars = uint8_t(bars);
    const double fresh = real(xml, "ProjectDefaults.defaultTempo", -1);
    if (fresh >= 30 && fresh <= 300) s.stock_sequence_tempo = uint16_t(std::lround(fresh * 10));
    const int beats = number(xml, "ProjectDefaults.defaultTimeSignatureNumerator", -1);
    if (beats >= 1 && beats <= 32) s.stock_signature_beats = uint8_t(beats);
    const int unit = number(xml, "ProjectDefaults.defaultTimeSignatureDenominator", -1); // 2 a quarter (factory), 3 an eighth
    if (unit >= 1 && unit <= 4) s.stock_signature_unit = uint8_t(1u << unit);
    const int fx = number(xml, "AC5xAudioRecordingProperties.InputEffectsEnabled", -1);
    if (fx == 0 || fx == 1) rec.fx = fx == 1;
}

bool write(std::string& xml, const Settings& s) {
    const auto& m = s.midi;
    bool changed = false;
    changed |= put(xml, "AC5xMidiProperties.MidiPort", int(m.port));
    changed |= put(xml, "AC50MidiProperties.ChannelIn", m.in_channel);
    const int out = out_channel(xml);
    if (out > 0 && m.out_channel >= 1 && m.out_channel <= 16 && m.out_channel != out) changed |= put(xml, "AC50MidiProperties.ChannelOut", m.out_channel);
    changed |= put(xml, "AC50MidiProperties.PadMidiIn", m.pad_in ? 1 : 0);
    if (m.pad_out == PadMidiOut::Never || m.pad_out == PadMidiOut::Always) changed |= put(xml, "AC50MidiProperties.PadMidiOut", int(m.pad_out));
    if (m.sync_in != MidiSync::Mtc) changed |= put(xml, "AC5xMidiProperties.MidiSyncIn", int(m.sync_in));
    if (m.sync_out != MidiSync::Mtc) changed |= put(xml, "AC5xMidiProperties.MidiSyncOut", int(m.sync_out));
    changed |= put(xml, "AC5xMidiProperties.MidiThru", m.thru ? 1 : 0);
    changed |= put(xml, "AC5xMidiProperties.CVSyncOut", m.cv_out ? 1 : 0);
    // CV/Sync Base and Division, 0-based; a value out of the page's range is left as the file has it.
    auto cv_pick = [&](const char* name, unsigned v, int count) {
        const int was = number(xml, name, -1);
        if (was >= 0 && was < count && v >= 1 && int(v) <= count) changed |= put(xml, name, int(v) - 1);
    };
    cv_pick("AC5xMidiProperties.CVBase", m.cv_base, 8);
    cv_pick("AC5xMidiProperties.CVDivision", m.cv_division, 24);
    changed |= put(xml, "AC5xSoftTakeoverProperties.Mode", int(s.knob_takeover));
    changed |= put(xml, "AC5xSoftTakeoverProperties.KnobFxMode", int(s.knob_fx_takeover));
    changed |= put(xml, "AC5xSoftTakeoverProperties.FaderMode", int(s.fader_takeover));
    changed |= put(xml, "AC50FaderProperties.Enabled", s.stock_fader_on ? 1 : 0);
    changed |= put(xml, "AC50FaderProperties.TargetMapping", int(s.stock_fader_target));
    changed |= set_value(xml, "SixteenLevelsScale", stock_scales()[s.stock_levels_scale % stock_scales().size()].name);
    const auto& rec = s.input;
    if (rec.source < InputSource::Track) changed |= put(xml, "AC5xAudioRecordingProperties.InputSource", int(rec.source));
    changed |= put(xml, "AC5xAudioRecordingProperties.Monitor", int(rec.monitor));
    std::string db;
    if (!value(xml, "AC5xAudioRecordingProperties.ThresholdInDecibels", db) || std::strtod(db.c_str(), nullptr) != double(rec.threshold))
        changed |= set_value(xml, "AC5xAudioRecordingProperties.ThresholdInDecibels", std::to_string(int(rec.threshold)) + ".0");
    if (rec.length == rec_free || rec.length == rec_seq)
        changed |= put(xml, "AC5xAudioRecordingProperties.FixedLengthRecordingEnabled", rec.length == rec_seq ? 1 : 0);
    changed |= put(xml, "AC5xAudioRecordingProperties.InputEffectsEnabled", rec.fx ? 1 : 0);
    if (s.click <= 2) changed |= put(xml, "metronomePlay", s.click);
    changed |= put(xml, "metronomeCountIn", s.count_in ? 1 : 0);
    const double level = real(xml, "metronomeVolume", -1);
    if (level >= 0 && std::lround(level * 100) != s.click_level) changed |= set_value(xml, "metronomeVolume", spelled(double(float(s.click_level / 100.0))));
    return changed;
}

xpj::StockMidi project_midi(const std::string& xml) {
    xpj::StockMidi midi; // External MIDI, 20-0 (stock 1.4.0.8, MIDI Port 0)
    if (number(xml, "AC5xMidiProperties.MidiPort", 0) == int(MidiPort::Usb)) {
        midi.port_name = "USB MIDI Port";
        midi.port_id = "28-0";
    }
    midi.in_channel = number(xml, "AC50MidiProperties.ChannelIn", 0);
    midi.out_channel = number(xml, "AC50MidiProperties.ChannelOut", 0);
    return midi;
}

double new_sequence_bpm(const std::string& xml) {
    std::string text;
    if (!value(xml, "ProjectDefaults.defaultTempo", text)) return 0;
    const double bpm = std::strtod(text.c_str(), nullptr);
    return bpm > 0 ? bpm : 0;
}

xpj::NewProjectDefaults new_project_defaults(const std::string& xml) {
    xpj::NewProjectDefaults d;
    auto real = [&xml](const char* name, double& out) { // "128.0", "1.0"
        std::string text;
        if (!value(xml, name, text) || text.empty()) return;
        char* end = nullptr;
        const double v = std::strtod(text.c_str(), &end);
        if (end && *end == '\0') out = v;
    };
    real("ProjectDefaults.defaultTempo", d.tempo);
    d.master_tempo = number(xml, "ProjectDefaults.defaultMasterTempo", d.master_tempo ? 1 : 0) != 0;
    d.fixed_colour = number(xml, "ProjectDefaults.useFixedTrackColour", d.fixed_colour ? 1 : 0) != 0;
    d.colour = number(xml, "ProjectDefaults.defaultTrackRowColour", int(d.colour));
    d.midi_monitor = number(xml, "ProjectDefaults.defaultMidiMonitorState", int(d.midi_monitor));
    d.filter_type = number(xml, "ProjectDefaults.defaultDrumAndKeygroupFilter", int(d.filter_type));
    real("ProjectDefaults.defaultEnvAttack", d.env_attack);
    real("ProjectDefaults.defaultEnvDecay", d.env_decay);
    return d;
}

} // namespace melodee::stock_settings
