// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Chop and To Pads, Record (sampling), Tempo, Keys and the scale, the Looper and PRINT on the Move, after
// melodee-move's Rail screens (its docs/ui/rail.png, tracks.png, looper.png).
#include "melodee/move_screens/common.h"
#include "melodee/move_screens/move_screens.h"
#include "melodee/move_screens/pages.h"
#include "melodee/engine/looper.h"
#include "melodee/engine/take_recorder.h"
#include "melodee/model/input_config.h"
#include "melodee/model/scales.h"
#include "melodee/pages/common.h"
#include "melodee/shell/chop.h"
#include "melodee/shell/print_engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace melodee::move_screens {

namespace {
std::string two_digits(unsigned n) {
    char text[8];
    std::snprintf(text, sizeof text, "%02u", n % 100);
    return text;
}
std::string clock_text(uint32_t frames) {
    char text[16];
    const double seconds = frames / 44100.0;
    std::snprintf(text, sizeof text, "%u:%04.1f", unsigned(seconds / 60), std::fmod(seconds, 60.0));
    return text;
}
} // namespace

// Chop (melodee-move's "SLC 07 /16"): the region's waveform, its cuts dotted, the slice in hand inverted; the chop's
// type and its slices along the foot. To Pads (the sheet): how the slices go onto the pads.
void draw_chop(Screen& s, const Snapshot& snap) {
    const auto& slices = snap.ui.slices;
    const uint32_t frames = snap.sample.frames;
    const unsigned selected = slices.count ? std::min<unsigned>(snap.ui.chop_slice, slices.count - 1) : 0;
    rail(s, "SLC", slices.count ? two_digits(selected + 1) : "", "/" + number(int(slices.count)));
    if (knob_view(s, snap, "SLC")) return;
    if (snap.ui.sheet_open && slices.count) { // TO PADS
        rail(s, "SLC", number(int(slices.count)), "PADS");
        title(s, number(int(slices.count)) + " slices to pads");
        unsigned first = 0;
        while (first < sampler_pads && snap.track().pads[first].used()) ++first;
        std::vector<Row> rows {{"Poly", "OVERLAP"}, {"Mono", "ONE AT A TIME"}, {"Thru", "TO THE END"}, {"Kit", ""},
                               {"Clip", snap.ui.settings.slice_pattern ? "ON" : "OFF"}};
        list(s, body_x, 10, body_w, 45, rows, int(snap.ui.sheet_row % rows.size()));
        if (first < sampler_pads) detail(s, "From " + pad_label(first));
        return;
    }
    if (!frames || !slices.count) {
        title(s, name_case(snap.sample.name).toStdString());
        s.label(body_x, 26, body_w, snap.sample.error.empty() ? "READING" : "CAN'T READ IT", Align::Centre);
        return;
    }
    const uint32_t from = slices.start[0], to = std::max(from + 1, slices.end(slices.count - 1, frames));
    const auto& o = snap.sample.overview;
    const size_t a = size_t(uint64_t(from) * o.size() / frames), b = std::max(a + 1, size_t(uint64_t(to) * o.size() / frames));
    const int y = 0, h = 52;
    auto x_of = [&](uint32_t f) { return body_x + int(int64_t(f - std::min(f, from)) * body_w / int64_t(to - from)); };
    const int sx = x_of(slices.start[selected]), ex = std::max(sx + 1, x_of(slices.end(selected, frames)));
    waveform(s, body_x, y, body_w, h, o.data() + a, std::min(b, o.size()) - a, sx - body_x, ex - body_x - 1);
    for (unsigned n = 1; n < slices.count; ++n) {
        const int cx = x_of(slices.start[n]);
        if (n == selected || n == selected + 1) continue;
        for (int yy = y; yy < y + h; yy += 2) s.set(cx, yy, !s.get(cx, yy)); // a dotted cut over the wave
    }
    s.fill(sx, y, 3, 2, false); // a tab on the slice's start
    detail(s, upper(chop_mode_name(snap.ui.chop_mode)), snap.sample.beats.tempo ? bpm_text(snap.sample.beats.tempo) + " BPM" : "");
}

