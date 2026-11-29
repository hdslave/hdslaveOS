// SPDX-License-Identifier: AGPL-3.0-only
#include "melodee/engine/engine_host.h"
#include "melodee/engine/sample_data.h"
#include "melodee/shell/audio_tracks.h"
#include "melodee/shell/print_engine.h"
#include "melodee/shell/sample_library.h"
#include "melodee/shell/shell.h"
#include "runtime/controller.h"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <thread>

using namespace melodee;
namespace fs = std::filesystem;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)

namespace {

void song_recording(const std::string& top, bool edit_while_writing, bool undo_while_writing) {
    auto host = std::make_unique<EngineHost>();
    host->set_render_threads(0);
    auto printer = std::make_unique<PrintEngine>(nullptr);
    auto shell = std::make_unique<Shell>(*host);
    shell->set_printer(printer.get());
    auto& c = shell->context();
    c.project_path = top + "/song.mldp";
    constexpr unsigned t = 2;
    load_sound(c.project.tracks[t], EngineKind::Audio, 0);
    auto& first = c.patterns.at[t][0] = Pattern {};
    first.free = false; // an existing empty one-bar pattern needs a usable undo step too
    first.length = c.project.bar_ticks();
    shell->load_engine();
    CHECK(c.record_song_audio(t, 0));
    CHECK(c.song_take.pattern == 0);
    c.song_take.last = 0; // the engine reached the first bar
    c.end_song_take();
    CHECK(c.project.song.clip_at(t, 0) >= 0);
    CHECK(!first.audio.used());

    auto& other = c.patterns.at[4][0];
    const auto before = other.length;
    if (edit_while_writing)
        c.edit_pattern(4, 0, "Other track", [&] { other.length += c.project.bar_ticks(); });
    if (undo_while_writing) {
        if (edit_while_writing) c.undo();
        c.undo();
        CHECK(c.project.song.clip_at(t, 0) < 0);
    }

    // Deliver the worker's successful write after the intervening operations.
    AudioTakeDone take;
    take.job = {c.takes_folder(), 1, t, 1200};
    take.pattern = 0;
    take.frames = 44100;
    c.land_song_take(take);
    if (undo_while_writing) {
        CHECK(!first.audio.used());
        c.redo();
        CHECK(c.project.song.clip_at(t, 0) >= 0);
        if (edit_while_writing) c.redo();
    }
    CHECK(first.audio.used() && first.audio.take == 1);
    if (edit_while_writing) {
        CHECK(other.length == before + c.project.bar_ticks());
        c.undo();
        CHECK(other.length == before && first.audio.used());
    }
    c.undo();
    CHECK(c.project.song.clip_at(t, 0) < 0 && !first.audio.used());
    c.redo();
    CHECK(c.project.song.clip_at(t, 0) >= 0 && first.audio.used());
}

void flatten_pads(const std::string& card) {
    const std::string samples = card + "/Melodee/Samples";
    fs::create_directories(samples);
    setenv("MELODEE_SAMPLES", card.c_str(), 1);
    setenv("MELODEE_INTERNAL", card.c_str(), 1);
    HardwareMixer mixer;
    Platform platform;
    SystemServices services;
    ClockIo clock;
    CardShare share(services, card, card + "/mounts", card + "/gadget", card + "/saved");
    PowerButton power;
    JackDetect jacks;
    UsbAudioOutput usb;
    MidiPorts midi;
    Hardware hw {mixer, platform, services, clock, share, power, jacks, usb, midi};
    auto host = std::make_unique<EngineHost>();
    host->set_render_threads(0);
    auto library = std::make_unique<SampleLibrary>(*host);
    auto printer = std::make_unique<PrintEngine>(library.get());
    printer->set_pager(&host->streams());
    auto shell = std::make_unique<Shell>(*host);
    shell->set_library(library.get());
    shell->set_printer(printer.get());
    auto& c = shell->context();
    c.project_path = card + "/Melodee/project.mldp";
    auto& track = c.project.tracks[0];
    load_sound(track, EngineKind::Sampler, 0);
    shell->load_engine();
    std::array<int32_t, EngineHost::block * 2> audio {};
    auto pass = [&] {
        library->service(hw);
        host->render(audio.data(), EngineHost::block, 0.7f);
    };
    auto wait = [](auto done, auto step) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (!done() && std::chrono::steady_clock::now() < deadline) {
            step();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        CHECK(done());
    };
    pass();

    std::array<unsigned, 2> original {};
    for (unsigned n = 0; n < original.size(); ++n) {
        const std::string name = n ? "second" : "first";
        const std::string path = samples + "/" + name + ".wav";
        SampleData data;
        adopt(data, std::vector<float>(2048, 0.25f), std::vector<float>(2048, 0.25f), 44100);
        CHECK(write_wav(path, data).empty());
        const int slot = c.sample_slot(path, name);
        CHECK(slot >= 0);
        original[n] = unsigned(slot);
        track.pads[n].sample = uint16_t(slot);
        wait([&] { return library->slot(unsigned(slot)).ready; }, pass);
        c.project.samples.edit(unsigned(slot)).frames = library->slot(unsigned(slot)).frames;
        c.send_pad(0, n);
    }
    pass();

    // Queue both finished renders before servicing the library; both waits must keep their own pad snapshot.
    for (unsigned n = 0; n < original.size(); ++n) {
        track.last_pad = uint8_t(n);
        c.flatten_pad();
        CHECK(c.ui.flatten_track == 0 && c.ui.flatten_pad == n);
        wait([&] { return !printer->busy(); }, [] {});
        c.flatten_tick();
        CHECK(c.ui.flatten_track < 0 && track.pads[n].sample == original[n]);
    }
    wait([&] { return track.pads[0].sample != original[0] && track.pads[1].sample != original[1]; },
         [&] { pass(); c.flatten_landed(); });
    CHECK(track.pads[0].sample != track.pads[1].sample);
    c.undo();
    CHECK((track.pads[0].sample == original[0]) != (track.pads[1].sample == original[1]));
    c.undo();
    CHECK(track.pads[0].sample == original[0] && track.pads[1].sample == original[1]);
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const std::string mode = argv[2];
    if (mode == "song") {
        song_recording(argv[1], false, false);
        song_recording(argv[1], true, false);
        song_recording(argv[1], true, true);
    } else if (mode == "flatten") {
        flatten_pads(argv[1]);
    } else {
        return 2;
    }
}
