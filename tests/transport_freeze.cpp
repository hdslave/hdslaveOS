// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
// Freeze with a plug-in that plays by itself, through PRINT, the rack and the engine: tests/clap_fixture.cpp built
// with MELODEE_TEST_SEQUENCER, whose Sine plays a bump on every sixteenth while it hears the song play, with no note
// sent. Run by tests/test_plugin_hosts.py: transport_freeze CARD PLUGIN MODE RATE.
//   freeze         a pattern without notes, not lit by default or by ALL, picked on PRINT and frozen: its print not
//                  silent, heard alone (not under the plug-in as well), the engine asleep under it; unfrozen, the
//                  plug-in plays on where the song is, the same to the sample as a run never frozen.
//   transport-off  TRANSPORT off: the plug-in plays only what it is sent, so a pattern without notes cannot be picked.
//   plain          the fixture built without it (a plug-in that plays nothing by itself): the pattern prints silent,
//                  so the track is not frozen.
//   deep-stage     frozen, then Shift + B3 DEEP FREEZE on Stage: the pattern without notes stays frozen, deep.
//   deep-command   frozen, then `melodee-freeze 1 deep` naming no pattern: the same.
//   gate           frozen, TRANSPORT switched: "Unfreeze track 1?" first, TRANSPORT as it was.
//   launch         frozen while a two-bar A2 plays, then launched from the Patterns page: it keeps its one bar (its
//                  print's), so the print plays.
//   scene          frozen while a two-bar A2 plays, then a sequence keeping it launched: it keeps its one bar, and the
//                  notice counts the track ("SEQ 2: 1 track").
//   song           frozen, then on Song: K2's list has it as a pattern of the track's, not as the next empty one.
// A frozen pattern without notes is not an empty one to write into (Context::pattern_free()):
//   song-own       Song's Shift + B3 on a clip of A2 copies it into A3, not over A1.
//   song-column    Song to pattern takes A3, the first column free of notes and prints.
//   vary           VARY on A128 writes into A2, the next free pattern after it, not A1.
//   capture        Capture while A1's print plays writes into A2.
//   deep-sheet     A1 and A2 (with a note) frozen, both unlit on PRINT, then DEEP FREEZE there: A2 alone (those
//                  with notes), not A1 as frozen before.
//   seq-copy       frozen while A2 plays, SEQ 1 keeping A128 copied to SEQ 2: its copy goes into A3, not A1.
//   gate-pending   TRANSPORT switched while the print is made (hdslaveOS's freeze waits for it): "Unfreeze track 1?"
//                  first, TRANSPORT as it was.
#include "melodee/engine/sample_data.h"
#include "melodee/plugin/plugin_rack.h"
#include "melodee/shell/pattern_name.h"
#include "melodee/shell/print_engine.h"
#include "melodee/shell/seq_layer.h"
#include "melodee/shell/shell.h"
#include "melodee/shell/song_range.h"
#include "melodee/model/generators.h"
#include "melodee/model/scene_links.h"
#include "runtime/controller.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <thread>

using namespace melodee;
namespace fs = std::filesystem;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string(__FILE__) + ":" + std::to_string(__LINE__) + ": " + #x); } while (false)