// Record (sampling; melodee-move's REC screens): armed, the input's meters with the threshold and what it records
// onto; taking, the time large and the take growing; the rail its record light and the source.
void draw_record(Screen& s, const Snapshot& snap) {
    using State = TakeRecorder::State;
    const auto state = State(snap.take.state);
    const auto& in = snap.ui.settings.input;
    const std::string source = in.source == InputSource::Track ? "T" + number(in.track % track_count + 1) : fit_label(input_source_name(in.source), rail_w);
    rail_light(s, "REC", source, state == State::Recording);
    if (knob_view(s, snap, "REC")) return;
    const unsigned bars = rec_bars(in.length);
    const std::string length = in.length == rec_free ? "FREE" : in.length == rec_seq ? "SEQ" : number(int(bars)) + (bars == 1 ? " BAR" : " BARS");
    const bool taking = snap.ui.rec_pad >= 0 && snap.ui.rec_track == snap.ui.track;
    const std::string onto = taking ? pad_label(unsigned(snap.ui.rec_pad)) : track_name(snap, snap.ui.track);
    if (state == State::Recording || state == State::Done) {
        s.text(body_x + 1, 1, clock_text(snap.take.frames), Face::Regular, 2);
        const auto& peaks = snap.take.peaks;
        size_t shown = peaks.size();
        if (snap.take.length) shown = std::clamp<size_t>(size_t(uint64_t(snap.take.frames) * peaks.size() / snap.take.length), 1, peaks.size());
        const int w = snap.take.length ? int(shown * size_t(body_w) / peaks.size()) : body_w;
        waveform(s, body_x, 18, std::max(1, w), 34, peaks.data(), shown);
        if (w < body_w) s.hline(body_x + w, 35, body_w - w);
        detail(s, length, state == State::Done ? "SAVING" : onto);
        return;
    }
    // Armed or idle: the input's two sides, the threshold across them.
    const float threshold = in.at_once() ? -1.0f : float(in.threshold - InputConfig::threshold_min) / float(-InputConfig::threshold_min);
    auto level = [](float linear) { return linear > 1e-5f ? std::clamp((20 * std::log10(linear) + 60) / 60, 0.0f, 1.0f) : 0.0f; };
    meter(s, body_x + 1, 2, body_w - 2, 22, level(snap.take.left), level(snap.take.right), threshold);
    s.label(body_x + 1, 30, body_w - 1, length + " ONTO " + upper(onto));
    const std::string waits = state == State::Armed ? (in.at_once() ? "STARTS AT ONCE" : "WAITS " + number(in.threshold) + " DB")
                            : state == State::Cued ? "WAITS FOR THE BAR" : "REC STARTS IT";
    detail(s, waits);
}

// Tempo (Shift + Step 5): the BPM large, the bar's beats as it plays, half and double; from Shift + Step 7, the swing.
void draw_tempo(Screen& s, const Snapshot& snap) {
    const auto sig = time_signatures[snap.project.signature % time_signature_count];
    rail(s, "TMPO", {}, number(sig.beats) + "/" + number(sig.unit));
    if (knob_view(s, snap, "TMPO")) return;
    if (snap.ui.tempo_swing) { // opened by Shift + Step 7: the swing large, on the wheel
        const std::string swing = number(snap.project.swing) + "%";
        s.text(body_x + 1, 2, swing, Face::Regular, 3);
        s.label(body_x + 1, 26, body_w - 1, "SWING");
        detail(s, bpm_text(snap.tempo) + " BPM", snap.ui.settings.click ? "CLICK" : "");
        return;
    }
    const std::string bpm = bpm_text(snap.tempo);
    const std::string big = snap.tempo % 10 ? bpm : bpm + ".0";
    s.text(body_x + 1, 2, big, Face::Regular, text_width(big, Face::Regular, 3) <= body_w - 2 ? 3 : 2);
    s.label(body_x + 1, 26, body_w - 1, snap.project.seq_tempo ? "BPM, P" + number(snap.ui.lead_pattern % pattern_count + 1) : "BPM");
    // The bar's beats, the one playing filled.
    const unsigned bar = std::max(1u, snap.project.bar_ticks()), beats = std::max<unsigned>(1, sig.beats);
    const unsigned beat = snap.playing ? unsigned(uint64_t(snap.ticks % bar) * beats / bar) : beats;
    for (unsigned n = 0; n < beats && n < 16; ++n) {
        const int x = body_x + 1 + int(n) * 8;
        if (n == beat) s.fill(x, 38, 6, 6);
        else s.frame(x, 38, 6, 6);
    }
    detail(s, "HALF  DOUBLE", snap.ui.settings.click ? "CLICK" : "");
}

// Keys (the scale and the layout): the root and scale large, the layout under them, the cells.
void draw_keys(Screen& s, const Snapshot& snap) {
    const auto& t = snap.track();
    const auto& sc = scales()[size_t(snap.project.scale % scales().size())];
    rail(s, "KEYS", number(snap.ui.track % track_count + 1), note_letter(snap.project.root % 12));
    if (knob_view(s, snap, "KEYS")) return;
    const std::string name = std::string(note_letter(snap.project.root % 12)) + " " + sc.name;
    if (text_width(name, Face::Regular, 2) <= body_w - 1) s.text(body_x + 1, 1, name, Face::Regular, 2);
    else s.name(body_x + 1, 4, body_w - 1, name);
    cells(s, body_x, 18, body_w, 34, knob_cells(snap));
    detail(s, upper(layout_name(t.layout)), "OCT " + number(t.octave));
}

// The Looper: its four loops, each a row (its state, its bars, its waveform with where it plays), the one in hand
// inverted.
void draw_looper(Screen& s, const Snapshot& snap) {
    const unsigned in_hand = snap.ui.loop % loop_tracks;
    rail(s, "LPR", "L" + number(int(in_hand) + 1), snap.looper_on ? "ON" : "OFF");
    if (knob_view(s, snap, "LPR")) return;
    using State = looper::State;
    static const char* const states[] {"EMPTY", "ARM", "REC", "PLAY", "DUB", "STOP"};
    constexpr int row_h = 13;
    for (unsigned l = 0; l < loop_tracks && l < 4; ++l) {
        const auto& shown = snap.loops[l];
        const auto& v = shown.view;
        const int y = int(l) * row_h;
        const bool on = l == in_hand;
        if (on) s.fill(body_x, y, 14, row_h - 1);
        s.label(body_x, y + 3, 14, "L" + number(int(l) + 1), Align::Centre, !on);
        const int wx = body_x + 16, ww = 50;
        if (v.state != State::Empty) {
            waveform(s, wx, y, ww, row_h - 1, shown.peaks.data(), shown.peaks.size());
            if (v.length) s.vline(wx + int(uint64_t(v.position) * uint64_t(ww) / v.length), y, row_h - 1);
        } else {
            s.dotted_h(wx, y + row_h / 2, ww);
        }
        const std::string word = states[std::min<unsigned>(unsigned(v.state), 5)];
        s.label(wx + ww + 2, y + 3, width - (wx + ww + 2), v.bars && v.state != State::Empty ? word + " " + number(v.bars) : word, Align::Right);
    }
    detail(s, "", "");
}