namespace {

struct Audio { std::vector<float> left, right; std::vector<int32_t> main; };

// One run of the project: frozen (picked on PRINT, then unfrozen there) or played through live. The audio of the bar
// after the unfreeze and of the one after it comes back, for the two runs to be compared.
Audio play(const std::string& card, const std::string& plugin, bool freeze, bool transport, unsigned rate, const std::string& mode) {
    constexpr unsigned block = EngineHost::block;
    // A bar of whole blocks (87.5 BPM at 44.1 kHz, 125 BPM at 48 kHz), so each pass starts on a block.
    const unsigned tempo = rate == 44100 ? 875 : 1250, bar_blocks = rate == 44100 ? 945 : 720;
    dsp::device_rate.store(rate);
    auto host = std::make_unique<EngineHost>();
    host->set_render_threads(0);
    auto rack = std::make_unique<PluginRack>(*host, freeze ? "frozen-" : "live-");
    rack->set_card(card);
    auto printer = std::make_unique<PrintEngine>(nullptr);
    printer->set_pager(&host->streams());
    auto shell = std::make_unique<Shell>(*host);
    shell->set_printer(printer.get());
    shell->set_plugins(rack.get());
    auto& c = shell->context();
    c.project_path = (fs::path(card) / (freeze ? "frozen.mldp" : "live.mldp")).string();
    c.now = 1000;
    c.project.tempo = uint16_t(tempo);
    c.project.signature = common_time;
    auto& track = c.project.tracks[0];
    load_sound(track, EngineKind::Plugin, 0);
    track.plugin = 0;
    std::snprintf(c.project.plugins[0].path, sizeof(PluginRef::path), "%s", plugin.c_str());
    c.project.plugins[0].transport = transport;
    auto& pattern = c.patterns.at[0][0]; // A1: no notes, a bar long
    pattern.length = c.project.bar_ticks();
    pattern.free = false;
    CHECK(pattern.empty());
    auto note_in = [&](unsigned p) { // a quarter note at the bar's start
        Event e;
        e.tick = 0; e.key = 60; e.velocity = 100; e.length = note_ticks(c.project.bar_ticks() / 4);
        auto& with = c.patterns.at[0][p];
        with.length = c.project.bar_ticks();
        with.free = false;
        CHECK(with.add(e));
    };
    if (mode == "song-own" || mode == "song-column" || mode == "deep-sheet") note_in(1); // A2
    if (mode == "song-own" || mode == "song-column") CHECK(c.project.song.place(Clip {0, 1, 0, 1, false})); // A2 on bar 1
    if (mode == "vary") note_in(pattern_count - 1); // A128
    const bool noted = mode == "song-own" || mode == "song-column" || mode == "deep-sheet" || mode == "vary";
    if (mode == "launch" || mode == "scene" || mode == "seq-copy") { // A2 plays first: two bars, no notes either
        auto& two = c.patterns.at[0][1];
        two.length = 2 * c.project.bar_ticks();
        two.free = false;
        track.pattern = 1;
    }
    host->load(c.project, c.patterns);
    host->set_audio_format(rate, block);
    host->set_print_tap(0, true);
    std::array<int32_t, block * 2> out {};
    auto render = [&] {
        while (host->streams().pump()) {}
        host->render(out.data(), block, 0.7f);
    };
    auto tick = [&] { c.plugins_tick(++c.now); c.print_tick(); };
    auto press = [&](SurfaceButton button, bool pressed) {
        SurfaceEvent event;
        event.input.kind = SurfaceInput::Kind::Button;
        event.input.index = uint8_t(button);
        event.input.pressed = pressed;
        shell->surface(event, c.now + 1);
    };
    auto tap = [&](SurfaceButton button) { press(button, true); press(button, false); };
    auto open_print = [&] { // Sample Record on a plug-in's track is a note take (Melodee 1.0): PRINT is its B3
        if (shell->ui().page != PageId::Record) tap(SurfaceButton::SampleRecord); // a freeze done goes back there
        if (shell->ui().page == PageId::Record) tap(SurfaceButton::TopRight);
    };
    auto spin = [&](auto done) {
        for (unsigned n = 0; n < 3000 && !done(); ++n) {
            tick();
            render();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        CHECK(done());
    };
    spin([&] { return rack->status(0) == PluginStatus::Ready; });
    for (unsigned n = 0; n < 32; ++n) { tick(); render(); }
    c.open(PageId::Stage);

    unsigned blocks = 0;
    auto advance = [&](unsigned until, Audio* capture = nullptr) {
        for (; blocks < until; ++blocks) {
            tick();
            render();
            if (!capture) continue;
            capture->left.insert(capture->left.end(), host->print_left(), host->print_left() + block);
            capture->right.insert(capture->right.end(), host->print_right(), host->print_right() + block);
            capture->main.insert(capture->main.end(), out.begin(), out.end());
        }
    };
    tap(SurfaceButton::Play);
    advance(bar_blocks / 2);
    const auto& sheet = shell->ui().print_sheet;
    if (freeze) {
        open_print(); // PRINT: by default the patterns with notes, so none lit here
        CHECK(shell->ui().page == PageId::Print && !sheet.picked(0));
        c.print_sheet_all(); // ALL: every pattern with notes, so still none
        CHECK(!sheet.picked(0));
        if (noted) { // those with notes were lit as it opened (ALL put them out): ALL again
            c.print_sheet_all();
            CHECK(!sheet.picked(0) && (sheet.picked(1) || sheet.picked(pattern_count - 1)));
        }
        unsigned pad = 0;
        while (pad < pattern_pads && shell->ui().pad_pattern(pad) != 0) ++pad;
        CHECK(pad < pattern_pads);
        c.print_sheet_pad(pad);
        if (!transport) { // it plays only what it is sent: A1 has nothing to print
            CHECK(!sheet.picked(0) && std::string(shell->ui().notice) == pattern_name(0) + " empty"); // Melodee 0.16's words
            tap(SurfaceButton::TopRight);
            CHECK(!sheet.printing && !c.frozen(0) && std::string(shell->ui().notice) == "No clip lit");
            return {};
        }
        CHECK(sheet.picked(0));
        tap(SurfaceButton::TopRight); // B3 FREEZE
        CHECK(sheet.printing && c.freeze_pending(0)); // hdslaveOS: frozen once the engine takes its pack
        if (mode == "gate-pending") { // TRANSPORT switched while it prints: asked first as well (its pack takes it now)
            c.toggle_plugin_transport(0);
            CHECK(shell->ui().ask == UiState::Ask::Unfreeze && c.project.plugins[0].transport && c.freeze_pending(0));
        }
        c.print_tick();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        while (printer->busy() && std::chrono::steady_clock::now() < deadline) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        CHECK(!printer->busy());
    }
    advance(2 * bar_blocks); // the print sent, and switched in on a bar line
    if (mode == "plain") { // it played nothing by itself: nothing frozen, and the sheet says why
        CHECK(!c.frozen(0) && !(host->printing_tracks() & 1) && !(host->frozen_tracks() & 1));
        const std::string said = shell->ui().notice;
        // Notices are three words since Melodee 0.16 (N9-A): the why goes to the print log.
        if (said != "T1 not frozen") throw std::runtime_error("notice: " + said);
        CHECK(printer->status().find("track 1 stays live: silent") != std::string::npos);
        return {};
    }
    auto wait_prints = [&] {
        c.print_tick();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        while (printer->busy() && std::chrono::steady_clock::now() < deadline) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        CHECK(!printer->busy());
    };
    if (mode == "deep-stage" || mode == "deep-command") {
        CHECK(c.frozen(0) && c.prints.freeze[0].plays(0) && !c.deep(0));
        if (mode == "deep-stage") c.deep_freeze(0);
        else { // `melodee-freeze 1 deep`: no pattern named
            Context::PrintAsk ask;
            ask.track = 0;
            ask.mode = Context::PrintAsk::Freeze;
            ask.deep = true;
            c.print(ask);
        }
        CHECK(c.freeze_requested[0].state == FreezeState::Deep && c.freeze_requested[0].plays(0)); // asked, not yet taken
        wait_prints();
        advance(blocks + 2 * bar_blocks);
        CHECK(c.deep(0) && c.prints.freeze[0].plays(0) && (host->printing_tracks() & 1));
        return {};
    }
    if (mode == "gate-pending") {
        CHECK(c.frozen(0) && c.project.plugins[0].transport);
        return {};
    }
    if (mode == "gate") {
        CHECK(c.frozen(0));
        c.toggle_plugin_transport(0);
        CHECK(shell->ui().ask == UiState::Ask::Unfreeze && c.project.plugins[0].transport && c.frozen(0));
        return {};
    }
    if (mode == "scene") {
        CHECK(c.frozen(0) && c.pattern_frozen(0, 0) && host->pattern_of(0) == 1); // A2 plays live
        c.ui.settings.sequences = true; // Settings > SEQ > Sequences: Off by default since Melodee 0.16
        c.project.scene = 1; // SEQ 2 keeps A1 for the track
        c.keep(0, 0);
        c.launch_scene(1);
        CHECK(pattern.length == c.project.bar_ticks() && !pattern.free); // the length its print was made at
        const std::string said = shell->ui().notice;
        if (said != "Scene 2") throw std::runtime_error("notice: " + said);
        return {};
    }
    auto asked_nothing = [&] { return shell->ui().ask != UiState::Ask::Unfreeze; };
    if (mode == "song-own") {
        CHECK(c.frozen(0) && c.pattern_frozen(0, 0) && c.pattern_frozen(0, 1));
        c.open(PageId::Song);
        shell->ui().track = 0;
        shell->ui().song_cursor = 0; // on the clip
        press(SurfaceButton::Shift, true);
        tap(SurfaceButton::TopRight); // Shift + B3: the clip's own pattern
        press(SurfaceButton::Shift, false);
        CHECK(c.project.song.count == 1 && c.project.song.clips[0].pattern == 2);
        CHECK(c.patterns.at[0][0].empty() && !c.patterns.at[0][2].empty() && c.pattern_frozen(0, 0) && asked_nothing());
        return {};
    }
    if (mode == "song-column") {
        CHECK(c.frozen(0) && c.pattern_frozen(0, 0));
        c.song_to_pattern();
        CHECK(!c.patterns.at[0][2].empty() && c.patterns.at[0][0].empty() && c.pattern_frozen(0, 0) && asked_nothing());
        return {};
    }
    if (mode == "vary") {
        CHECK(c.frozen(0) && c.pattern_frozen(0, 0) && c.pattern_frozen(0, pattern_count - 1));
        c.project.tracks[0].pattern = pattern_count - 1; // A128 in hand
        c.vary(Variation::Humanised);
        const std::string said = shell->ui().notice;
        if (said != std::string(variation_name(Variation::Humanised)) + " \xc2\xb7 " + pattern_name(1)) throw std::runtime_error("notice: " + said);
        CHECK(!c.patterns.at[0][1].empty() && c.patterns.at[0][0].empty() && c.pattern_frozen(0, 0) && asked_nothing());
        return {};
    }
    if (mode == "capture") {
        CHECK(c.pattern_frozen(0, 0) && host->pattern_of(0) == 0 && (host->printing_tracks() & 1));
        c.keep_played(0, 60, 100, true); // its pad played by hand over its print
        advance(blocks + bar_blocks / 4);
        c.keep_played(0, 60, 0, false);
        advance(blocks + bar_blocks / 4);
        c.capture();
        CHECK(!c.patterns.at[0][1].empty() && c.patterns.at[0][0].empty() && c.pattern_frozen(0, 0) && asked_nothing());
        return {};
    }
    if (mode == "seq-copy") {
        CHECK(c.frozen(0) && c.pattern_frozen(0, 0) && host->pattern_of(0) == 1); // A2 plays live
        c.ui.settings.sequences = true; // Off by default since Melodee 0.16: nothing kept in a sequence
        c.project.scene = 0;
        c.keep(0, pattern_count - 1); // SEQ 1 keeps A128: the next blank pattern after it is A1, then A3 (A2 plays)
        c.copy_scene(0, 1);
        CHECK(scene_target(c.project.tracks[0], 1) == 2 && c.pattern_frozen(0, 0));
        return {};
    }
    if (mode == "deep-sheet") {
        CHECK(c.pattern_frozen(0, 0) && c.pattern_frozen(0, 1));
        open_print(); // PRINT again: both lit, as frozen
        CHECK(shell->ui().page == PageId::Print && sheet.picked(0) && sheet.picked(1));
        for (unsigned p = 0; p < 2; ++p) { // nothing lit: a deep freeze still takes those with notes, A2
            unsigned pad = 0;
            while (pad < pattern_pads && shell->ui().pad_pattern(pad) != p) ++pad;
            CHECK(pad < pattern_pads);
            c.print_sheet_pad(pad);
        }
        CHECK(!sheet.picked(0) && !sheet.picked(1));
        c.print_sheet_go(true); // DEEP FREEZE (it takes over once printed, as every freeze here)
        CHECK(c.freeze_requested[0].state == FreezeState::Deep && c.freeze_requested[0].plays(1) && !c.freeze_requested[0].plays(0));
        wait_prints();
        advance(blocks + 2 * bar_blocks);
        CHECK(c.deep(0) && c.prints.freeze[0].plays(1) && !c.prints.freeze[0].plays(0));
        return {};
    }
    if (mode == "song") {
        CHECK(c.frozen(0) && c.pattern_frozen(0, 0));
        c.open(PageId::Song);
        SurfaceLights lights {};
        shell->lights(lights, c.now);
        CHECK(shell->ui().page == PageId::Song && (shell->ui().song_used[0] & 1));
        CHECK((song_pattern_list(shell->ui().song_used, 0) == std::vector<uint8_t> {0, 1})); // A1, then A2 the empty one
        return {};
    }
    if (mode == "launch") {
        CHECK(c.frozen(0) && host->pattern_of(0) == 1 && !(host->printing_tracks() & 1)); // A2 plays live
        c.open(PageId::Patterns);
        unsigned pad = 0;
        while (pad < pattern_pads && shell->ui().pad_pattern(pad) != 0) ++pad;
        CHECK(pad < pattern_pads);
        seq_pad(c, pad, true);
        seq_pad(c, pad, false);
        CHECK(pattern.length == c.project.bar_ticks() && !pattern.free); // the length its print was made at
        advance(blocks + 3 * bar_blocks);
        CHECK(host->pattern_of(0) == 0 && (host->printing_tracks() & 1));
        return {};
    }
    if (freeze) {
        CHECK(c.frozen(0) && !c.deep(0) && (host->printing_tracks() & 1));
        const auto* record = c.prints.find(0, 0);
        CHECK(record && record->tap == PrintTap::PostFx && record->tail == PrintTail::Loop);
        SampleData wav;
        CHECK(read_wav((fs::path(prints_folder(c.project_path)) / record->file).string(), wav).empty());
        CHECK(wav.frames == bar_blocks * block);
        float peak = 0;
        for (float v : wav.left) peak = std::max(peak, std::fabs(v));
        CHECK(peak > 0.2f); // the plug-in's own sixteenths, with no note sent
        Audio printed;
        advance(3 * bar_blocks, &printed);
        CHECK(printed.left == wav.left && printed.right == wav.right); // the print alone, to the sample
        CHECK(host->sleeping_tracks() & 1); // and the plug-in's engine asleep under it
        open_print(); // PRINT again: Shift + B1 UNFREEZE
        CHECK(shell->ui().page == PageId::Print && sheet.picked(0));
        press(SurfaceButton::Shift, true);
        tap(SurfaceButton::TopLeft);
        press(SurfaceButton::Shift, false);
        CHECK(!c.frozen(0));
    }
    advance(3 * bar_blocks + 8); // past the print's few milliseconds of fade
    CHECK(!(host->printing_tracks() & 1) && !(host->sleeping_tracks() & 1));
    Audio live;
    advance(5 * bar_blocks, &live);
    CHECK(host->print_waits() == 0 && host->print_underruns() == 0);
    float peak = 0;
    for (float v : live.left) peak = std::max(peak, std::fabs(v));
    CHECK(peak > 0.2f);
    return live;
}

} // namespace

int main(int argc, char** argv) {
    try {
        CHECK(argc == 5);
        const std::string card = argv[1], plugin = argv[2], mode = argv[3];
        const unsigned rate = unsigned(std::stoul(argv[4]));
        CHECK(rate == 44100 || rate == 48000);
        if (mode == "transport-off") {
            play(card, plugin, true, false, rate, mode);
        } else if (mode != "freeze") {
            CHECK(mode == "plain" || mode == "deep-stage" || mode == "deep-command" || mode == "gate" || mode == "launch" ||
              mode == "scene" || mode == "song" || mode == "song-own" || mode == "song-column" || mode == "vary" ||
              mode == "capture" || mode == "deep-sheet" || mode == "seq-copy" || mode == "gate-pending");
            play(card, plugin, true, true, rate, mode);
        } else {
            const Audio uninterrupted = play(card, plugin, false, true, rate, mode);
            const Audio resumed = play(card, plugin, true, true, rate, mode);
            CHECK(resumed.left == uninterrupted.left && resumed.right == uninterrupted.right);
            CHECK(resumed.main == uninterrupted.main);
        }
        std::printf("transport freeze %s ok\n", mode.c_str());
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