// PRINT (freeze plan F2c): the track's patterns of the bank in view as the pads sit, those to print filled, those
// printed checked; while it prints, how far and what is left.
void draw_print(Screen& s, const Snapshot& snap) {
    const auto& sheet = snap.ui.print_sheet;
    const unsigned t = sheet.track % track_count;
    rail(s, "PRNT", number(int(t) + 1), snap.print.busy ? "BUSY" : "");
    if (knob_view(s, snap, "PRNT")) return;
    const unsigned first = (snap.ui.pattern_bank % pattern_banks) * 16;
    constexpr int cw = 25, ch = 9;
    for (unsigned k = 0; k < 16; ++k) {
        const unsigned p = first + k;
        const int row = 3 - int(k) / 4, col = int(k) % 4, x = body_x + col * (cw + 1), y = row * (ch + 1);
        const auto& sketch = snap.sketches[t][p % pattern_count];
        const bool picked = sheet.picked(p), done = (snap.print.done[p / 64] >> (p % 64)) & 1;
        if (picked) s.fill(x, y, cw, ch);
        else if (sketch.notes) s.frame(x, y, cw, ch);
        s.label(x, y + 1, cw, number(int(p) + 1), Align::Centre, !picked);
        if (done) s.set(x + cw - 2, y + 1, !picked);
    }
    if (snap.print.busy) {
        gauge(s, body_x + 1, 42, body_w - 2, 5, snap.print.count ? float(snap.print.through) / float(snap.print.count) : 0.0f);
        detail(s, "Printing " + number(snap.print.through) + "/" + number(snap.print.count), number(int(snap.print.seconds_left)) + "s");
        return;
    }
    unsigned count = 0;
    for (unsigned p = 0; p < pattern_count; ++p) count += sheet.picked(p);
    detail(s, number(int(count)) + (count == 1 ? " clip" : " clips"), "PUSH");
}

} // namespace melodee::move_screens

namespace melodee::move_screens {

// Pads: the kit's bank in view as the pads sit, each its sample's name, the last pad hit inverted, an empty one a dot.
void draw_pads(Screen& s, const Snapshot& snap) {
    const auto& t = snap.track();
    const unsigned bank = t.bank % sampler_banks;
    rail(s, "PADS", pad_label(t.last_pad), std::string("BNK") + char('A' + bank));
    if (knob_view(s, snap, "PADS")) return;
    if (t.engine != EngineKind::Sampler) { draw_generic(s, snap); return; }
    constexpr int cw = 25, ch = 12;
    for (unsigned n = 0; n < 16; ++n) {
        const unsigned kit = bank * 16 + n;
        const int row = 3 - int(n) / 4, col = int(n) % 4, x = body_x + col * (cw + 1), y = row * (ch + 1);
        const bool on = kit == t.last_pad % sampler_pads, used = t.pads[kit].used();
        if (on) s.fill(x, y, cw, ch);
        else if (used) s.frame(x, y, cw, ch);
        if (!used) { s.set(x + cw / 2, y + ch / 2, !on); continue; }
        const std::string name = name_case(melodee::pad_name(snap, kit)).toStdString();
        s.name(x + 1, y + 3, cw - 2, name.empty() ? pad_label(kit) : name, Align::Centre, !on, Face::Narrow);
    }
    detail(s, kit_pad_name(snap, t.last_pad), "");
}

// Sequences (Scenes): the sequences of the bank, each its name and tempo, the one playing marked, the one in hand lit.
void draw_scenes(Screen& s, const Snapshot& snap) {
    const unsigned in_hand = snap.project.scene % pattern_count;
    rail(s, "SCNE", number(int(in_hand) + 1), "SCN");
    if (knob_view(s, snap, "SCNE")) return;
    std::vector<Row> rows;
    const unsigned first = in_hand / 16 * 16;
    for (unsigned n = first; n < first + 16 && n < pattern_count; ++n) {
        const auto& sc = snap.project.scenes[n];
        Row r;
        r.text = number(int(n) + 1) + (sc.name[0] ? " " + name_case(sc.name).toStdString() : "");
        if (sc.tempo) r.right = bpm_text(sc.tempo);
        r.mark = n == in_hand && snap.playing;
        rows.push_back(r);
    }
    list(s, body_x, 0, body_w, 63, rows, int(in_hand - first));
}

} // namespace melodee::move_screens
