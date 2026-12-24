// SPDX-License-Identifier: AGPL-3.0-only
#include "melodee/engine/print_render.h"
#include "melodee/pages/common.h" // cards_of: frozen-elsewhere and shared-frozen check the cards' snowflakes
#include "melodee/pages/page.h" // draw_name_sheet: name-target draws the sheet
#include "melodee/pages/pages.h"
#include "melodee/plugin/plugin_rack.h"
#include "melodee/plugin/plugin_files.h" // clap_id_hash: the fixture's effect by name, for the fx modes
#include "melodee/plugin/plugin_support.h" // plugin_support_folder: relative-stage
#include "melodee/plugin/preset_rows.h"
#include "melodee/shell/ask.h" // leave_saved: prints-leaving
#include "melodee/shell/audio_tracks.h"
#include "melodee/shell/mpc3_export.h" // export_mpc3_project: prints-stock opens one
#include "melodee/shell/packs.h" // picker-art
#include "melodee/ui/covers.h"
#include "melodee/shell/features.h" // stage_skip: the page Stage shows
#include "melodee/shell/shell.h"
#include "melodee/shell/stage_map.h"
#include "melodee/shell/print_engine.h"
#include "melodee/shell/project_store.h"
#include "melodee/shell/set_overview.h" // prints-leaving opens a project from it
#include "melodee/shell/screen_view.h" // plugin_screen_place: shared-frozen checks where a frozen track's PANEL shows its screen
#include "melodee/shell/track_copy.h"
#include "print_files.h" // the prints- modes: print files as builds write them, and a card that fails
#include "print_model.h"
#include "audio_model.h"
#include "cut_off.h"
#include "runtime/controller.h"
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <sched.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <thread>

using namespace melodee;
namespace fs = std::filesystem;
#define CHECK(x) do { if (!(x)) throw std::runtime_error("line " + std::to_string(__LINE__) + ": " #x); } while (false)
// How long a wait on the rack's threads may take (a plug-in opening, a listing): generous, since a VM busy with other
// builds slows them many times over. A passing run never comes near it.
constexpr auto patience = std::chrono::seconds(300);

static void run_job(PrintEngine& printer, PrintJob job) {
    CHECK(printer.start(std::move(job)));
    const auto deadline = std::chrono::steady_clock::now() + patience;
    while (printer.busy() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    CHECK(!printer.busy());
}

static SampleData print_wav(PrintEngine& printer, PrintJob job) {
    const auto folder = prints_folder(job.project_path);
    run_job(printer, std::move(job));
    PrintResult result;
    CHECK(printer.take(result) && result.made && result.error.empty());
    SampleData wav;
    CHECK(read_wav((fs::path(folder) / result.record.file).string(), wav).empty());
    return wav;
}

// The last step feeds a fully wet quarter-note Echo. Empty bars let the same note and its
// effects decay inside the pattern, independently of the shorter print's Ring cutoff.
// An MPC plug-in folder (a library and a folder of skins beside it) whose copies an earlier process left in the stage
// under the names this one gives them (it ended without removing them: killed, or gone with _Exit), the skins linked
// as the rack links them: the rack copies over them and the plug-in opens.
static void stale_stage(const std::string& card, const std::string& plugin) {
    const fs::path folder(plugin), stage(plugin_stage_folder());
    CHECK(fs::is_directory(folder / "Skins"));
    for (int n = 1; n <= 4; ++n)
        for (const std::string tag : {"e0-", "probe-"}) {
            const auto left = stage / (tag + std::to_string(n)) / folder.filename();
            fs::create_directories(left);
            for (const auto& file : fs::directory_iterator(folder))
                if (file.is_regular_file()) fs::copy_file(file.path(), left / file.path().filename(), fs::copy_options::overwrite_existing);
            fs::create_directory_symlink(folder / "Skins", left / "Skins");
        }
    auto host = std::make_unique<EngineHost>();
    host->set_render_threads(0);
    auto rack = std::make_unique<PluginRack>(*host, "", false);
    auto shell = std::make_unique<Shell>(*host);
    auto& c = shell->context();
    auto& project = shell->project();
    rack->set_card(card);
    shell->set_plugins(rack.get());
    std::snprintf(project.plugins[0].path, sizeof(project.plugins[0].path), "%s", plugin.c_str());
    load_sound(project.tracks[0], EngineKind::Plugin, 0);
    project.tracks[0].plugin = 0;
    const auto end = std::chrono::steady_clock::now() + patience;
    for (unsigned i = 0; std::chrono::steady_clock::now() < end && (i < 30 || (rack->status(0) != PluginStatus::Ready && rack->status(0) != PluginStatus::Failed)); ++i) {
        c.plugins_tick(++c.now);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (rack->status(0) != PluginStatus::Ready) {
        PluginPanel panel;
        rack->panel(0, 0, panel);
        std::fprintf(stderr, "stale-stage: status %d: %s\n", int(rack->status(0)), panel.error);
    }
    CHECK(rack->status(0) == PluginStatus::Ready);
    shell->set_plugins(nullptr);
    std::printf("stale-stage ok\n");
}

static void native_ring_wav(const std::string& card, const std::string& plugin) {
    PrintEngine printer(nullptr);
    auto job_of = [&](unsigned bars, EffectKind kind) {
        PrintJob job;
        job.card_top = card;
        job.project_path = (fs::path(card) / (std::to_string(bars) + ".mldp")).string();
        job.patterns = {0}; job.tail = PrintTail::Ring; job.tap = PrintTap::PostFx;
        job.project = std::make_unique<Project>();
        job.bank = std::make_unique<PatternBank>();
        job.project->tempo = 1200;
        auto& track = job.project->tracks[0];
        load_sound(track, EngineKind::Plugin, 0);
        track.plugin = 0;
        std::snprintf(job.project->plugins[0].path, sizeof(PluginRef::path), "%s", plugin.c_str());
        track.fx.slots[0] = {uint8_t(EffectKind::Echo), false, {60, 0, 100, 60, 9, 0}};
        if (kind == EffectKind::Spring) track.fx.slots[1] = {uint8_t(kind), false, {250, 25, 100, 70, 60, 120}};
        else if (kind == EffectKind::Looper) track.fx.slots[0] = {uint8_t(kind), false, {74, 1, 0, 100, 0, 0}};
        else if (kind != EffectKind::Echo) {
            job.project->tempo = 1500;
            track.fx.slots[1] = {uint8_t(kind), false, {100, 75, 30, 100, 100, 100}};
        }
        auto& pattern = job.bank->at[0][0];
        pattern.length = bars * 16 * sixteenth_ticks;
        Step step;
        step.notes[0] = {69, 110};
        pattern.set_step(15, step);
        return job;
    };
    auto print = [&](unsigned bars, EffectKind kind) { return print_wav(printer, job_of(bars, kind)); };
    for (auto kind : {EffectKind::Echo, EffectKind::Spring, EffectKind::Room, EffectKind::Reverb,
                      EffectKind::Plate, EffectKind::Shimmer, EffectKind::Looper}) {
        const auto reference = print(4, kind);
        const auto ring = print(1, kind);
        const double pass = kind == EffectKind::Echo || kind == EffectKind::Spring || kind == EffectKind::Looper ? 2.0 : 1.6;
        const size_t after_pass = size_t(pass * dsp::sample_rate());
        CHECK(ring.frames > after_pass && ring.frames < reference.frames);
        const float expected_peak = kind == EffectKind::Echo || kind == EffectKind::Spring ? 0.4f : 0.05f;
        CHECK(*std::max_element(ring.left.begin() + after_pass, ring.left.end()) > expected_peak);
        CHECK(std::equal(ring.left.begin(), ring.left.end(), reference.left.begin()));
        CHECK(std::equal(ring.right.begin(), ring.right.end(), reference.right.begin()));
        auto quiet = [kind](float v) { return kind == EffectKind::Echo ? v == 0 : std::fabs(v) < 0.000316f; };
        CHECK(std::all_of(reference.left.begin() + ring.frames, reference.left.end(), quiet));
        CHECK(std::all_of(reference.right.begin() + ring.frames, reference.right.end(), quiet));
        if (kind == EffectKind::Shimmer) {
            setenv("MELODEE_TEST_SLOW_OPEN", "1", 1);
            const auto slow = print(1, kind);
            unsetenv("MELODEE_TEST_SLOW_OPEN");
            CHECK(ring.left == slow.left && ring.right == slow.right);
        }
    }
    // A loop that loses a little each time round is still sounding thirty seconds after the pass: it stops there, faded
    // out, and stands. (A steady sound, stopped after ten: the core's ring_long_tails(). A print an older build stopped
    // after ten, in the middle of it: print_again().)
    {
        PrintTable known;
        auto run = [&] {
            auto job = job_of(1, EffectKind::Looper);
            job.project->tracks[0].fx.slots[0].params = {30, 1, 100, 100, 0, 0}; // a short loop kept whole
            job.project_path = (fs::path(card) / "long.mldp").string();
            job.known = known;
            run_job(printer, std::move(job));
            PrintResult made;
            CHECK(printer.take(made) && made.error.empty());
            known.put(made.record);
            return made;
        };
        const auto file = fs::path(prints_folder((fs::path(card) / "long.mldp").string())) / run().record.file;
        SampleData whole;
        CHECK(read_wav(file.string(), whole).empty());
        const float rate = dsp::sample_rate();
        CHECK(std::abs(int64_t(whole.frames) - int64_t(32 * rate)) <= 2 && whole.left.back() == 0 && whole.right.back() == 0);
        CHECK(*std::max_element(whole.left.end() - size_t(rate), whole.left.end() - size_t(rate / 2)) > 0.01f);
        CHECK(!run().made); // unchanged
    }
}

// hdslaveOS: a Ring print of an older build, stopped ten seconds after the pass in the middle of its sound. Opening its
// project plays it as it is: the file and its record stay, whatever this build would make of them. It is made anew when
// the player freezes that clip again, and only when the new one can be made whole, in a file of its own: the old one
// stays for the project as it was saved.
static void print_again(const std::string& card, const std::string& plugin) {
    dsp::device_rate.store(44100);
    const float rate = 44100;
    struct Bench { // a Shell and its print engine, its ticks and its audio run from here
        std::unique_ptr<EngineHost> host = std::make_unique<EngineHost>();
        std::unique_ptr<PrintEngine> printer;
        std::unique_ptr<Shell> shell;
        std::array<int32_t, EngineHost::block * 2> audio {};
        explicit Bench(SampleLibrary* library) : printer(std::make_unique<PrintEngine>(library)), shell(std::make_unique<Shell>(*host)) {
            host->set_render_threads(0);
            printer->set_pager(&host->streams());
            shell->set_printer(printer.get());
            host->set_audio_format(44100, EngineHost::block);
            context().now = 1000;
        }
        Context& context() { return shell->context(); }
        void settle() { // until track 1 plays its prints
            auto& c = context();
            auto until = std::chrono::steady_clock::now() + patience;
            auto done = [&] { return !shell->ui().loading && c.frozen(0) && !c.freeze_pending(0) && !c.freeze_waiting && !printer->busy() && (host->frozen_tracks() & 1); };
            do {
                c.reload_tick();
                c.print_tick();
                host->render(audio.data(), EngineHost::block, 0.7f);
                ++c.now;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                if (printer->busy()) until = std::chrono::steady_clock::now() + patience; // half a minute of audio a clip, and a disk others write to
            } while (!done() && std::chrono::steady_clock::now() < until);
            if (!done()) std::fprintf(stderr, "print-again: loading %d frozen %d pending %d waiting %x busy %d playing %x\n%s\n", shell->ui().loading, c.frozen(0),
                                      c.freeze_pending(0), c.freeze_waiting, printer->busy(), host->frozen_tracks(), printer->status().c_str());
            CHECK(done());
        }
        void open(const Project& project, const PatternBank& bank, const std::string& path, const PrintTable& prints) { // as it is on the card
            const auto bytes = save_project(project, bank, nullptr, &prints);
            std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
            context().switch_to(project, bank, path, nullptr, &prints);
            settle();
        }
        void freeze_sheet() { // PRINT, its FREEZE over the clips as they are frozen
            context().open_print_sheet();
            shell->ui().print_sheet.tail = PrintTail::Ring;
            context().print_sheet_go(false);
            CHECK(shell->ui().print_sheet.printing);
            settle();
            CHECK(!shell->ui().print_sheet.printing);
        }
        void swept() { // until what nothing names is gone from the Prints folder
            for (int n = 0; n < 200 && (context().prints_sweep || printer->holding()); ++n) {
                context().print_tick();
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                if (!context().prints_sweep && !printer->busy()) std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
        }
        void seq_pad(unsigned clip) { // Seq held + Sample Record, a clip's pad, let go
            context().seq_print_start();
            CHECK(shell->ui().seq_print);
            context().seq_print_pad(clip);
            context().seq_print_end();
            if (context().freeze_waiting) settle();
        }
    };
    auto bytes_of = [](const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        CHECK(bool(in));
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    auto file_of = [](Bench& b, unsigned clip) {
        const auto* r = b.context().prints.find(0, clip);
        CHECK(r != nullptr);
        return fs::path(prints_folder(b.context().project_path)) / r->file;
    };
    auto whole = [&](Bench& b, unsigned clip) { // thirty seconds after the pass, faded out, and its record says so
        SampleData wav;
        CHECK(read_wav(file_of(b, clip).string(), wav).empty());
        return std::abs(int64_t(wav.frames) - int64_t(32 * rate)) <= 2 && wav.left.back() == 0 && b.context().prints.find(0, clip)->frames == wav.frames;
    };
    auto cut = [&](Bench& b, unsigned clip, bool between = false) { // the clip's print as the older build left it, its record too
        const auto file = file_of(b, clip);
        SampleData wav;
        CHECK(read_wav(file.string(), wav).empty() && whole(b, clip));
        const auto frames = uint32_t(12 * rate);
        CHECK(*std::max_element(wav.left.begin() + frames - 32, wav.left.begin() + frames) > 0.001f); // in the middle of its sound
        if (between) for (auto* side : {&wav.left, &wav.right}) std::fill(side->begin() + frames - 4410, side->begin() + frames, 0.0f); // or between two repeats of an echo
        std::vector<float> both(size_t(frames) * 2);
        for (uint32_t n = 0; n < frames; ++n) { both[2 * n] = wav.left[n]; both[2 * n + 1] = wav.right[n]; }
        const fs::path beside = file.string() + ".old"; // put in place, as the one there may be playing
        WavStream old;
        CHECK(old.open(beside.string(), unsigned(rate), 32, 4096, 2) && old.add(both.data(), frames) && old.close());
        fs::rename(beside, file);
        auto record = *b.context().prints.find(0, clip);
        record.frames = frames;
        record.made = 0; // (nor does its file say which it is)
        b.context().prints.put(record);
    };
    auto as_saved = [](Bench& b, const PrintTable& saved) { // which file it is, is known by now, and nothing else has changed
        auto record = *b.context().prints.find(0, 0);
        CHECK(record.made);
        record.made = 0;
        return record == *saved.find(0, 0);
    };
    auto song = [&](Project& project, PatternBank& bank) { // two clips of one note into a loop that fades slowly
        project.tempo = 1200;
        auto& track = project.tracks[0];
        track.fx.slots[0] = {uint8_t(EffectKind::Looper), false, {30, 1, 100, 100, 0, 0}};
        for (unsigned p = 0; p < 2; ++p) {
            auto& pattern = bank.at[0][p];
            pattern.length = 16 * sixteenth_ticks;
            Step step;
            step.notes[0] = {track.engine == EngineKind::Sampler ? uint8_t(sampler_first_note) : uint8_t(69), 110};
            pattern.set_step(15, step);
        }
    };
    auto project = std::make_unique<Project>();
    auto bank = std::make_unique<PatternBank>();
    load_sound(project->tracks[0], EngineKind::Plugin, 0);
    project->tracks[0].plugin = 0;
    std::snprintf(project->plugins[0].path, sizeof(PluginRef::path), "%s", plugin.c_str());
    song(*project, *bank);
    PrintTable first; // clip 1 frozen, not printed yet
    first.freeze[0].state = FreezeState::Frozen;
    first.freeze[0].tail = PrintTail::Ring;
    first.freeze[0].set(0, true);
    const std::string path = (fs::path(card) / "again.mldp").string();
    {
        Bench b(nullptr);
        auto& c = b.context();
        b.open(*project, *bank, path, first);
        CHECK(whole(b, 0) && c.dirty);
        cut(b, 0);
        const PrintTable saved = c.prints; // as an older build saved the project
        const auto file = file_of(b, 0);
        const auto old = bytes_of(file);
        // Opened: the print and its record as they were, and nothing to save.
        b.open(*project, *bank, path, saved);
        CHECK(bytes_of(file) == old && as_saved(b, saved) && !c.dirty);
        CHECK(b.printer->status().find("unchanged") != std::string::npos);
        // Another freeze of the track, a clip put in with Seq held: this one was left alone.
        b.seq_pad(1);
        CHECK(c.prints.freeze[0].plays(0) && c.prints.freeze[0].plays(1) && whole(b, 1) && bytes_of(file) == old);
        // Its plug-in gone from the card, or the new one not to be written: the old one plays on, and the log says why.
        fs::rename(plugin, plugin + ".away");
        b.freeze_sheet();
        CHECK(bytes_of(file) == old && as_saved(b, saved));
        CHECK(b.printer->status().find("kept=plug-in did not open") != std::string::npos);
        fs::rename(plugin + ".away", plugin);
        const auto next = file.parent_path() / print_file_name(0, 0, 2);
        {
            CardFault fault;
            fault.lost = true;
            b.freeze_sheet();
        }
        CHECK(!fs::exists(next) && !fs::exists(next.string() + ".part"));
        CHECK(bytes_of(file) == old && b.printer->status().find("kept=could not write") != std::string::npos);
        // Frozen again: made anew, whole, beside the old one.
        b.freeze_sheet();
        CHECK(whole(b, 0) && c.dirty && file_of(b, 0) == next && bytes_of(file) == old);
        const auto made = bytes_of(next);
        CHECK(made.compare(4096, old.size() - 4096, old, 4096) == 0); // up to where the old one stopped it is the same
        // The project closed unsaved: it plays what it was saved with, and the new one is gone from its folder.
        b.open(*project, *bank, path, saved);
        CHECK(file_of(b, 0) == file && bytes_of(file) == old && as_saved(b, saved) && !c.dirty);
        b.swept();
        CHECK(!fs::exists(next) && fs::exists(file));
        b.freeze_sheet();
        CHECK(whole(b, 0) && file_of(b, 0) == next && bytes_of(next) == made);
        // An older build put its new one over the file, and the project was closed unsaved: its record has the old length,
        // and it plays that much of it. The next freeze puts that right.
        const auto put = written_by_older(made);
        std::ofstream(file, std::ios::binary) << put;
        b.open(*project, *bank, path, saved);
        CHECK(bytes_of(file) == put && c.prints.find(0, 0)->frames == uint32_t(12 * rate) && !c.dirty);
        b.freeze_sheet();
        CHECK(whole(b, 0));
        // One made here is unchanged however often it is frozen again.
        struct stat before {}, after {};
        const auto stays = file_of(b, 0);
        CHECK(::stat(stays.c_str(), &before) == 0);
        b.freeze_sheet();
        CHECK(file_of(b, 0) == stays && ::stat(stays.c_str(), &after) == 0 && before.st_ino == after.st_ino);
        // Taken out and put in again with Seq held is frozen again too.
        b.seq_pad(1);
        CHECK(c.prints.freeze[0].plays(1));
        cut(b, 1);
        b.seq_pad(1);
        CHECK(!c.prints.freeze[0].plays(1) && !whole(b, 1));
        b.seq_pad(1);
        CHECK(c.prints.freeze[0].plays(1) && whole(b, 1));
        // Cut between two repeats of an echo, so that it ends on silence: an older build's all the same, and made anew.
        cut(b, 1, true);
        b.seq_pad(1);
        b.seq_pad(1);
        CHECK(c.prints.freeze[0].plays(1) && whole(b, 1));
    }
    // A kit whose sample is gone from the card: its print is all there is of its sound.
    const fs::path source = fs::path(card) / "Again.wav";
    SampleData kick;
    adopt(kick, std::vector<float>(2048, 0.25f), std::vector<float>(2048, 0.5f), 44100);
    CHECK(write_wav(source.string(), kick).empty());
    auto kit = std::make_unique<Project>();
    auto beats = std::make_unique<PatternBank>();
    load_sound(kit->tracks[0], EngineKind::Sampler, 0);
    kit->tracks[0].pads[0].sample = 0;
    kit->tracks[0].pads[0].play = PadPlay::OneShot;
    auto& ref = kit->samples.edit(0);
    std::snprintf(ref.path, sizeof(ref.path), "%s", source.c_str());
    ref.frames = kick.frames;
    song(*kit, *beats);
    const std::string kit_path = (fs::path(card) / "again kit.mldp").string();
    EngineHost samples_host;
    SampleLibrary there(samples_host), gone(samples_host); // the kit's sample read, and not
    HardwareMixer mixer;
    Platform platform;
    SystemServices services;
    ClockIo clock;
    CardShare share(services, card, card + "/mounts", card + "/gadget", card + "/saved");
    PowerButton power;
    JackDetect jacks;
    UsbAudioOutput usb;
    MidiPorts midi;
    Hardware hardware {mixer, platform, services, clock, share, power, jacks, usb, midi};
    there.service(hardware);
    CHECK(there.load(0, source.string(), false));
    for (const auto until = std::chrono::steady_clock::now() + patience; there.loads_waiting() && std::chrono::steady_clock::now() < until;) {
        there.service(hardware);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(!there.loads_waiting());
    PrintTable kept;
    std::string old;
    {
        Bench b(&there);
        b.open(*kit, *beats, kit_path, first);
        cut(b, 0);
        kept = b.context().prints;
        old = bytes_of(file_of(b, 0));
    }
    {
        Bench b(&gone);
        b.open(*kit, *beats, kit_path, kept);
        CHECK(bytes_of(file_of(b, 0)) == old && as_saved(b, kept) && !b.context().dirty);
        b.freeze_sheet();
        CHECK(bytes_of(file_of(b, 0)) == old && as_saved(b, kept));
        CHECK(b.printer->status().find("kept=a sample is not loaded") != std::string::npos);
    }
    {
        Bench b(&there);
        b.open(*kit, *beats, kit_path, kept);
        CHECK(bytes_of(file_of(b, 0)) == old);
        b.freeze_sheet();
        CHECK(whole(b, 0));
    }
    std::printf("print-again ok\n");
}

// hdslaveOS: once a clip has a whole print, only the player freezing it again, with all it needs loaded, changes that. The
// whole shell with its card, a kit (or the fixture's plug-in) frozen, saved and opened again.
static void prints_kept(const std::string& top, const std::string& plugin, const std::string& part) {
    dsp::device_rate.store(44100);
    const std::string card = top + "/CARD", projects = card + "/Melodee/Projects", file = projects + "/K.mldp";
    const fs::path prints = projects + "/K Prints", sample = card + "/Samples/Long.wav";
    fs::create_directories(projects);
    setenv("MELODEE_SAMPLES", card.c_str(), 1);
    setenv("MELODEE_PROJECTS", projects.c_str(), 1);
    setenv("MELODEE_INTERNAL", (top + "/internal").c_str(), 1);
    setenv("MELODEE_INTERNAL_PROJECTS", (top + "/internal-projects").c_str(), 1);
    HardwareMixer mixer;
    Platform platform;
    SystemServices services;
    ClockIo clock;
    CardShare share(services, card, top + "/mounts", top + "/gadget", top + "/saved");
    PowerButton power;
    JackDetect jacks;
    UsbAudioOutput usb;
    MidiPorts midi;
    Hardware hw {mixer, platform, services, clock, share, power, jacks, usb, midi};
    struct House {
        Hardware& hw;
        std::unique_ptr<EngineHost> host = std::make_unique<EngineHost>();
        std::unique_ptr<PluginRack> rack;
        std::unique_ptr<SampleLibrary> library;
        std::unique_ptr<ProjectStore> store = std::make_unique<ProjectStore>();
        std::unique_ptr<PrintEngine> printer;
        std::unique_ptr<Shell> shell;
        SurfaceLights lights;
        std::array<int32_t, EngineHost::block * 2> audio {}, input {};
        double tone = 0; // what comes in: its level, 64 frames a period
        uint32_t now = 1000;
        std::thread server; // the card's work on a thread of its own, as in the app: serve()
        std::atomic<bool> serving {false};
        House(Hardware& hardware, const std::string& card) : hw(hardware) {
            host->set_render_threads(0);
            host->set_audio_format(44100, EngineHost::block);
            rack = std::make_unique<PluginRack>(*host);
            library = std::make_unique<SampleLibrary>(*host);
            printer = std::make_unique<PrintEngine>(library.get());
            printer->set_pager(&host->streams());
            shell = std::make_unique<Shell>(*host);
            shell->load_engine();
            shell->set_library(library.get());
            shell->set_store(store.get());
            shell->set_printer(printer.get());
            rack->set_card(card);
            shell->set_plugins(rack.get());
            until("the store", [&] { ProjectStore::View v; store->view(v); return v.settings_read && library->card() == card; });
            shell->ui().settings.autosave = false;
            shell->ui().settings.find_moved = Settings::FindOff;
        }
        ~House() {
            serve(false);
            shell->set_plugins(nullptr);
            shell->set_printer(nullptr);
            shell->set_store(nullptr);
            shell->set_library(nullptr);
        }
        Context& c() { return shell->context(); }
        void serve(bool on) {
            serving = on;
            if (server.joinable()) server.join();
            if (!on) return;
            server = std::thread([this] {
                CardFault::card() = int(::syscall(SYS_gettid));
                for (; serving; std::this_thread::sleep_for(std::chrono::microseconds(500))) { library->service(hw); store->service(hw); }
            });
        }
        void pass() {
            if (!serving) { library->service(hw); store->service(hw); }
            shell->lights(lights, now += 5);
            for (unsigned f = 0; f < EngineHost::block; ++f)
                input[2 * f] = input[2 * f + 1] = int32_t(tone * 2147483647.0 * std::sin(6.283185307 * f / 64));
            for (int n = 0; n < 2; ++n) host->render(audio.data(), EngineHost::block, 0.7f, tone != 0 ? input.data() : nullptr);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        void until(const char* what, const std::function<bool()>& done) {
            const auto end = std::chrono::steady_clock::now() + patience;
            while (!done()) {
                if (std::chrono::steady_clock::now() > end) throw std::runtime_error(std::string("not within the time: ") + what + " notice '" + shell->ui().notice + "' " + printer->status());
                pass();
            }
        }
        void rest() { // nothing asked of the printer or the card any more
            until("rest", [&] {
                for (unsigned t = 0; t < track_count; ++t) if (c().freeze_pending(t)) return false;
                return !printer->busy() && !c().freeze_waiting && !c().file_save_out();
            });
            for (int n = 0; n < 60; ++n) pass(); // and its sweep
        }
        void open(const std::string& path) {
            c().project_path.clear(); // so one opened again is told apart
            store->load(path);
            until("opened", [&] { return c().project_path == path && !shell->ui().loading && c().samples_to_load >= sample_slots && !library->loads_waiting(); });
            rest();
        }
        void ask_freeze(PrintTail tail = PrintTail::Loop, bool deep = false, unsigned track = 0) {
            Context::PrintAsk ask;
            ask.track = uint8_t(track);
            ask.mode = Context::PrintAsk::Freeze; ask.all = true; ask.tail = tail; ask.deep = deep;
            CHECK(c().freeze(ask));
        }
        void freeze(PrintTail tail = PrintTail::Loop, bool deep = false, unsigned track = 0) {
            ask_freeze(tail, deep, track);
            rest();
        }
        void unfreeze(unsigned track = 0) {
            c().unfreeze(track);
            until("live", [&] { return !c().frozen(track) && !host->active_freeze_serial(track); });
        }
        void swing(uint8_t v) { c().project.swing = v; c().send({Command::Type::Swing, 0, 0, 0, int16_t(v)}); c().dirty = true; }
        void velocity(uint8_t v) { c().edit_pattern(0, 0, "Edit", [&] { c().patterns.at[0][0].events.front().velocity = v; c().sync_pattern(0, 0); }); }
        void save() {
            c().save_project();
            until("saved", [&] { return !c().file_save_out(); });
            rest();
        }
        bool plays(unsigned track = 0) { return c().frozen(track) && host->active_freeze_serial(track); }
        std::string notice() { return shell->ui().notice; }
    };
    auto bytes_of = [](const fs::path& path) {
        std::ifstream in(path, std::ios::binary);
        CHECK(bool(in));
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    auto bytes_in = [&](const fs::path& path) { const auto text = bytes_of(path); return std::vector<uint8_t>(text.begin(), text.end()); };
    auto print_of = [&](House& h, unsigned track = 0) { // what the project's own print of the track's first clip holds
        const auto* r = h.c().prints.find(track, 0);
        CHECK(r != nullptr);
        return bytes_of(prints / r->file);
    };
    auto listed = [&] {
        std::vector<std::string> out;
        for (const auto& e : fs::directory_iterator(prints)) out.push_back(e.path().filename().string());
        std::sort(out.begin(), out.end());
        return out;
    };
    unsigned clips = 1, tracks = 1; // each track's note softer than the last one's
    bool reversed = false; // its one shot, with Warp
    bool swung = false;    // a second note, on an off sixteenth
    auto song = [&](bool kit) { // one note a bar, on track 1
        auto p = std::make_unique<Project>();
        auto b = std::make_unique<PatternBank>();
        p->tempo = 1200;
        auto& track = p->tracks[0];
        if (kit) {
            SampleData d;
            std::vector<float> x(22050);
            for (size_t i = 0; i < x.size(); ++i) x[i] = 0.5f * std::sin(6.2831853f * 220 * float(i) / 44100) * (1 - float(i) / 22050);
            adopt(d, std::vector<float>(x), std::vector<float>(x), 44100);
            fs::create_directories(sample.parent_path());
            CHECK(write_wav(sample.string(), d).empty());
            auto& ref = p->samples.edit(0);
            std::snprintf(ref.path, sizeof(ref.path), "%s", sample.c_str());
            std::snprintf(ref.name, sizeof(ref.name), "Long");
            ref.frames = uint32_t(x.size());
            load_sound(track, EngineKind::Sampler, 0);
            track.pads[0].sample = 0; track.pads[0].end = 22050; track.pads[0].play = PadPlay::OneShot;
            if (reversed) { track.pads[0].reverse = true; track.pads[0].warp = 150; }
        } else {
            load_sound(track, EngineKind::Plugin, 0);
            track.plugin = 0;
            std::snprintf(p->plugins[0].path, sizeof(PluginRef::path), "%s", plugin.c_str());
        }
        Event e;
        e.tick = 0; e.key = kit ? sampler_first_note : 57; e.velocity = 110; e.length = note_ticks(sixteenth_ticks * 2);
        for (unsigned n = 0; n < clips; ++n, ++e.velocity) {
            b->at[0][n].length = 16 * sixteenth_ticks;
            CHECK(b->at[0][n].add(e));
            if (swung) { auto off = e; off.tick = 13 * sixteenth_ticks; CHECK(b->at[0][n].add(off)); }
        }
        for (unsigned t = 1; t < tracks; ++t) {
            p->tracks[t] = track;
            b->at[t] = b->at[0];
            for (unsigned n = 0; n < clips; ++n) b->at[t][n].events.front().velocity = uint8_t(110 - 25 * t);
        }
        const auto bytes = save_project(*p, *b);
        std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    };
    auto made = [&](bool kit, PrintTail tail = PrintTail::Loop, bool deep = false) { // frozen and saved once: what its print holds
        song(kit);
        House h(hw, card);
        h.open(file);
        h.freeze(tail, deep);
        CHECK(h.plays());
        h.save();
        CHECK(!h.c().dirty);
        return print_of(h);
    };
    auto write_file = [](const fs::path& path, const std::string& bytes) { std::ofstream(path, std::ios::binary) << bytes; };
    auto wav = [&](float level, unsigned frames) { // a take of that level
        SampleData d;
        adopt(d, std::vector<float>(frames, level), std::vector<float>(frames, level), 44100);
        CHECK(write_wav(top + "/take.wav", d).empty());
        return bytes_of(top + "/take.wav");
    };
    auto with_takes = [&](unsigned frames) { // the song, frozen, with four takes on track 5
        clips = 2;
        song(true);
        House h(hw, card);
        h.open(file);
        h.freeze();
        fs::create_directories(projects + "/K Audio");
        for (unsigned take = 1; take <= 4; ++take) write_file(projects + "/K Audio/" + audio_take_name(take), wav(0.1f * float(take), frames));
        load_sound(h.c().project.tracks[4], EngineKind::Audio, 0);
        for (unsigned n = 0; n < 4; ++n) {
            auto& r = h.c().patterns.at[4][n].audio;
            r.take = uint16_t(n + 1);
            r.frames = r.take_frames = frames;
            r.tempo = 1200;
        }
        h.save();
    };
    auto begin_take = [&](House& h, unsigned clip) { // recording onto track 5, until end_take()
        auto& c = h.c();
        c.ui.track = 4;
        c.project.tracks[4].pattern = uint8_t(clip);
        h.host->send({Command::Type::Pattern, 4, 0, 0, int16_t(clip)});
        h.pass();
        CHECK(c.record_audio(4));
        h.tone = 0.5;
        h.host->send({Command::Type::Play});
        h.until("a take", [&] { return h.host->audio_take().running(); });
        for (int n = 0; n < 40; ++n) h.pass();
    };
    auto end_take = [&](House& h) {
        h.c().end_audio(true);
        h.until("the take written", [&] { return !h.c().take_on_its_way(); });
        h.tone = 0;
        h.host->send({Command::Type::Stop});
        for (int n = 0; n < 4; ++n) h.pass();
    };
    auto away = [&](bool gone) { // every copy of the sample from the card, or back
        const fs::path keep = fs::path(top) / "keep", copy = projects + "/K Samples";
        for (const auto& [at, name] : {std::pair<fs::path, const char*> {card + "/Samples", "a"}, {copy, "b"}, {projects + "/L Samples", "c"}}) {
            if (gone && fs::exists(at)) { fs::create_directories(keep); fs::rename(at, keep / name); }
            if (!gone && fs::exists(keep / name)) { fs::remove_all(at); fs::rename(keep / name, at); }
        }
    };

    if (part == "sample") { // the save copied the sample, so its print is of another path; then the sample is lost
        const auto print = made(true, PrintTail::Ring);
        const auto saved = bytes_of(file);
        away(true);
        {
            House h(hw, card);
            h.shell->ui().settings.autosave = true;
            h.open(file);
            CHECK(h.plays() && print_of(h) == print && !h.c().dirty);
            for (int n = 0; n < 1500; ++n) h.pass();
            CHECK(bytes_of(file) == saved && print_of(h) == print && listed().size() == 1);
            // The player freezes it again, changed: refused, as it would be without that sound, and it says so.
            h.shell->ui().settings.autosave = false;
            h.unfreeze();
            h.velocity(40);
            h.freeze(PrintTail::Ring);
            CHECK(!h.plays() && h.notice() == "T1 sample missing" && print_of(h) == print && listed().size() == 1);
        }
        away(false);
        {
            House h(hw, card);
            h.open(file);
            CHECK(h.plays() && print_of(h) == print && !h.c().dirty);
            h.unfreeze();
            h.freeze(PrintTail::Ring); // unchanged: its print still fits
            CHECK(h.plays() && print_of(h) == print && listed().size() == 1);
        }
        // Never frozen, and its sample gone: refused, or it would stay silent once the sample is back.
        song(true);
        fs::remove_all(prints);
        away(true);
        {
            House h(hw, card);
            h.open(file);
            h.freeze(PrintTail::Ring);
            CHECK(!h.plays() && !h.c().frozen(0) && h.notice() == "T1 sample missing" && (!fs::exists(prints) || listed().empty()));
        }
        away(false);
        CHECK(made(true, PrintTail::Ring) == print);
        // Its print gone too: nothing plays, yet the player froze it: it is tried again when the project is opened next.
        fs::remove_all(prints);
        away(true);
        {
            House h(hw, card);
            h.open(file);
            CHECK(!h.plays() && h.c().frozen(0) && !h.c().dirty && h.notice() == "T1 sample missing");
        }
        away(false);
        {
            House h(hw, card);
            h.open(file);
            CHECK(h.plays() && print_of(h) == print);
        }
    } else if (part == "unmarked") { // an older build's print, whatever it left out of it: it plays until the player's first freeze
        for (const char* left_out : {"the start", "the sample", "nothing"}) { // of a reversed one shot with Warp; all of it
            reversed = !std::strcmp(left_out, "the start");
            const auto print = made(true);
            std::string old = written_by_older(print);
            const size_t sound = 88200 * 2 * sizeof(float), sixteenth = 5512 * 2 * sizeof(float); // two seconds of two channels
            CHECK(old.size() > sound && std::any_of(old.end() - long(sound), old.end() - long(sound - sixteenth), [](char x) { return x != 0; }));
            if (std::strcmp(left_out, "nothing")) std::fill_n(old.end() - long(sound), reversed ? sixteenth : sound, '\0');
            write_file(prints / "Track 1 A1.wav", old);
            write_file(file, saved_by_older(bytes_of(file)));
            House h(hw, card);
            h.open(file);
            CHECK(h.plays() && print_of(h) == old && !h.c().dirty && listed().size() == 1);
            {
                CardFault fault; // which file it is, is asked at each opening
                fault.counted = (prints / "Track 1 A1.wav").string();
                h.open(file);
                std::printf("reads of an older build's print: %u\n", fault.reads());
                CHECK(fault.reads() && fault.reads() < 32);
            }
            h.save();
            h.open(file);
            CHECK(h.plays() && print_of(h) == old && !h.c().dirty && listed().size() == 1);
            away(true);
            {
                House without(hw, card); // not then
                without.open(file);
                CHECK(without.plays());
                without.freeze();
                CHECK(without.plays() && print_of(without) == old && listed().size() == 1);
            }
            away(false);
            h.open(file);
            for (int again = 0; again < 2; ++again) { // once
                h.unfreeze();
                h.freeze();
                CHECK(h.plays() && print_of(h) == print && h.c().prints.find(0, 0)->file == "Track 1 A1 2.wav");
            }
            fs::remove_all(prints);
        }
    } else if (part == "plugin") { // and with its plug-in gone from the card
        const auto print = made(false);
        fs::rename(plugin, plugin + ".away");
        House h(hw, card);
        h.open(file);
        CHECK(h.plays() && print_of(h) == print && !h.c().dirty);
        h.unfreeze();
        h.velocity(40);
        h.freeze();
        CHECK(!h.plays() && h.notice() == "T1 plug-in missing" && print_of(h) == print);
        fs::rename(plugin + ".away", plugin);
    } else if (part == "deep") { // deep frozen, its plug-in and its print gone: it stays so in the project, and is unfrozen at once
        const auto print = made(false, PrintTail::Loop, true);
        fs::rename(plugin, plugin + ".away");
        fs::rename(prints, fs::path(top) / "prints");
        {
            House h(hw, card);
            h.open(file);
            CHECK(!h.plays() && h.c().deep(0) && !h.c().dirty && h.notice().find("lug-in missing") != std::string::npos && !(h.c().plugins_asleep() & 1));
            h.unfreeze();
            CHECK(!h.c().thawing && !h.c().freeze_live && h.c().dirty);
        }
        fs::rename(plugin + ".away", plugin);
        House h(hw, card);
        h.open(file); // the plug-in back: printed again
        CHECK(h.plays() && h.c().deep(0) && print_of(h) == print && (h.c().plugins_asleep() & 1));
    } else if (part == "partial") { // one of two prints gone, and the sample: the other plays, and the freeze stays as it is
        clips = 2;
        const auto print = made(true);
        fs::remove(prints / "Track 1 A2.wav");
        away(true);
        {
            House h(hw, card);
            h.open(file);
            CHECK(h.plays() && print_of(h) == print && h.c().prints.freeze[0].plays(1) && !h.c().dirty && h.notice() == "1 print missing");
        }
        away(false);
        House h(hw, card);
        h.open(file);
        CHECK(h.plays() && fs::exists(prints / "Track 1 A2.wav") && h.notice() != "1 print missing");
    } else if (part == "takes") { // unfrozen, changed, frozen, and closed unsaved: the project as it was saved plays its own print
        const auto print = made(true);
        std::string other;
        {
            House h(hw, card);
            h.open(file);
            h.unfreeze();
            h.velocity(40);
            h.freeze();
            other = print_of(h);
            CHECK(h.plays() && h.c().dirty && other != print);
        }
        // Beside it: what a print cut short left there, and files of the player's own.
        const std::vector<std::string> own {"Notes.txt", "Track 1 A1 mine.wav", "Track 1 A1 mine.wav.part", "Track 1 A1.wav.bak"};
        for (const auto& name : own) std::ofstream(prints / name) << "own";
        write_file(prints / "Track 1 A1.wav.part", print.substr(0, 9000));
        write_file(prints / "Track 3 B12.wav.part", print.substr(0, 4096));
        {
            House h(hw, card);
            h.open(file);
            CHECK(h.plays() && h.c().patterns.at[0][0].events.front().velocity == 110 && print_of(h) == print && !h.c().dirty);
            auto left = own;
            left.push_back("Track 1 A1.wav");
            std::sort(left.begin(), left.end());
            CHECK(listed() == left); // the discarded one is gone, and what was cut short
            // Changed and saved: now the new one is the project's, and the last goes, but only once it is saved.
            h.unfreeze();
            h.velocity(40);
            h.freeze();
            CHECK(print_of(h) == other && fs::exists(prints / "Track 1 A1.wav"));
            h.save();
            CHECK(print_of(h) == other && listed().size() == own.size() + 1);
        }
        House h(hw, card);
        h.open(file);
        CHECK(h.plays() && h.c().patterns.at[0][0].events.front().velocity == 40 && print_of(h) == other);
    } else if (part == "held") { // a freeze that fails on the way leaves the one that plays its prints, and its record
        const auto print = made(true);
        House h(hw, card);
        h.open(file);
        const auto record = *h.c().prints.find(0, 0);
        h.c().play();
        for (int n = 0; n < 4; ++n) h.pass();
        CHECK(h.host->playing());
        Context::PrintAsk ask; // another tail, so its print is made anew: it takes over at the next bar
        ask.mode = Context::PrintAsk::Freeze; ask.all = true; ask.tail = PrintTail::Ring;
        CHECK(h.c().freeze(ask));
        const auto end = std::chrono::steady_clock::now() + patience;
        while ((h.printer->busy() || h.c().freeze_waiting) && std::chrono::steady_clock::now() < end) { // printed, its bar not reached
            h.library->service(hw);
            h.shell->lights(h.lights, h.now += 1);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        h.shell->lights(h.lights, h.now += 1);
        CHECK(h.c().freeze_pending(0) && *h.c().prints.find(0, 0) == record);
        h.until("taken over", [&] { return !h.c().freeze_pending(0); });
        CHECK(h.c().prints.find(0, 0)->tail == PrintTail::Ring && print_of(h) != print);
    } else if (part == "export") { // an export takes its prints Post FX and as a loop: a frozen clip keeps its own
        const auto print = made(false, PrintTail::Ring);
        House h(hw, card);
        h.open(file);
        for (int n = 0; n < 2; ++n) {
            h.c().export_project("Out", true);
            h.until("exported", [&] { return !h.c().export_waiting && !h.store->exporting(); });
            h.rest();
            CHECK(h.plays() && h.c().prints.find(0, 0)->tail == PrintTail::Ring && print_of(h) == print);
        }
        h.save();
        CHECK(print_of(h) == print);
    } else if (part == "rate") { // another device rate: printed for it, and the first is there when the rate comes back
        const auto print = made(true);
        House h(hw, card);
        h.open(file);
        auto to = [&](unsigned rate) {
            h.host->set_audio_format(rate, EngineHost::block);
            CHECK(h.c().reformat());
            for (int n = 0; n < 20; ++n) h.pass();
            h.until("frozen again", [&] { return h.plays() && !h.c().freeze_restoring; });
            h.rest();
        };
        to(48000);
        CHECK(h.c().prints.find(0, 0)->rate == 48000 && listed().size() == 2);
        h.save();
        away(true); // and nothing can be printed any more
        to(44100);
        CHECK(h.c().prints.find(0, 0)->rate == 44100 && print_of(h) == print);
        h.save();
        h.open(file);
        CHECK(h.plays() && print_of(h) == print && listed().size() == 2);
        dsp::device_rate.store(44100);
    } else if (part == "tracks") { // its sample gone: moved, its prints go along; copied over and taken back, they are back
        const auto print = made(true);
        away(true);
        House h(hw, card);
        h.open(file);
        CHECK(h.plays() && print_of(h) == print);
        move_track(h.c(), 0, 4);
        h.rest();
        CHECK(h.plays(4) && print_of(h, 4) == print && !h.c().frozen(0));
        h.save();
        h.open(file);
        CHECK(h.plays(4) && print_of(h, 4) == print);
        h.c().undo(); // nothing: another opening
        move_track(h.c(), 4, 0);
        h.rest();
        CHECK(h.plays() && print_of(h) == print);
        h.c().undo(); // and with an undo and a redo
        h.rest();
        CHECK(h.plays(4) && print_of(h, 4) == print);
        h.c().redo();
        h.rest();
        CHECK(h.plays() && print_of(h) == print);
        h.c().project.tracks[1] = h.c().project.tracks[0]; // another kit, its note softer
        h.c().patterns.at[1] = h.c().patterns.at[0];
        h.c().patterns.at[1][0].events.front().velocity = 30;
        copy_track(h.c(), 1, 0);
        h.rest();
        CHECK(!h.plays() && h.notice() == "T1 sample missing"); // the copy is another sound, not to be printed
        h.c().undo();
        h.rest();
        CHECK(h.plays() && h.c().patterns.at[0][0].events.front().velocity == 110 && print_of(h) == print);
        h.c().redo();
        h.rest();
        CHECK(!h.plays() && h.c().patterns.at[0][0].events.front().velocity == 30);
        h.c().undo();
        h.rest();
        h.save();
        away(false);
        h.open(file);
        CHECK(h.plays() && print_of(h) == print);
        h.c().project.tracks[1] = h.c().project.tracks[0];
        h.c().patterns.at[1] = h.c().patterns.at[0];
        h.c().patterns.at[1][0].events.front().velocity = 30;
        copy_track(h.c(), 1, 0);
        h.rest();
        CHECK(h.plays() && print_of(h) != print); // with its sample there, printed
    } else if (part == "moved") { // a print kept is not one that is right: the player's next freeze prints what has changed
        swung = true;
        const auto print = sound_of(made(true));
        for (const bool missing : {false, true}) { // kept as its track moves, or as its project opens without the sample
            made(true);
            unsigned at = 0;
            House h(hw, card);
            h.open(file);
            h.swing(62);
            if (missing) {
                h.save();
                away(true);
                h.open(file);
                CHECK(h.plays() && sound_of(print_of(h)) == print);
                h.save();
                away(false);
                h.open(file);
            } else {
                move_track(h.c(), 0, 1);
                h.rest();
                at = 1;
            }
            CHECK(h.plays(at) && sound_of(print_of(h, at)) == print);
            h.freeze(PrintTail::Loop, false, at);
            const auto late = sound_of(print_of(h, at));
            CHECK(h.plays(at) && late != print && late.size() == print.size());
            const auto name = h.c().prints.find(at, 0)->file;
            h.unfreeze(at);
            h.freeze(PrintTail::Loop, false, at);
            CHECK(h.c().prints.find(at, 0)->file == name); // unchanged since: not printed again
            h.c().set_tempo(900);
            h.save();
            h.open(file);
            if (!missing) { move_track(h.c(), at, 2); h.rest(); at = 2; }
            CHECK(h.plays(at) && sound_of(print_of(h, at)) == late);
            h.freeze(PrintTail::Loop, false, at);
            CHECK(h.plays(at) && sound_of(print_of(h, at)).size() > late.size());
        }
    } else if (part == "older") { // tracks moved here, then an older build: it writes each clip's print as that clip's first take
        tracks = 2;
        for (const bool old_prints : {false, true}) // made by this build, or by an older one before
            for (const bool missing : {false, true}) {
                made(true); // track 1's
                std::string first, second;
                {
                    House h(hw, card);
                    h.open(file);
                    h.freeze(PrintTail::Loop, false, 1);
                    first = sound_of(print_of(h, 0));
                    second = sound_of(print_of(h, 1));
                    CHECK(first != second);
                    h.save();
                }
                if (old_prints) {
                    write_file(file, saved_by_older(bytes_of(file)));
                    for (const auto& name : listed()) write_file(prints / name, written_by_older(bytes_of(prints / name)));
                }
                std::string wav;
                {
                    House h(hw, card);
                    h.open(file);
                    CHECK(h.plays(0) && h.plays(1));
                    move_track(h.c(), 0, 2);
                    move_track(h.c(), 1, 0);
                    h.rest();
                    h.save();
                    wav = print_of(h, 0);
                    CHECK(sound_of(print_of(h, 2)) == first && sound_of(wav) == second);
                }
                // The older build opens it, prints both clips, and is left without a save.
                write_file(prints / "Track 1 A1.wav", written_by_older(wav));
                write_file(prints / "Track 3 A1.wav", written_by_older(wav)); // (whatever it holds)
                if (missing) {
                    away(true);
                    House h(hw, card);
                    h.open(file);
                    CHECK(h.plays(0) && sound_of(print_of(h, 0)) == second);
                    CHECK(h.c().frozen(2) && !h.plays(2) && !h.c().dirty); // not another clip's sound
                    away(false);
                }
                House h(hw, card);
                h.open(file);
                CHECK(h.plays(0) && sound_of(print_of(h, 0)) == second);
                CHECK(h.plays(2) && sound_of(print_of(h, 2)) == first);
                CHECK(sound_of(bytes_of(prints / "Track 1 A1.wav")) == second && sound_of(bytes_of(prints / "Track 3 A1.wav")) == second);
                // And saved by it: its own prints are the project's, and stay.
                h.save();
                for (unsigned t : {0u, 2u}) write_file(prints / print_file_name(t, 0), written_by_older(print_of(h, t)));
                auto p = std::make_unique<Project>();
                auto b = std::make_unique<PatternBank>();
                PrintTable table;
                const auto now = bytes_of(file);
                CHECK(load_project(std::vector<uint8_t>(now.begin(), now.end()), *p, *b, nullptr, nullptr, &table).empty());
                for (auto& r : table.records) r.file = print_file_name(r.track, r.pattern);
                const auto then = save_project(*p, *b, nullptr, &table);
                write_file(file, saved_by_older(std::string(then.begin(), then.end())));
                const auto files = listed();
                h.open(file);
                CHECK(h.plays(0) && h.plays(2) && !h.c().dirty && sound_of(print_of(h, 0)) == second && sound_of(print_of(h, 2)) == first);
                for (unsigned t : {0u, 2u}) CHECK(h.c().prints.find(t, 0)->file == print_file_name(t, 0) && std::find(files.begin(), files.end(), print_file_name(t, 0)) != files.end());
                fs::remove_all(prints);
            }
    } else if (part == "carried") { // a track moved here, then its project saved by an older build, which cannot print it: its only print
        for (const bool sound : {true, false}) { // a build that kept a print's sound, or an older one still
            const auto print = made(false, PrintTail::Loop, true);
            fs::rename(plugin, plugin + ".away");
            {
                House h(hw, card);
                h.open(file);
                move_track(h.c(), 0, 2);
                h.rest();
                CHECK(h.plays(2) && print_of(h, 2) == print);
                h.save();
            }
            write_file(file, saved_by_older(bytes_of(file), sound));
            for (int again = 0; again < 2; ++again) {
                House h(hw, card);
                h.open(file);
                CHECK(h.plays(2) && h.c().deep(2) && print_of(h, 2) == print && !h.c().dirty);
                h.save();
                CHECK(listed().size() == 1);
            }
            fs::rename(plugin + ".away", plugin);
            fs::remove_all(prints);
        }
        // The other way round: such a project's file put back by hand, beside a later print that goes by the name it gives.
        const auto print = made(true);
        const auto saved = saved_by_older(bytes_of(file));
        std::string later;
        {
            House h(hw, card);
            h.open(file);
            h.unfreeze();
            h.velocity(40);
            h.freeze();
            later = print_of(h);
            CHECK(sound_of(later) != sound_of(print));
        }
        write_file(prints / "Track 1 A1.wav", later);
        write_file(file, saved);
        away(true);
        {
            House h(hw, card);
            h.open(file);
            CHECK(!h.plays() && h.c().frozen(0) && !h.c().dirty);
        }
        away(false);
        {
            House h(hw, card);
            h.open(file);
            CHECK(h.plays() && sound_of(print_of(h)) == sound_of(print));
        }
        // Its own print written there by the older build: that is the clip's of that name, also once the track is moved there.
        for (const bool sound : {true, false}) {
            fs::remove_all(prints);
            made(true);
            {
                House h(hw, card);
                h.open(file);
                move_track(h.c(), 0, 2);
                h.rest();
                h.save();
            }
            write_file(file, saved_by_older(bytes_of(file), sound));
            write_file(prints / "Track 1 A1.wav", written_by_older(later));
            away(true);
            {
                House h(hw, card);
                h.open(file);
                CHECK(!h.plays(2) && h.c().frozen(2));
                move_track(h.c(), 2, 0);
                h.rest();
                CHECK(!h.plays() && h.c().frozen(0));
            }
            away(false);
        }
    } else if (part == "named") { // a new print goes by no name that anything gives, though its file is gone from the card
        made(true);
        House h(hw, card);
        h.open(file);
        fs::remove(prints / "Track 1 A1.wav");
        for (unsigned take : {2u, 3u}) { // the project's own record names it, then only the project as it was saved
            h.unfreeze();
            h.velocity(uint8_t(30 + 10 * take));
            h.freeze();
            CHECK(h.plays() && h.c().prints.find(0, 0)->file == print_file_name(0, 0, take));
        }
    } else if (part == "late") { // another track's content put in the place of one whose new print is ready, but not heard of yet
        tracks = 3;
        made(true);
        std::string first, other;
        {
            House h(hw, card);
            h.open(file);
            for (unsigned t : {1u, 2u}) h.freeze(PrintTail::Loop, false, t);
            first = sound_of(print_of(h, 1));
            other = sound_of(print_of(h, 2));
            CHECK(first != other);
            h.unfreeze(2);
            h.save();
        }
        for (const bool freeze : {true, false}) { // frozen again, or only printed (melodee-print, an export)
            House h(hw, card);
            h.open(file);
            Context::PrintAsk ask;
            ask.track = 1; ask.all = true; ask.tail = PrintTail::Cut;
            if (freeze) h.ask_freeze(PrintTail::Ring, false, 1);
            else h.c().print(ask);
            h.until("a job", [&] { return !h.c().freeze_waiting; });
            const auto end = std::chrono::steady_clock::now() + patience;
            while (h.printer->busy() && std::chrono::steady_clock::now() < end) {
                h.library->service(hw);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CHECK(!h.printer->busy() && h.plays(1) && sound_of(print_of(h, 1)) == first);
            for (unsigned t : {0u, 1u}) copy_track(h.c(), 2, t); // track 1's is printed first, and track 2's looked at after
            h.rest();
            for (unsigned t : {0u, 1u}) CHECK(h.plays(t) && sound_of(print_of(h, t)) == other);
        }
    } else if (part == "folder") { // the Prints folder damaged: it is read as far as it goes, and nothing in it is removed
        const auto print = made(true);
        write_file(prints / "Track 2 A1.wav", print); // named by nothing
        {
            CardFault fault;
            fault.folder = prints.string();
            House h(hw, card);
            h.open(file);
            CHECK(fault.hits() && h.plays() && print_of(h) == print);
            h.unfreeze();
            h.velocity(40);
            h.freeze();
            h.save();
            CHECK(h.plays() && print_of(h) != print);
        }
        CHECK(listed().size() == 3);
        House h(hw, card);
        h.open(file);
        CHECK(h.plays() && listed().size() == 1); // whole again
        // So with a project's takes, which cannot be made again: a new one goes over none, and none goes.
        const fs::path takes = projects + "/K Audio";
        fs::create_directories(takes);
        for (unsigned take : {1u, 2u, 3u}) {
            write_file(takes / audio_take_name(take), "a take");
            fs::last_write_time(takes / audio_take_name(take), fs::last_write_time(file) - std::chrono::hours(1)); // the project was saved since
        }
        write_file(takes / (audio_take_name(4) + ".part"), "one being written");
        {
            CardFault fault;
            fault.folder = takes.string();
            CHECK(AudioTracks::next_take(takes.string(), 1) == 5 && AudioTracks::prune(takes.string(), {2}) == 0 && fault.hits() == 2);
        }
        CHECK(fs::exists(takes / audio_take_name(1)) && AudioTracks::next_take(takes.string(), 1) == 5 && AudioTracks::prune(takes.string(), {2}) == 2);
    } else if (part == "flush") { // a job's prints reach the card together, before anything names them; or none of them is one
        clips = 16;
        song(true);
        House h(hw, card);
        h.open(file);
        CardFault fault;
        h.freeze();
        CHECK(h.plays() && listed().size() == clips);
        std::printf("waits for the card: %u\n", fault.waits());
        CHECK(fault.waits() && fault.waits() <= 2 && fault.given() == clips); // each begun with as soon as it was made
        h.save();
        const auto names = listed();
        const auto records = h.c().prints.records;
        h.unfreeze();
        for (unsigned p = 0; p < clips; ++p) h.c().edit_pattern(0, p, "Edit", [&] { h.c().patterns.at[0][p].events.front().velocity = uint8_t(20 + p); h.c().sync_pattern(0, p); });
        fault.lost = true; // what is written does not get there
        h.freeze();
        CHECK(!h.plays() && !h.c().frozen(0) && h.c().prints.records == records && listed() == names);
        fault.lost = false;
        h.ask_freeze();
        while (h.printer->busy() || h.c().freeze_waiting) { // whenever the project is saved, it names whole prints
            h.pass();
            for (const auto& r : h.c().prints.records) CHECK(fs::exists(prints / r.file));
        }
        h.rest();
        CHECK(h.plays() && !(h.c().prints.records == records) && listed().size() == 2 * clips);
        h.save();
        CHECK(listed().size() == clips);
    } else if (part == "own") { // removed: only this build's own files, and only those the card's project does not name
        const auto print = made(true);
        const auto older = written_by_older(print);
        std::vector<std::string> stay {"Track 1 A1.wav"};
        for (const char* name : {"Track 3 B4.wav", "Track 1 A1 2.wav", "Track 1 A2.wav", "Track 4 A1.wav.part"}) { // the player's, or an older build's
            write_file(prints / name, older);
            stay.push_back(name);
        }
        std::sort(stay.begin(), stay.end());
        write_file(prints / "Track 5 C1.wav", print); // a session's that was not saved
        House h(hw, card);
        h.open(file);
        CHECK(h.plays() && print_of(h) == print && listed() == stay);
        h.unfreeze();
        h.velocity(40);
        h.freeze();
        h.save();
        CHECK(h.plays() && h.c().prints.find(0, 0)->file == "Track 1 A1 3.wav" && listed().size() == stay.size());
        for (const auto& name : stay) if (name != "Track 1 A1.wav") CHECK(bytes_of(prints / name) == older);
        // Another card in the slot, with a project of the same name: what it names stays, whatever this one is.
        const auto ours = bytes_of(file);
        auto p = std::make_unique<Project>();
        auto b = std::make_unique<PatternBank>();
        PrintTable table;
        CHECK(load_project(std::vector<uint8_t>(ours.begin(), ours.end()), *p, *b, nullptr, nullptr, &table).empty());
        table.records[0].track = 8; table.records[0].file = "Track 9 A1.wav";
        const auto theirs = save_project(*p, *b, nullptr, &table);
        for (const bool none : {false, true}) { // or with none of that name
            write_file(prints / "Track 9 A1.wav", print);
            write_file(prints / "Track 9 A2.wav", print); // which it does not name: a session's there, not saved yet
            if (none) fs::remove(file);
            else write_file(file, std::string(theirs.begin(), theirs.end()));
            h.unfreeze();
            h.velocity(uint8_t(none ? 60 : 50));
            h.freeze();
            CHECK(h.plays() && bytes_of(prints / "Track 9 A1.wav") == print && fs::exists(prints / "Track 9 A2.wav"));
        }
        h.save(); // this one's again
        CHECK(!fs::exists(prints / "Track 9 A1.wav") && listed().size() == stay.size());
    } else if (part == "race") { // a track moved while its prints are looked at: what comes of it is not the one's that is there now
        tracks = 2;
        clips = 6;
        made(true);
        std::array<std::string, 2> sound;
        {
            House h(hw, card);
            h.open(file);
            h.freeze(PrintTail::Loop, false, 1);
            CHECK(h.plays(0) && h.plays(1));
            h.save();
            for (unsigned t : {0u, 1u}) sound[t] = sound_of(print_of(h, t));
            CHECK(sound[0] != sound[1]);
        }
        for (unsigned wait : {0u, 1u, 2u, 3u}) {
            House h(hw, card);
            h.c().project_path.clear();
            h.store->load(file);
            h.until("a job", [&] { return h.c().project_path == file && h.printer->busy(); });
            std::this_thread::sleep_for(std::chrono::milliseconds(20 * wait));
            move_track(h.c(), 0, 1);
            h.rest();
            for (unsigned t : {0u, 1u}) CHECK(h.plays(t) && sound_of(print_of(h, t)) == sound[1 - t]);
        }
        // The player's freeze in that moment, refused as the sample is gone: its prints are taken up all the same.
        away(true);
        {
            House h(hw, card);
            h.open(file);
            CHECK(h.plays(0) && h.plays(1));
            move_track(h.c(), 0, 1);
            h.ask_freeze(PrintTail::Loop, false, 1);
            h.rest();
            CHECK(h.notice() == "T2 sample missing");
            for (unsigned t : {0u, 1u}) CHECK(h.plays(t) && sound_of(print_of(h, t)) == sound[1 - t]);
        }
        // The same project as an older build saves it, and its prints: moved at once, each is still its clip's.
        away(false);
        write_file(file, saved_by_older(bytes_of(file)));
        for (const auto& name : listed()) write_file(prints / name, written_by_older(bytes_of(prints / name)));
        away(true);
        for (unsigned wait : {0u, 1u, 2u}) {
            House h(hw, card);
            h.c().project_path.clear();
            h.store->load(file);
            h.until("a job", [&] { return h.c().project_path == file && h.printer->busy(); });
            std::this_thread::sleep_for(std::chrono::milliseconds(wait));
            move_track(h.c(), 0, 1);
            h.rest();
            for (unsigned t : {0u, 1u}) CHECK(h.plays(t) && sound_of(print_of(h, t)) == sound[1 - t]);
        }
    } else if (part == "saveas") { // saved as another project on a slow card: a track moved meanwhile waits for its prints
        const auto print = made(true);
        away(true);
        House h(hw, card);
        h.open(file);
        {
            CardFault fault;
            fault.slow = 100;
            h.c().save_project_to(projects + "/L.mldp");
            move_track(h.c(), 0, 1);
            h.rest();
        }
        CHECK(h.plays(1) && h.c().prints.find(1, 0)->file == "Track 1 A1.wav");
        CHECK(bytes_of(projects + "/L Prints/Track 1 A1.wav") == print);
    } else if (part == "short") { // saved as another project: what does not come along is said, and not saved yet
        clips = 2;
        song(true);
        const fs::path takes = projects + "/K Audio", there = projects + "/L Audio";
        auto wav = [&](float level) {
            SampleData d;
            adopt(d, std::vector<float>(44100, level), std::vector<float>(44100, level), 44100);
            CHECK(write_wav(top + "/take.wav", d).empty());
            return bytes_of(top + "/take.wav");
        };
        const auto other = wav(0.9f);
        {
            House h(hw, card);
            h.open(file);
            h.freeze();
            fs::create_directories(takes);
            for (unsigned take = 1; take <= 4; ++take) write_file(takes / audio_take_name(take), wav(0.1f * float(take)));
            load_sound(h.c().project.tracks[4], EngineKind::Audio, 0);
            for (unsigned n = 0; n < 4; ++n) {
                auto& r = h.c().patterns.at[4][n].audio;
                r.take = uint16_t(n + 1);
                r.frames = r.take_frames = 44100;
                r.tempo = 1200;
            }
            h.save();
        }
        auto whole = [&](const char* name) {
            unsigned same = 0;
            for (unsigned take = 1; take <= 4; ++take) {
                const auto copy = projects + "/" + name + " Audio/" + audio_take_name(take);
                same += fs::is_regular_file(copy) && bytes_of(copy) == bytes_of(takes / audio_take_name(take));
            }
            return same;
        };
        std::set<std::string> heard;
        auto save_as = [&](House& h, const char* name, bool replace = false) { // what the player is told by the time it is saved
            std::set<std::string> said;
            h.c().save_project_to(projects + "/" + name + ".mldp", replace);
            h.c().patterns.at[4][0].audio.gain -= 10; // a clip edited meanwhile
            for (int n = 0; n < 20; ++n) { // the card's thread comes to it later
                h.shell->lights(h.lights, h.now += 5);
                said.insert(h.notice());
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            h.until("saved", [&] { said.insert(h.notice()); return !h.c().file_save_out(); });
            for (int n = 0; n < 60; ++n) { h.pass(); said.insert(h.notice()); }
            CHECK(CardFault::now().load() || whole("K") == 4);
            heard = said;
            return said;
        };
        auto saved = [&](House& h) { return !h.c().dirty && h.c().save_state(h.c().last_save) == Context::SaveState::Written; };
        auto told = [&](House& h, const std::string& what) {
            ProjectStore::View v;
            h.store->view(v);
            return heard.count(what) && v.message == what && h.c().dirty && h.c().save_state(h.c().last_save) == Context::SaveState::Refused;
        };
        { // its takes play on from where they are until the copies are there
            House h(hw, card);
            h.open(file);
            const auto said = save_as(h, "All");
            CHECK(saved(h) && whole("All") == 4);
            for (const auto& words : said) CHECK(words.find("missing") == std::string::npos);
        }
        { // the folder read short: its takes are asked for by name, so they come
            House h(hw, card);
            h.open(file);
            CardFault fault;
            fault.folder = takes.string();
            save_as(h, "Short");
            CHECK(saved(h) && whole("Short") == 4);
        }
        const auto second = audio_take_name(2);
        auto rest_of = [&](const fs::path& folder) { // what lies there but for the four and their overviews
            std::vector<std::string> out;
            for (const auto& e : fs::directory_iterator(folder))
                if (const auto name = e.path().filename().string(); e.path().extension() != ".peaks" && !audio_take_of(name)) out.push_back(name);
            std::sort(out.begin(), out.end());
            return out;
        };
        { // one that cannot be read: said, and the next save brings it
            House h(hw, card);
            h.open(file);
            {
                CardFault fault;
                fault.file = (takes / second).string();
                save_as(h, "L");
                CHECK(fault.hits());
            }
            CHECK(told(h, "1 take not copied") && whole("L") == 3 && rest_of(there).empty());
            h.save();
            CHECK(saved(h) && whole("L") == 4);
            ProjectStore::View v; // and nothing says so any more
            h.store->view(v);
            CHECK(v.message.empty());
        }
        { // over a project with takes of its own: refused, and that one is as it was, until all of them come
            for (unsigned take = 1; take <= 4; ++take) write_file(there / audio_take_name(take), other);
            write_file(there / "Vocals.wav", "the player's own");
            const auto before = bytes_of(projects + "/L.mldp");
            House h(hw, card);
            h.open(file);
            {
                CardFault fault;
                fault.file = (takes / second).string();
                save_as(h, "L", true);
            }
            CHECK(h.c().project_path == file && heard.count("Could not save"));
            CHECK(bytes_of(projects + "/L.mldp") == before && rest_of(there) == std::vector<std::string> {"Vocals.wav"});
            for (unsigned take = 1; take <= 4; ++take) CHECK(bytes_of(there / audio_take_name(take)) == other);
            save_as(h, "L", true);
            CHECK(saved(h) && whole("L") == 4 && rest_of(there) == std::vector<std::string> {"Vocals.wav"});
        }
        { // where a folder of that name was left: what is not its own is never played for it, and stays
            const fs::path left = projects + "/M Audio";
            fs::create_directories(left);
            write_file(left / second, other);
            House h(hw, card);
            h.open(file);
            {
                CardFault fault;
                fault.file = (takes / second).string();
                save_as(h, "M");
            }
            CHECK(told(h, "1 take not copied") && whole("M") == 3 && !fs::exists(left / second));
            CHECK(rest_of(left) == std::vector<std::string> {"Replaced take 1.wav"} && bytes_of(left / "Replaced take 1.wav") == other);
            save_as(h, "N"); // and saved on from the one that lacks it: the first has it
            CHECK(saved(h) && whole("N") == 4);
        }
        { // and where it cannot be set aside (no such name is free), it is not written over
            const fs::path left = projects + "/Stuck Audio";
            fs::create_directories(left);
            write_file(left / second, other);
            const auto taken = [&](unsigned n) { return left / ("Replaced take " + std::to_string(n) + ".wav"); };
            for (unsigned n = 1; n < 10000; ++n) fs::create_symlink("none", taken(n));
            House h(hw, card);
            h.open(file);
            save_as(h, "Stuck");
            CHECK(told(h, "1 take not copied") && whole("Stuck") == 3 && bytes_of(left / second) == other);
            for (unsigned n = 1; n < 10000; ++n) fs::remove(taken(n));
            h.save();
            CHECK(saved(h) && whole("Stuck") == 4 && bytes_of(taken(1)) == other);
        }
        { // no room: what came along and what did not, then saved back over the first with room again
            House h(hw, card);
            h.open(file);
            {
                CardFault fault;
                fault.under = projects;
                fault.room = 500 * 1000; // one of them, and a half
                save_as(h, "Full");
            }
            ProjectStore::View v;
            h.store->view(v);
            CHECK(told(h, v.message) && v.message.find(std::to_string(4 - whole("Full")) + " takes") == 0 && v.message.find("not copied") != std::string::npos);
            CHECK(!fs::exists(projects + "/Full Audio") || rest_of(projects + "/Full Audio").empty());
            save_as(h, "K", true);
            CHECK(saved(h) && h.c().project_path == file);
            for (unsigned take = 1; take <= 4; ++take) CHECK(bytes_of(takes / audio_take_name(take)) == wav(0.1f * float(take)));
        }
        { // so with its prints
            const auto print = prints / listed().front();
            auto holds = bytes_of(print);
            holds.back() = char(holds.back() ^ 1); // told from one made anew
            write_file(print, holds);
            House h(hw, card);
            h.open(file);
            for (const char* name : {"P", "Q"}) {
                CardFault fault;
                fault.file = print.string();
                save_as(h, name);
                CHECK(told(h, "1 print not copied") && h.plays());
                fault.file.clear();
                if (*name == 'Q') break;
                h.freeze(); // it is brought along for the next freeze too, not made anew
                CHECK(h.plays() && bytes_of(projects + "/P Prints/" + print.filename().string()) == holds);
                h.open(file);
            }
            h.save();
            CHECK(saved(h));
            for (const auto& name : listed()) CHECK(bytes_of(projects + "/Q Prints/" + name) == bytes_of(prints / name));
        }
        { // a save cut off once its project's file was there: put right as it opens, and only by its own
            const auto copying = [&](const std::string& name) { return takes / copying_name(name, file_mark(bytes_in(file))); };
            fs::rename(takes / second, copying(second));
            fs::copy_file(takes / audio_take_name(4), copying(audio_take_name(4))); // over one that is no project's we know of
            write_file(takes / audio_take_name(4), other);
            write_file(takes / copying_name(audio_take_name(3), 7), other);
            House h(hw, card);
            h.open(file);
            CHECK(bytes_of(takes / second) == wav(0.2f) && bytes_of(takes / audio_take_name(3)) == wav(0.1f * 3) && bytes_of(takes / audio_take_name(4)) == wav(0.1f * 4));
            CHECK(rest_of(takes) == std::vector<std::string> {"Replaced take 1.wav"} && bytes_of(takes / "Replaced take 1.wav") == other);
            // Its file cannot be read: said, and what was open stays.
            fs::copy_file(file, projects + "/Bad.mldp");
            CardFault fault;
            fault.file = projects + "/Bad.mldp";
            h.store->load(projects + "/Bad.mldp");
            h.until("told", [&] { return h.notice() == "Could not open"; });
            CHECK(h.c().project_path == file);
        }
        { // an MPC project's takes wait beside the projects till it is saved: a kit of one loaded meanwhile leaves them
            House h(hw, card);
            h.open(file);
            h.c().project.song.place({4, 0, 0, 2, false});
            h.store->export_mpc3(file, save_project(h.c().project, h.c().patterns), "Out");
            std::string out;
            h.until("exported", [&] {
                for (const auto& e : fs::recursive_directory_iterator(card)) if (e.path().extension() == ".xpj") out = e.path().string();
                return !out.empty() && !h.store->exporting();
            });
            h.store->load(out);
            h.until("imported", [&] { return h.c().import_unsaved; });
            const fs::path waiting = audio_folder(h.c().audio_staging_from);
            const unsigned take = [&] { for (const auto& t : h.c().patterns.at) for (const auto& p : t) if (p.audio.used()) return unsigned(p.audio.take); return 0u; }();
            CHECK(take && fs::exists(waiting / audio_take_name(take)));
            const auto held = bytes_of(waiting / audio_take_name(take));
            h.c().load_kit_file(out, "Out");
            h.until("a kit", [&] { return h.c().kit_from.empty(); });
            for (int n = 0; n < 30; ++n) h.pass();
            CHECK(fs::exists(waiting / audio_take_name(take)));
            save_as(h, "Imported");
            CHECK(!h.c().project_path.empty() && bytes_of(projects + "/Imported Audio/" + audio_take_name(take)) == held);
        }
    } else if (part == "cut") { // a save or a copy cut off at any step: each project opens with whole files, its own
        const fs::path takes = projects + "/K Audio", there = projects + "/L Audio", cuts = projects + "/Cuts";
        constexpr unsigned frames = 1500;
        with_takes(frames);
        auto theirs = [&] { for (unsigned take = 1; take <= 4; ++take) write_file(there / audio_take_name(take), wav(0.9f - 0.1f * float(take), frames)); };
        auto save_as = [&](House& h, bool replace) {
            h.c().save_project_to(projects + "/L.mldp", replace);
            h.until("saved", [&] { return !h.c().file_save_out(); });
        };
        auto look = [](CutOff::Files files) { // but for the takes' overviews, made anew where one is missing
            for (auto at = files.begin(); at != files.end();) at = at->first.find(".peaks") != std::string::npos ? files.erase(at) : std::next(at);
            return files;
        };
        ProjectStore store;
        auto served = [&](const char* what, const std::function<bool()>& done) {
            for (const auto end = std::chrono::steady_clock::now() + patience; !done(); store.service(hw))
                if (std::chrono::steady_clock::now() > end) throw std::runtime_error(std::string("not within the time: ") + what);
        };
        served("the store", [&] { ProjectStore::View v; store.view(v); return v.settings_read; });
        // `ready` goes before `save`, which is cut off. `same`: the project's file is the same after it as before.
        auto run = [&](const std::string& what, const std::string& name, bool same, const std::function<void(House&)>& ready, const std::function<void(House&)>& save) {
            CutOff cut;
            cut.projects = projects;
            cut.into = cuts;
            cut.name = name;
            CutOff::Files before, after;
            {
                House h(hw, card);
                h.open(file);
                if (ready) ready(h);
                before = look(CutOff::files(projects, name));
                CardFault fault;
                CardFault::card() = int(::syscall(SYS_gettid));
                fault.each = [&] { cut.look(fault); };
                save(h);
                fault.each = nullptr;
            }
            after = look(CutOff::files(projects, name));
            const std::string its = name + ".mldp";
            const auto wrong = [&](const fs::path& at, const std::string& why) {
                std::string text = what + ", cut off at " + at.filename().string() + " of " + std::to_string(cut.cards.size()) + ": " + why;
                for (const auto& [f, holds] : look(CutOff::files(at, name))) text += "\n  " + f + " " + std::to_string(holds.size());
                throw std::runtime_error(text + "\n" + why);
            };
            CHECK(cut.cards.size() > 8 && after.count(its) && (before.count(its) && before.at(its) == after.at(its)) == same);
            for (unsigned take = 1; take <= 4; ++take) CHECK(after.at(name + " Audio/" + audio_take_name(take)) == bytes_of(takes / audio_take_name(take)));
            for (const auto& at : cut.cards) {
                if (!fs::exists(at / its)) { // it was never there: neither is anything of it, and its name is free
                    if (before.count(its)) wrong(at, "the project is gone");
                    if (CutOff::files(at, name).empty()) continue; // a folder just made, if anything
                    const std::string folder = "Cuts/" + at.filename().string();
                    store.list(folder);
                    ProjectStore::View v;
                    served("a folder listed", [&] { store.view(v); return v.folder == folder; });
                    if (project_there(at / its) || !v.entries.empty()) wrong(at, "its name is not free");
                    continue;
                }
                const auto file_now = CutOff::holds(at / its);
                const bool old = before.count(its) && file_now == before.at(its), done = file_now == after.at(its);
                if (!old && !done) wrong(at, "its file is neither");
                store.load((at / its).string());
                std::unique_ptr<LoadedProject> loaded;
                served("a project read", [&] { loaded = store.take_loaded(); return loaded && loaded->path == (at / its).string(); });
                if (!loaded->error.empty()) wrong(at, loaded->error);
                const auto now = look(CutOff::files(at, name));
                for (const auto* all : {&before, &after}) {
                    if (all == &before ? !old : !done) continue;
                    for (const auto& [f, holds] : *all) { // where the file is the same, some may still be as they were
                        const auto is = now.find(f), was = std::as_const(before).find(f), will = std::as_const(after).find(f);
                        const bool fits = is != now.end() && (is->second == holds || (old && done && ((was != before.end() && is->second == was->second) || (will != after.end() && is->second == will->second))));
                        if (!fits && !(old && done && is == now.end() && was == before.end())) wrong(at, f + (is == now.end() ? " is gone" : " is not whole, or another's"));
                    }
                }
                for (const auto& [f, holds] : now) {
                    if (before.count(f) || after.count(f) || f == its + ".new") continue;
                    bool aside = false; // only what the new one's took the place of
                    if (f.find("/Replaced ") != std::string::npos) for (const auto& [name_then, was] : before) aside |= was == holds && !(after.count(name_then) && after.at(name_then) == was);
                    if (!aside) wrong(at, f + " is left there");
                }
            }
            std::printf("%s: %zu cards\n", what.c_str(), cut.cards.size());
            fs::remove_all(cuts);
        };
        run("a new name", "L", false, nullptr, [&](House& h) { save_as(h, false); });
        run("over its earlier copy", "L", true, nullptr, [&](House& h) { save_as(h, true); });
        run("over takes of the same names", "L", true, [&](House&) { theirs(); }, [&](House& h) { save_as(h, true); });
        run("over another project", "L", false, [&](House& h) { h.swing(12); save_as(h, true); h.open(file); theirs(); }, [&](House& h) { save_as(h, true); });
        run("again, once a take was not copied", "L", true, [&](House& h) {
            for (const auto& e : fs::directory_iterator(projects)) if (!e.path().filename().string().compare(0, 1, "L")) fs::remove_all(e.path());
            CardFault fault;
            fault.file = (takes / audio_take_name(2)).string();
            save_as(h, false);
            CHECK(fault.hits() && !fs::exists(there / audio_take_name(2)));
        }, [&](House& h) { h.save(); });
        run("a copy of it", "K copy", false, nullptr, [&](House& h) {
            h.store->duplicate(file);
            h.until("copied", [&] { return fs::exists(projects + "/K copy.mldp"); });
            for (int n = 0; n < 5; ++n) h.pass();
        });
    } else if (part == "dates") { // a take its project does not name goes as that opens, if it was saved since: else it stays
        with_takes(11025);
        const fs::path takes = projects + "/K Audio";
        const std::string other = projects + "/L.mldp";
        std::string wrong;
        const auto check = [&](bool so, const std::string& what) { if (!so) wrong += "\n  " + what; };
        const auto lies = [&](unsigned take) { return fs::exists(takes / audio_take_name(take)); };
        const auto opened = [&] { // K opened, and what goes then gone: one from before its last save does
            write_file(takes / audio_take_name(99), "a take");
            fs::last_write_time(takes / audio_take_name(99), fs::last_write_time(file) - std::chrono::hours(1));
            House h(hw, card);
            h.open(file);
            h.until("an old take gone", [&] { return !lies(99); });
            for (int n = 0; n < 20; ++n) h.pass();
            for (unsigned take = 1; take <= 4; ++take) CHECK(lies(take));
        };
        const auto said = [](House& h) { ProjectStore::View v; h.store->view(v); return v.message; };
        const auto save_short = [&](House& h, unsigned take, const std::string& to) { // saved there without that take
            CardFault fault;
            fault.file = (takes / audio_take_name(take)).string();
            h.c().save_project_to(to, fs::exists(to));
            h.until("saved", [&] { return !h.c().file_save_out(); });
            CHECK(fault.hits() && said(h) == "1 take not copied");
        };
        const auto takes_of = [&](House& h, unsigned clip) { return unsigned(h.c().patterns.at[4][clip].audio.take); };
        { // recorded, and saved as another project that did not get it
            House h(hw, card);
            h.open(file);
            begin_take(h, 5);
            end_take(h);
            CHECK(takes_of(h, 5) == 5 && lies(5));
            save_short(h, 5, other);
        }
        opened();
        check(lies(5), "a take another project could not copy is gone");
        { // that one says so as it opens, and with each save
            House h(hw, card);
            h.store->load(other);
            std::set<std::string> told;
            h.until("opened", [&] { told.insert(h.notice()); return h.c().project_path == other && told.count("1 take missing"); });
            h.rest();
            h.shell->ui().notice[0] = 0;
            h.save();
            check(h.notice() == "1 take missing" && said(h) == "1 take missing", "a save does not say what is missing: '" + h.notice() + "', '" + said(h) + "'");
            h.shell->ui().notice[0] = 0;
            h.swing(3);
            CHECK(h.c().autosave());
            h.until("saved", [&] { return !h.c().file_save_out(); });
            h.rest();
            check(h.notice().empty() && said(h) == "1 take missing", "a background save says '" + h.notice() + "', '" + said(h) + "'");
        }
        { // K saved without it: the next opening removes it
            House h(hw, card);
            h.open(file);
            h.swing(4);
            h.save();
        }
        opened();
        check(!lies(5), "a take nothing names stays for good");
        { // recorded and undone as K is saved, then done again and not copied
            House h(hw, card);
            h.open(file);
            begin_take(h, 6);
            end_take(h);
            const unsigned take = takes_of(h, 6);
            CHECK(take && lies(take));
            h.c().undo();
            CHECK(!takes_of(h, 6));
            h.save();
            h.c().redo();
            CHECK(takes_of(h, 6) == take);
            save_short(h, take, projects + "/M.mldp");
            h.c().project_path.clear();
            h.c().dirty = false;
            write_file(takes / "of M", std::to_string(take));
        }
        opened();
        check(lies(unsigned(std::stoul(bytes_of(takes / "of M")))), "a take undone, saved without and done again is gone");
        for (const bool named : {false, true}) { // K saved as a take was on its way (its file `named` already, or not): without it, and written after it
            for (unsigned take = 5; take < 20; ++take) fs::remove(takes / audio_take_name(take));
            {
                House h(hw, card);
                h.open(file);
                begin_take(h, 7);
                if (named) {
                    h.c().end_audio(true);
                    for (const auto end = std::chrono::steady_clock::now() + patience; !lies(5); std::this_thread::sleep_for(std::chrono::milliseconds(1))) {
                        CHECK(std::chrono::steady_clock::now() < end);
                        h.host->render(h.audio.data(), EngineHost::block, 0.7f, h.input.data());
                    }
                    CHECK(!takes_of(h, 7));
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                }
                h.serving = true; // the card's thread is at something else
                h.c().save_project();
                CHECK(h.c().file_save_out());
                end_take(h);
                h.serving = false;
                CHECK(takes_of(h, 7) == 5 && lies(5));
                h.until("saved", [&] { return !h.c().file_save_out(); });
            }
            opened();
            check(lies(5), named ? "a take named as its project was saved is gone" : "a take that came as its project was saved is gone");
        }
        // Dates that say nothing: it stays.
        const auto saved = fs::last_write_time(file), now = fs::file_time_type::clock::now();
        const auto dated = [&](unsigned take, fs::file_time_type when) { write_file(takes / audio_take_name(take), "a take"); fs::last_write_time(takes / audio_take_name(take), when); };
        for (unsigned take = 5; take < 20; ++take) fs::remove(takes / audio_take_name(take));
        dated(5, saved - std::chrono::hours(24));
        dated(6, now - std::chrono::hours(24 * 365 * 40)); // a clock never set
        dated(7, saved);
        dated(8, saved + std::chrono::seconds(1));
        AudioTracks::prune(takes.string(), {1, 2, 3, 4});
        check(!lies(5), "an old take nothing names stays");
        check(lies(6), "a take from a clock never set is gone");
        check(lies(7) && lies(8), "a take as new as the project's file is gone");
        for (unsigned take = 6; take < 9; ++take) dated(take, now);
        fs::last_write_time(file, now + std::chrono::hours(24)); // the clock was set back since
        AudioTracks::prune(takes.string(), {1, 2, 3, 4});
        check(lies(6) && lies(7) && lies(8), "a take goes by a date still to come");
        fs::remove(file);
        AudioTracks::prune(takes.string(), {1, 2, 3, 4});
        check(lies(6) && lies(7) && lies(8), "a take goes with no project's date");
        if (!wrong.empty()) throw std::runtime_error("dates:" + wrong);
    } else if (part == "leaving") { // while a take is on its way its project is not left, nor does another come in
        with_takes(11025);
        const std::string other = projects + "/L.mldp";
        fs::copy_file(file, other);
        std::string wrong;
        const auto press = [](House& h, SurfaceButton b) {
            for (const bool down : {true, false}) {
                SurfaceEvent e;
                e.input.kind = SurfaceInput::Kind::Button;
                e.input.index = uint8_t(b);
                e.input.pressed = down;
                h.shell->surface(e, h.now += 5);
                h.pass();
            }
        };
        const auto listed_there = [&](House& h) { h.until("listed", [&] { ProjectStore::View v; h.store->view(v); return v.entries.size() >= 2; }); };
        // `leaves` as a take is recorded: said, nothing opens, and the take lands where it began.
        const auto one = [&](const std::string& what, const std::function<void(House&)>& leaves, const std::function<void(House&)>& before = {}) {
            for (const auto& e : fs::directory_iterator(projects + "/K Audio")) if (audio_take_of(e.path().filename().string()) > 4) fs::remove(e.path());
            House h(hw, card);
            h.open(file);
            if (before) before(h);
            begin_take(h, 5);
            std::set<std::string> told;
            h.shell->ui().notice[0] = 0;
            const auto look = [&] { h.pass(); told.insert(h.notice()); };
            leaves(h);
            for (int n = 0; n < 60; ++n) look();
            std::string why;
            if (!told.count("Still writing")) why += ", not a word";
            if (h.c().project_path != file || h.shell->ui().loading) why += ", left";
            if (h.shell->leaving() || h.shell->powering_off() || h.shell->ui().exit_open) why += ", Melodee left";
            if (h.c().project.tracks[4].engine != EngineKind::Audio) why += ", its track gone";
            if (!h.c().take_on_its_way()) why += ", the take ended";
            if (why.empty()) {
                end_take(h);
                const unsigned take = h.c().patterns.at[4][5].audio.take;
                if (take != 5 || !fs::exists(projects + "/K Audio/" + audio_take_name(take))) why += ", the take is not in its clip";
            }
            if (!why.empty()) wrong += "\n  " + what + ": " + why.substr(2);
        };
        const auto by = [&](UiState::Ask kind, HeldLeave::Asks asks) {
            HeldLeave leave;
            leave.kind = kind;
            leave.asks = asks;
            leave.path = other;
            leave.name = "L";
            return leave;
        };
        one("LOAD", [&](House& h) {
            h.c().project_list_opened = true;
            h.c().project_folder.clear();
            h.c().open(PageId::Project);
            h.c().ui.project_list = true;
            h.store->list("");
            listed_there(h);
            h.c().project_row_path = other;
            h.until("its row", [&] { project_listed(h.c()); return h.c().project_row_path.empty(); });
            press(h, SurfaceButton::WheelPush); // its sheet
            CHECK(h.shell->ui().sheet_open);
            press(h, SurfaceButton::WheelPush); // LOAD
        });
        one("NEW", [&](House& h) { h.c().open(PageId::Project); h.c().ui.project_list = false; press(h, SurfaceButton::TopRight); if (h.shell->ui().ask != UiState::Ask::None) press(h, SurfaceButton::TopRight); });
        one("the Set Overview", [&](House& h) {
            h.c().project_folder.clear();
            overview_open(h.c());
            int pad = -1;
            h.until("its pads", [&] { ProjectStore::View v; h.store->view(v); for (const auto& e : v.entries) if (e.path == other) pad = e.pad; return pad >= 0; });
            overview_pick(h.c(), unsigned(pad));
            overview_enter(h.c());
        });
        one("REVERT", [&](House& h) { h.c().dirty = true; leave_saved(h.c(), by(UiState::Ask::RevertProject, HeldLeave::Asks::Always)); if (h.shell->ui().ask != UiState::Ask::None) press(h, SurfaceButton::TopRight); });
        for (const auto kind : {UiState::Ask::NewProject, UiState::Ask::LoadProject, UiState::Ask::LoadLoses, UiState::Ask::RevertProject})
            one("a question open already, " + std::to_string(int(kind)), [&](House& h) {
                h.c().load_asked = other;
                ask(h.c(), kind, 3);
                press(h, SurfaceButton::TopRight);
                if (h.shell->ui().ask != kind) wrong += "\n  the question is closed";
                press(h, SurfaceButton::TopLeft);
                CHECK(h.shell->ui().ask == UiState::Ask::None);
            });
        one("one held for a save", [&](House& h) { h.serving = false; }, [&](House& h) {
            h.serving = true; // the card's thread is at something else
            h.swing(5);
            h.c().save_project();
            CHECK(!leave_saved(h.c(), by(UiState::Ask::LoadLoses, HeldLeave::Asks::IfLost)) && h.c().held_leave.held());
        });
        one("a kit in its track's place", [&](House& h) { h.c().load_kit_file(file, "K"); h.until("the kit", [&] { return h.c().kit_from.empty(); }); });
        for (const auto button : {SurfaceButton::TopMiddle, SurfaceButton::TopRight})
            one(button == SurfaceButton::TopRight ? "MPC APP" : "POWER OFF", [&](House& h) {
                h.shell->power_pressed();
                h.until("the Exit sheet", [&] { return h.shell->ui().exit_open; });
                press(h, button);
            });
        { // the other way round: a project on its way in
            House h(hw, card);
            h.open(file);
            h.serving = true;
            h.store->load(other);
            h.c().ui.track = 4;
            if (h.c().record_audio(4) || h.notice() != "Still loading") wrong += "\n  recording as a project comes in: '" + h.notice() + "'";
            h.c().end_audio(true);
            h.serving = false;
            h.until("opened", [&] { return h.c().project_path == other && !h.shell->ui().loading; });
            h.rest();
            begin_take(h, 5); // and then it records
            load_sound(h.c().project.tracks[4], EngineKind::Sampler, 0); // its track made another's: said
            std::set<std::string> told;
            h.c().end_audio(true);
            h.until("the take written", [&] { told.insert(h.notice()); return !h.c().take_on_its_way(); });
            for (int n = 0; n < 5; ++n) { h.pass(); told.insert(h.notice()); }
            if (!told.count("Take not kept")) wrong += "\n  a take with no place to go: not a word";
        }
        if (!wrong.empty()) throw std::runtime_error("leaving:" + wrong);
    } else if (part == "waiting") { // what keeps the player from recording, loading or leaving ends with its cause
        with_takes(11025);
        const std::string other = projects + "/L.mldp", as_it_was = top + "/as-it-was";
        { // the same without a take
            auto p = std::make_unique<Project>();
            auto b = std::make_unique<PatternBank>();
            CHECK(load_project(bytes_in(file), *p, *b).empty());
            for (auto& pattern : b->at[4]) pattern.audio = {};
            const auto bytes = save_project(*p, *b);
            std::ofstream(other, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        }
        fs::create_directories(projects + "/Set");
        fs::copy(projects, as_it_was, fs::copy_options::recursive);
        const auto again = [&] { fs::remove_all(projects); fs::copy(as_it_was, projects, fs::copy_options::recursive); };
        std::string wrong;
        const auto say = [&](bool good, const std::string& what) { if (!good) wrong += "\n  " + what; };
        const auto passes = [](House& h, int n) { while (n-- > 0) h.pass(); };
        const auto fill = [](House& h) { while (h.host->send({Command::Type::AllNotesOff, 255})) {} }; // the audio thread's queue
        const auto new_takes = [&] { // each file of a take that was not there
            std::string out;
            for (const auto& e : fs::recursive_directory_iterator(projects)) {
                const auto name = e.path().filename().string();
                if (name.rfind("Take ", 0) == 0 && std::atoi(name.c_str() + 5) > 4) out += " " + e.path().lexically_relative(projects).string();
            }
            return out;
        };
        const auto free_after = [&](House& h, const std::string& what) { // a way out is open, and REC records
            h.host->send({Command::Type::Stop});
            passes(h, 20);
            say(!h.c().take_refuses(), what + ": no way out, '" + h.notice() + "'");
            h.c().ui.track = 4;
            const bool begun = h.c().record_audio(4);
            say(begun, what + ": no recording, '" + h.notice() + "'");
            if (!begun) return;
            h.c().end_audio(false);
            h.until("it let go", [&] { return h.c().audio_take_track < 0; });
        };
        { // loads with no card in: a project, and a kit
            House h(hw, card);
            h.open(file);
            const auto root = [&] { ProjectStore::View v; h.store->view(v); return v.root; };
            unsetenv("MELODEE_PROJECTS");
            h.until("no card", [&] { return root().empty(); });
            for (const bool kit : {false, true}) {
                h.shell->ui().notice[0] = 0;
                if (kit) h.c().load_kit_file(other, "L"); else h.store->load(other);
                passes(h, 40);
                say(!h.store->loading(h.c().load_ended) && h.c().kit_from.empty(), std::string(kit ? "a kit" : "a project") + " with no card in: it still loads");
                say(h.notice() == "No card", std::string(kit ? "a kit" : "a project") + " with no card in: '" + h.notice() + "'");
            }
            setenv("MELODEE_PROJECTS", projects.c_str(), 1);
            h.until("the card", [&] { return !root().empty(); });
            free_after(h, "loads with no card");
        }
        { // more of them ended than wait for the shell at once: the last one opens, and ends them all
            House h(hw, card);
            h.open(file);
            for (int n = 0; n < 7; ++n) h.store->load(n == 6 ? other : file);
            for (int n = 0; n < 20; ++n) h.store->service(hw);
            for (int n = 0; n < 1000 && h.store->loading(h.c().load_ended); ++n) h.pass();
            say(!h.store->loading(h.c().load_ended) && h.c().project_path == other, "seven loads at once: the last is not in");
            free_after(h, "seven loads at once");
        }
        again();
        { // REC as the audio thread's queue is full
            House h(hw, card);
            h.open(file);
            h.c().ui.track = 4;
            fill(h);
            say(!h.c().record_audio(4) && h.notice() == "Busy", "REC with the queue full: '" + h.notice() + "'");
            passes(h, 100);
            free_after(h, "REC with the queue full");
            say(new_takes().empty(), "REC with the queue full:" + new_takes());
        }
        // Playing, with REC pressed after the top of a long pattern: the take waits for it to come round.
        const auto armed = [&](House& h, bool one_bar = false) {
            auto& c = h.c();
            c.ui.track = 4;
            c.project.tracks[4].pattern = 5;
            auto& p = c.patterns.at[4][5];
            p.free = false;
            p.length = one_bar ? uint16_t(4 * ticks_per_quarter) : c.project.max_length(5);
            c.sync_pattern(4, 5);
            h.host->send({Command::Type::Pattern, 4, 0, 0, 5});
            h.pass();
            h.host->send({Command::Type::Play});
            h.until("playing", [&] { return h.host->position_of(4) > 0; });
            c.set_recording(true);
            passes(h, 10);
            CHECK(c.audio_take_track == 4 && c.ui.recording && h.host->audio_take().cued());
        };
        const auto let_go = [](House& h) { return h.c().audio_take_track < 0 && h.host->audio_take().state() == Bounce::State::Idle && !h.c().ui.recording; };
        { // SEQ RECORD off, as the queue is full: said again
            again();
            House h(hw, card);
            h.open(file);
            armed(h);
            fill(h);
            h.c().set_recording(false);
            passes(h, 200);
            say(let_go(h), "REC off with the queue full: the take is armed still");
            say(new_takes().empty(), "REC off with the queue full:" + new_takes());
        }
        const auto press = [](House& h, SurfaceButton b) {
            for (const bool down : {true, false}) {
                SurfaceEvent e;
                e.input.kind = SurfaceInput::Kind::Button;
                e.input.index = uint8_t(b);
                e.input.pressed = down;
                h.shell->surface(e, h.now += 5);
                h.pass();
            }
        };
        const auto row = [&](House& h, const std::string& path) { // the Project list, on that one
            h.c().project_list_opened = true;
            h.c().project_folder.clear();
            h.c().open(PageId::Project);
            h.c().ui.project_list = true;
            h.store->list("");
            h.until("listed", [&] { ProjectStore::View v; h.store->view(v); return v.entries.size() >= 3; });
            h.c().project_row_path = path;
            h.until("its row", [&] { project_listed(h.c()); return h.c().project_row_path.empty(); });
        };
        // Each way out goes at once, the take disarmed; `there`: it has gone.
        const auto way = [&](const std::string& what, const std::string& open, const std::function<void(House&)>& leaves, const std::function<bool(House&)>& there) {
            again();
            House h(hw, card);
            h.open(open);
            armed(h);
            std::set<std::string> told;
            h.shell->ui().notice[0] = 0;
            leaves(h);
            told.insert(h.notice());
            for (int n = 0; n < 600 && !(there(h) && let_go(h)); ++n) { h.pass(); told.insert(h.notice()); }
            std::string why;
            for (const char* word : {"Still writing", "Take not kept"}) if (told.count(word)) why += ", '" + std::string(word) + "'";
            if (!there(h)) why += ", it does not go";
            if (!let_go(h)) why += ", the take is armed still";
            passes(h, 40);
            why += new_takes().empty() ? "" : "," + new_takes();
            if (!why.empty()) wrong += "\n  " + what + " with a take armed: " + why.substr(2);
        };
        const auto came_in = [&](House& h) { return h.c().project_path == other && !h.shell->ui().loading; };
        way("LOAD", file, [&](House& h) { row(h, other); press(h, SurfaceButton::WheelPush); press(h, SurfaceButton::WheelPush); if (h.shell->ui().ask != UiState::Ask::None) press(h, SurfaceButton::TopRight); }, came_in);
        for (const bool in_song : {true, false}) { // armed in the song, or on a Free pattern: what LOAD saves has neither's own clip
            again();
            House h(hw, card);
            h.open(file);
            auto& c = h.c();
            c.ui.track = 4;
            c.project.tracks[4].pattern = 5;
            c.patterns.at[4][5].free = true;
            c.sync_pattern(4, 5);
            CHECK(c.project.song.place({4, 0, 0, 8, false}));
            c.sync_song();
            const auto clips_of = [](const Song& s) {
                std::string out;
                for (unsigned n = 0; n < s.count; ++n) out += std::to_string(s.clips[n].track) + ":" + std::to_string(s.clips[n].pattern) + "@" + std::to_string(s.clips[n].bar) + "+" + std::to_string(s.clips[n].bars) + " ";
                return out;
            };
            const std::string song = clips_of(c.project.song);
            const Pattern pattern = c.patterns.at[4][5];
            CHECK(pattern.is_free());
            h.host->send({Command::Type::Pattern, 4, 0, 0, 5});
            h.host->send({Command::Type::Play, 0, 0, 0, int16_t(in_song)});
            h.until("playing", [&] { return h.host->playing() && h.host->ticks() > 0 && h.host->song_playing() == in_song; });
            c.set_recording(true);
            passes(h, 5);
            CHECK(c.audio_take_track == 4 && h.host->audio_take().cued() && (in_song ? clips_of(c.project.song) != song : !(c.patterns.at[4][5] == pattern)));
            h.shell->ui().settings.autosave = true;
            row(h, other);
            press(h, SurfaceButton::WheelPush);
            press(h, SurfaceButton::WheelPush);
            for (int n = 0; n < 600 && !came_in(h); ++n) h.pass();
            const std::string what = in_song ? "armed in the song" : "armed on a Free pattern";
            auto p = std::make_unique<Project>();
            auto b = std::make_unique<PatternBank>();
            CHECK(load_project(bytes_in(file), *p, *b).empty());
            say(came_in(h), what + ": LOAD does not go");
            say(clips_of(p->song) == song && b->at[4][5].is_free() && b->at[4][5].length == pattern.length, what + ": the project is saved with what was made for the take");
        }
        way("NEW", file, [&](House& h) {
            h.c().open(PageId::Project);
            h.c().ui.project_list = false;
            press(h, SurfaceButton::TopRight);
            if (h.shell->ui().ask != UiState::Ask::None) press(h, SurfaceButton::TopRight);
        }, [](House& h) { return h.c().project_path.empty(); });
        way("REVERT", file, [&](House& h) {
            HeldLeave leave;
            leave.kind = UiState::Ask::RevertProject;
            leave.asks = HeldLeave::Asks::Always;
            leave_saved(h.c(), leave);
            press(h, SurfaceButton::TopRight);
        }, [](House& h) { return h.c().load_ended == h.store->loads_asked() && !h.shell->ui().loading; });
        way("a way out held for a save", file, [&](House& h) {
            h.serving = true; // the card's thread is at something else
            h.swing(5);
            h.c().save_project();
            HeldLeave leave;
            leave.kind = UiState::Ask::LoadLoses;
            leave.path = other;
            leave.name = "L";
            say(!leave_saved(h.c(), leave) && h.c().held_leave.held(), "a way out with a save on its way: not held for it");
            h.serving = false;
        }, came_in);
        for (const auto button : {SurfaceButton::TopMiddle, SurfaceButton::TopRight})
            way(button == SurfaceButton::TopRight ? "MPC APP" : "POWER OFF", file, [&](House& h) {
                h.shell->power_pressed();
                h.until("the Exit sheet", [&] { return h.shell->ui().exit_open; });
                press(h, button);
            }, [](House& h) { return h.shell->leaving() || h.shell->powering_off() || h.shell->ui().exit_off; });
        way("RENAME", file, [&](House& h) {
            h.c().name_path = file;
            h.c().open_name(NameTarget::ProjectRename, "N", 31, false);
            h.c().finish_name();
        }, [&](House& h) { return h.c().project_path == projects + "/N.mldp" && fs::exists(projects + "/N Audio/" + audio_take_name(1)) && !fs::exists(projects + "/K Audio"); });
        way("MOVE", file, [&](House& h) { row(h, file); h.c().ui.move_open = true; h.c().ui.move_cursor = 0; press(h, SurfaceButton::WheelPush); },
            [&](House& h) { return h.c().project_path == projects + "/Set/K.mldp" && fs::exists(projects + "/Set/K Audio/" + audio_take_name(1)) && !fs::exists(projects + "/K Audio"); });
        way("DELETE", other, [&](House& h) { // the open one: it has no takes
            h.c().load_asked = other;
            ask(h.c(), UiState::Ask::DeleteProject, 1);
            press(h, SurfaceButton::TopRight);
        }, [&](House& h) { return h.c().project_path.empty() && !fs::exists(other) && !fs::exists(projects + "/L Audio"); });
        // Armed in K, and saved under another name before it began: it was to go to K's folder still.
        const std::string third = projects + "/M.mldp";
        const auto save_as = [&](House& h) {
            h.c().save_project_to(third);
            h.until("saved under another name", [&] { return !h.c().file_save_out(); });
            CHECK(h.c().project_path == third && fs::exists(third) && h.c().audio_take_track == 4 && h.host->audio_take().cued());
            h.shell->ui().notice[0] = 0;
        };
        const auto rename_first = [&](House& h) {
            h.c().name_path = file;
            h.c().open_name(NameTarget::ProjectRename, "N", 31, false);
            h.c().finish_name();
        };
        const auto no_samples = [](House& h) { for (unsigned n = 0; n < sample_slots; ++n) if (h.c().project.samples[n].used()) h.c().project.samples.edit(n) = {}; }; // one played from its folder keeps a project
        const auto delete_asked = [&](House& h, const std::string& path) {
            no_samples(h);
            h.c().load_asked = path;
            ask(h.c(), UiState::Ask::DeleteProject, 0);
            SurfaceEvent e; // no pass() yet: begun() keeps the queue full from here on
            e.input.kind = SurfaceInput::Kind::Button;
            e.input.index = uint8_t(SurfaceButton::TopRight);
            e.input.pressed = true;
            h.shell->surface(e, h.now += 5);
            e.input.pressed = false;
            h.shell->surface(e, h.now += 5);
        };
        const auto delete_on_its_pad = [&](House& h, const std::string& path) {
            no_samples(h);
            h.c().project_folder.clear();
            overview_open(h.c());
            int pad = -1;
            h.until("its pad", [&] { ProjectStore::View v; h.store->view(v); for (const auto& e : v.entries) if (e.path == path) pad = e.pad; return pad >= 0; });
            for (int n = 0; n < 2; ++n) overview_delete(h.c(), unsigned(pad)); // asked, and again
        };
        const auto first_gone = [&](House& h) { return h.c().project_path == third && !fs::exists(file) && !fs::exists(projects + "/K Audio"); };
        way("RENAME of the first project after SAVE AS", file, [&](House& h) { save_as(h); rename_first(h); },
            [&](House& h) { return first_gone(h) && fs::exists(projects + "/N Audio/" + audio_take_name(1)); });
        way("MOVE of the first project after SAVE AS", file, [&](House& h) { save_as(h); row(h, file); h.c().ui.move_open = true; h.c().ui.move_cursor = 0; press(h, SurfaceButton::WheelPush); },
            [&](House& h) { return first_gone(h) && fs::exists(projects + "/Set/K Audio/" + audio_take_name(1)); });
        way("DELETE of the first project after SAVE AS", file, [&](House& h) { save_as(h); delete_asked(h, file); }, first_gone);
        way("DELETE of the first project on its pad after SAVE AS", file, [&](House& h) { save_as(h); delete_on_its_pad(h, file); }, first_gone);
        // The take begins at that very moment, before the audio thread hears that it is not to: it is kept, and what it is in.
        const auto begun = [&](const std::string& what, const std::string& open, const std::function<void(House&)>& act, const std::string& kept, const std::string& folder) {
            again();
            House h(hw, card);
            h.open(open);
            if (open == other) load_sound(h.c().project.tracks[4], EngineKind::Audio, 0);
            armed(h, true);
            h.tone = 0.5;
            act(h);
            for (int n = 0; n < 2000 && h.host->audio_take().cued(); ++n) { fill(h); h.pass(); }
            h.until("it let go", [&] { return let_go(h); });
            passes(h, 60);
            const unsigned take = h.c().patterns.at[4][5].audio.take;
            say(take && fs::exists(projects + "/" + folder + "/" + audio_take_name(take)), what + " as the take begins: it is lost," + (new_takes().empty() ? " no file" : new_takes()));
            say(fs::exists(kept), what + " as the take begins: " + kept + " is not there, '" + h.notice() + "'");
        };
        begun("DELETE", other, [&](House& h) { fill(h); delete_asked(h, other); }, other, "L Audio");
        begun("DELETE on its pad", other, [&](House& h) { fill(h); delete_on_its_pad(h, other); }, other, "L Audio");
        begun("DELETE of the first project after SAVE AS", file, [&](House& h) { save_as(h); fill(h); delete_asked(h, file); }, file, "K Audio");
        begun("RENAME of the first project after SAVE AS", file, [&](House& h) { save_as(h); fill(h); rename_first(h); }, projects + "/N.mldp", "N Audio");
        // A project never saved, left as another one is being renamed: it is saved first, or nothing is left.
        for (const auto button : {SurfaceButton::TopMiddle, SurfaceButton::TopRight}) {
            again();
            House h(hw, card);
            h.open(file);
            h.c().new_project();
            h.until("a new one", [&] { return h.c().project_path.empty() && !h.shell->ui().loading; });
            h.rest();
            h.shell->ui().settings.autosave = true;
            h.c().project.tempo = 777;
            h.c().dirty = true;
            h.serving = true; // the card's thread is at something else
            h.store->rename(other, "N");
            h.shell->power_pressed();
            h.until("the Exit sheet", [&] { return h.shell->ui().exit_open; });
            press(h, button);
            passes(h, 10);
            const std::string what = button == SurfaceButton::TopRight ? "MPC APP" : "POWER OFF";
            say(!h.shell->leaving() && !h.shell->ui().exit_saved, what + " with a new project, as another is renamed: it goes before the card has it");
            h.serving = false;
            for (int n = 0; n < 600 && !(h.shell->leaving() || h.shell->ui().exit_saved); ++n) h.pass();
            say(h.shell->leaving() || h.shell->ui().exit_saved, what + " with a new project, as another is renamed: it does not go");
            auto p = std::make_unique<Project>();
            auto b = std::make_unique<PatternBank>();
            const std::string there = h.c().project_path;
            say(!there.empty() && fs::exists(there) && load_project(bytes_in(there), *p, *b).empty() && p->tempo == 777, what + " with a new project, as another is renamed: it is not on the card");
            say(fs::exists(projects + "/N.mldp") && !fs::exists(other), what + ": the other one is not renamed");
        }
        { // another project's name is none of its business: it stays armed
            again();
            House h(hw, card);
            h.open(file);
            armed(h);
            h.c().name_path = other;
            h.c().open_name(NameTarget::ProjectRename, "N", 31, false);
            h.c().finish_name();
            for (int n = 0; n < 600 && (!fs::exists(projects + "/N.mldp") || h.store->moving()); ++n) h.pass();
            passes(h, 20);
            say(fs::exists(projects + "/N.mldp"), "another project renamed with a take armed: '" + h.notice() + "'");
            say(h.c().ui.recording && h.host->audio_take().cued(), "another project renamed: the take is not armed any more");
        }
        { // counted in: refused from there on, and the take comes
            again();
            House h(hw, card);
            h.open(file);
            h.c().ui.track = 4;
            h.c().project.tracks[4].pattern = 5;
            h.host->send({Command::Type::Pattern, 4, 0, 0, 5});
            h.pass();
            CHECK(h.c().record_audio(4));
            say(!h.c().take_refuses(), "armed: '" + h.notice() + "'");
            h.host->send({Command::Type::Play, 1});
            h.until("the count-in", [&] { return h.host->count_in() != 0; });
            say(h.c().take_refuses() && h.notice() == "Still writing", "counted in: not refused");
            h.tone = 0.5;
            h.until("a take", [&] { return h.host->audio_take().running(); });
            passes(h, 40);
            say(h.c().take_refuses(), "a take running: not refused");
            end_take(h);
            say(h.c().patterns.at[4][5].audio.take == 5 && fs::exists(projects + "/K Audio/" + audio_take_name(5)), "counted in: no take");
        }
        if (!wrong.empty()) throw std::runtime_error("waiting:" + wrong);
    } else if (part == "pads") { // the Set Overview's pads: a list or a file not read to its end loses none
        for (const char* name : {"A", "B", "C", "D"}) { song(true); fs::rename(file, projects + "/" + name + ".mldp"); }
        song(true);
        const std::string kept = "9\tA.mldp\n4\tB.mldp\n30\tC.mldp\n2\tD.mldp\n17\tK.mldp\n";
        write_file(projects + "/.move-pads", kept);
        House h(hw, card);
        h.store->use_overview();
        auto pads = [&] { // as the card is listed again
            h.store->rescan();
            for (int n = 0; n < 20; ++n) h.pass();
            ProjectStore::View v;
            h.store->view(v);
            std::map<std::string, int> out;
            for (const auto& e : v.entries) if (e.kind != ProjectEntry::Kind::Folder) out[e.name] = e.pad;
            return out;
        };
        const std::map<std::string, int> all {{"A", 9}, {"B", 4}, {"C", 30}, {"D", 2}, {"K", 17}};
        CHECK(pads() == all);
        {
            CardFault fault;
            fault.folder = projects;
            const auto some = pads();
            CHECK(fault.hits() && some.size() < 5);
            for (const auto& [name, pad] : some) CHECK(all.at(name) == pad);
        }
        CHECK(bytes_of(projects + "/.move-pads") == kept && pads() == all);
        {
            CardFault fault;
            fault.file = projects + "/.move-pads";
            pads();
            h.store->remove(projects + "/D.mldp");
            for (int n = 0; n < 20; ++n) h.pass();
            CHECK(fault.hits());
        }
        CHECK(!fs::exists(projects + "/D.mldp") && bytes_of(projects + "/.move-pads") == kept);
        auto left = all;
        left.erase("D");
        CHECK(pads() == left && bytes_of(projects + "/.move-pads").find("D.mldp") == std::string::npos); // read whole: gone
    } else if (part == "copies") { // a sample's copy in the project's folder is one of it, not another's of that name
        auto wav = [&](const fs::path& path, float level, int days) {
            SampleData d;
            adopt(d, std::vector<float>(22050, level), std::vector<float>(22050, level), 44100);
            fs::create_directories(path.parent_path());
            CHECK(write_wav(path.string(), d).empty());
            fs::last_write_time(path, fs::file_time_type::clock::now() - std::chrono::hours(24 * days));
            return bytes_of(path);
        };
        song(true);
        const std::string kick = card + "/Packs/Kick.wav";
        const fs::path copy = projects + "/K Samples/Kick.wav";
        const auto sound = wav(kick, 0.3f, 30);
        auto named = [&](const std::string& path) { // the sample a project's file names
            auto p = std::make_unique<Project>();
            auto b = std::make_unique<PatternBank>();
            const auto bytes = bytes_of(path);
            CHECK(load_project({bytes.begin(), bytes.end()}, *p, *b).empty());
            return std::string(p->samples[0].path);
        };
        auto plays = [&](House& h, const std::string& path) { std::snprintf(h.c().project.samples.edit(0).path, sizeof(SampleRef::path), "%s", path.c_str()); };
        {
            House h(hw, card);
            h.open(file);
            h.save();
            CHECK(samples_folder_made(copy.parent_path().string()));
            wav(copy, 0.6f, 0); // left there by a save that kept it for an undo, or could not take it out
            plays(h, kick);
            h.save();
            CHECK(bytes_of(copy) == sound && named(file) == copy);
            // One that is of it is not written again.
            fs::last_write_time(copy, fs::file_time_type::clock::now() - std::chrono::hours(24));
            const auto date = fs::last_write_time(copy);
            h.save();
            CHECK(fs::last_write_time(copy) == date && bytes_of(copy) == sound && named(file) == copy);
        }
        // In a folder made by hand a file of the player's stays, and the project names its own where it is.
        const fs::path own = projects + "/H Samples/Kick.wav";
        const auto mine = wav(own, 0.8f, 0);
        House h(hw, card);
        h.open(file);
        plays(h, kick);
        h.c().save_project_to(projects + "/H.mldp");
        h.until("saved", [&] { return !h.c().file_save_out(); });
        CHECK(bytes_of(own) == mine && named(projects + "/H.mldp") == kick);
    } else if (part == "names") { // a take goes under a name surely free: not one the card cannot tell about
        const fs::path takes = card + "/Recorded";
        fs::create_directories(takes);
        for (const char* name : {"TAKE 1.wav", "RECALL 1.wav"}) fs::create_symlink(name, takes / name); // no end to it: exists() fails
        song(true);
        House h(hw, card);
        h.open(file);
        std::vector<int32_t> in(EngineHost::block * 2, 1 << 28);
        auto hears = [&](unsigned blocks) { for (unsigned n = 0; n < blocks; ++n) { h.host->render(h.audio.data(), EngineHost::block, 0.7f, in.data()); if (n % 16 == 0) h.library->service(hw); } };
        auto lands = [&](unsigned slot, const std::string& name) {
            h.until(name.c_str(), [&] { return h.library->slot(slot).path == (takes / (name + ".wav")).string(); });
            CHECK(fs::is_regular_file(takes / (name + ".wav")));
        };
        h.host->send({Command::Type::RecordArm, uint8_t(InputSource::Mic), 0, 5, -96});
        hears(200);
        h.host->send({Command::Type::RecordStop});
        lands(5, "TAKE 2");
        RecallOptions whole;
        whole.grab = 2;
        CHECK(h.library->recall(6, whole));
        lands(6, "RECALL 2");
    } else if (part == "threads") { // the threads a print's plug-in starts wait for all others: none that was there does
        song(false);
        auto idle = [] {
            unsigned n = 0;
            for (const auto& t : fs::directory_iterator("/proc/self/task")) n += sched_getscheduler(std::atoi(t.path().filename().c_str())) == SCHED_IDLE;
            return n;
        };
        House h(hw, card);
        h.open(file);
        const auto before = idle();
        CardFault fault;
        fault.folder = "/proc/" + std::to_string(::getpid()) + "/task";
        fault.times = 1;
        h.freeze();
        CHECK(h.plays() && fault.hits() == 1);
        CHECK(idle() <= before + 1); // the print's own
    } else if (part == "stock") { // the MPC's own projects (app_profile stock_projects): the temp project's samples
        const fs::path temp = "/data/TempProjects", data = temp / "Temp-Project_[ProjectData]", made = fs::path(top) / "factory", first = made / data.filename();
        const bool data_made = !fs::exists("/data");
        bool ours = false; // the app's own checks have a test there too
        for (int n = 0; ::geteuid() == 0 && n < 600 && !(ours = fs::create_directories(temp)); ++n) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (!ours) { std::printf("prints-stock not run: not in a container\n"); return; }
        auto wav = [&](const fs::path& path, float level) {
            SampleData d;
            adopt(d, std::vector<float>(2205, level), std::vector<float>(2205, level), 44100);
            fs::create_directories(path.parent_path());
            CHECK(write_wav(path.string(), d).empty());
            return bytes_of(path);
        };
        song(true);
        {
            auto p = std::make_unique<Project>();
            auto b = std::make_unique<PatternBank>();
            const auto bytes = bytes_of(file);
            Mpc3Export report;
            CHECK(load_project({bytes.begin(), bytes.end()}, *p, *b).empty() && export_mpc3_project(*p, *b, projects, "Stock", report).empty());
        }
        const fs::path stock = projects + "/Stock.xpj", own = projects + "/Stock_[ProjectData]";
        for (const char* name : {"Kick.wav", "Kick001.wav", "Kick002.wav"}) wav(own / name, 0.2f);
        const auto kick = wav(card + "/Packs/Kick.wav", 0.7f);
        fs::create_directories(first);
        fs::copy(own, first);
        fs::copy_file(stock, made / "Temp-Project.xpj");
        const auto profile = app_profile();
        app_profile().stock_projects = true;
        static std::string from;
        app_profile().factory_temp = (from = made.string()).c_str();
        auto count = [](const fs::path& folder) { return std::distance(fs::directory_iterator(folder), fs::directory_iterator()); };
        { // the factory's copied short: not taken for whole, and copied again at the next start
            CardFault fault;
            fault.folder = first.string();
            House h(hw, card);
            CHECK(fault.hits() && !fs::exists(temp / "Temp-Project.xpj"));
        }
        {
            House h(hw, card);
            CHECK(fs::exists(temp / "Temp-Project.xpj") && count(data) == count(own));
            auto said = [&] { ProjectStore::View v; h.store->view(v); return v.message; };
            {
                CardFault fault;
                fault.folder = own.string();
                h.open(stock.string());
                CHECK(fault.hits() && said() == "Could not copy the samples"); // of the project just opened
            }
            h.open(stock.string());
            CHECK(count(data) == count(own) && said().empty());
            // One put on a pad: under a name no file there has, those the list lacks too.
            h.c().project.samples.edit(1) = h.c().project.samples[0];
            std::snprintf(h.c().project.samples.edit(1).path, sizeof(SampleRef::path), "%s/Packs/Kick.wav", card.c_str());
            h.c().project.tracks[0].pads[0].sample = 1;
            {
                CardFault fault;
                fault.folder = data.string();
                h.c().autosave_temp();
                for (int n = 0; n < 100; ++n) h.pass();
                CHECK(fault.hits());
            }
            CHECK(fs::exists(data / "Kick003.wav") && bytes_of(data / "Kick003.wav") == kick);
            for (const char* name : {"Kick.wav", "Kick001.wav", "Kick002.wav"}) CHECK(bytes_of(data / name) == bytes_of(own / name));
        }
        { // "Sample not found": the load ends too where another question takes its place, and as the card is gone at RESOLVE
            House h(hw, card);
            h.open(file);
            fs::rename(own, projects + "/away");
            std::string wrong;
            for (const std::string how : {"ABORT", "another question", "RESOLVE with no card"}) {
                const auto root = [&] { ProjectStore::View v; h.store->view(v); return v.root; };
                h.store->load(stock.string());
                h.until("the question", [&] { return h.shell->ui().ask == UiState::Ask::MissingSamples; });
                CHECK(h.store->loading(h.c().load_ended));
                if (how == "ABORT") ask_button(h.c(), SurfaceButton::TopLeft);
                else if (how == "another question") ask(h.c(), UiState::Ask::ResetSettings, 0);
                else {
                    unsetenv("MELODEE_PROJECTS");
                    h.until("no card", [&] { return root().empty(); });
                    ask_button(h.c(), SurfaceButton::TopRight);
                }
                for (int n = 0; n < 40; ++n) h.pass();
                if (h.store->loading(h.c().load_ended)) wrong += "\n  " + how + ": it still loads";
                h.shell->ui().ask = UiState::Ask::None;
            }
            setenv("MELODEE_PROJECTS", projects.c_str(), 1);
            if (!wrong.empty()) throw std::runtime_error("a load whose samples are missing:" + wrong);
        }
        app_profile() = profile;
        fs::remove_all(temp);
        if (data_made) fs::remove("/data");
    } else if (part.rfind("model", 0) == 0) { // prints-model-SEED-STEPS
        unsigned seed = 0, steps = 0;
        CHECK(std::sscanf(part.c_str(), "model-%u-%u", &seed, &steps) == 2);
        tracks = 4;
        clips = 2;
        swung = true;
        song(true);
        PrintModel<House> model {top, projects, [&] { return std::make_unique<House>(hw, card); }, away, seed};
        model.run(steps);
    } else if (part.rfind("audio", 0) == 0) { // prints-audio-SEED-STEPS: takes and samples, through what saves and the card do
        using Model = AudioModel<House>;
        unsigned seed = 0, steps = 0;
        CHECK(std::sscanf(part.c_str(), "audio-%u-%u", &seed, &steps) == 2);
        const auto one = [&](unsigned n) { return card + "/Samples/" + char('A' + n) + "/Long.wav"; };
        for (unsigned n = 0; n < 3; ++n) {
            SampleData d;
            std::vector<float> x(22050);
            for (size_t i = 0; i < x.size(); ++i) x[i] = float(Model::sample_level(n) * std::sin(6.283185307 * double(i) / 64));
            adopt(d, std::vector<float>(x), std::vector<float>(x), 44100);
            fs::create_directories(fs::path(one(n)).parent_path());
            CHECK(write_wav(one(n), d).empty());
        }
        auto p = std::make_unique<Project>();
        auto b = std::make_unique<PatternBank>();
        Model::fill(*p, *b, one(0));
        const auto bytes = save_project(*p, *b);
        std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        Model model {projects, one, [&] { auto h = std::make_unique<House>(hw, card); h->open(file); return h; }, seed};
        model.saved["K"];
        model.run(steps);
    } else CHECK(false);
    std::printf("prints-%s ok\n", part.c_str());
}

// The sample library already holds the short stereo kick. The first hit must fill a clean
// pad delay, and a last-tick hit must get past the pad Limiter before the track Echo repeats.
static void pad_print_wavs(const std::string& card, const std::string& sample, SampleLibrary& library) {
    PrintEngine printer(&library);
    auto run = [&](bool lookahead, unsigned bars, PrintTail tail) {
        PrintJob job;
        job.card_top = card; job.project_path = (fs::path(card) / "pad.mldp").string();
        job.patterns = {0}; job.tap = PrintTap::PostFx; job.tail = tail;
        job.project = std::make_unique<Project>(); job.bank = std::make_unique<PatternBank>();
        job.project->tempo = 1200;
        auto& track = job.project->tracks[0];
        load_sound(track, EngineKind::Sampler, 0);
        track.pads[0].sample = 0; track.pads[0].play = PadPlay::OneShot;
        auto& ref = job.project->samples.edit(0);
        std::snprintf(ref.path, sizeof(ref.path), "%s", sample.c_str()); ref.frames = 128;
        const EffectSlot echo {uint8_t(EffectKind::Echo), false, {60, 0, 100, 60, 9, 0}};
        auto& pad = track.pad_fx.at[0].slots[0];
        if (lookahead) {
            pad = {uint8_t(EffectKind::Limiter), false, {0, 30, 10, 0, 0, 0}};
            track.fx.slots[0] = echo;
        } else pad = echo;
        auto& pattern = job.bank->at[0][0]; pattern.length = bars * job.project->bar_ticks();
        Step step; step.notes[0] = {sampler_first_note, 110}; pattern.set_step(0, step);
        if (lookahead) { pattern.events[0].tick = job.project->bar_ticks() - 1; pattern.events[0].length = 1; }
        return print_wav(printer, std::move(job));
    };
    for (bool lookahead : {false, true}) {
        auto ring = run(lookahead, 1, PrintTail::Ring);
        auto longer = run(lookahead, 2, PrintTail::Cut);
        CHECK(ring.frames < longer.frames);
        CHECK(*std::max_element(ring.left.begin(), ring.left.end()) > 0.05f);
        CHECK(std::equal(ring.left.begin(), ring.left.end(), longer.left.begin()));
        CHECK(std::equal(ring.right.begin(), ring.right.end(), longer.right.begin()));
        CHECK(std::all_of(longer.left.begin() + ring.frames, longer.left.end(), [](float v) { return v == 0; }));
        CHECK(std::all_of(longer.right.begin() + ring.frames, longer.right.end(), [](float v) { return v == 0; }));
    }
}

// Compare the worker's WAV to the full engine, including when Motion enables every Limiter after playback starts.
static void automated_limiter_wav(const std::string& card, const std::string& sample, SampleLibrary& library) {
    PrintJob job;
    job.card_top = card; job.project_path = (fs::path(card) / "motion.mldp").string();
    job.patterns = {0}; job.tap = PrintTap::PostFx; job.tail = PrintTail::Cut;
    job.project = std::make_unique<Project>(); job.bank = std::make_unique<PatternBank>();
    auto& tr = job.project->tracks[0]; load_sound(tr, EngineKind::Sampler, 0);
    tr.pads[0].sample = 0; tr.pads[0].play = PadPlay::OneShot;
    auto& ref = job.project->samples.edit(0);
    std::snprintf(ref.path, sizeof(ref.path), "%s", sample.c_str()); ref.frames = 128;
    auto& pat = job.bank->at[0][0]; pat.length = job.project->bar_ticks();
    Step note; note.notes[0] = {sampler_first_note, 110}; pat.set_step(8, note);
    for (unsigned i = 0; i < track_slots; ++i) {
        tr.fx.slots[i] = {uint8_t(EffectKind::Limiter), false, {0, 30, 0, 0, 0, 0}};
        MotionPoint motion; motion.tick = 2 * sixteenth_ticks; motion.param = motion_fx_param(i, 2); motion.value = 10;
        pat.write_motion(motion);
    }
    print_project(*job.project, *job.bank, 0, 0);
    auto host = std::make_unique<EngineHost>();
    host->set_audio_format(dsp::sample_rate(), EngineHost::block);
    host->load(*job.project, *job.bank);
    auto inputs = library.hold_samples();
    CHECK(inputs[0] && host->offer_sample(0, inputs[0]));
    std::array<int32_t, 2 * EngineHost::block> idle {};
    host->render(idle.data(), EngineHost::block, 1.0f);
    const auto expected = render_print(*host, 0, pat.length, job.tap, job.tail, [] { return true; });
    library.release_samples();
    PrintEngine printer(&library);
    const auto wav = print_wav(printer, std::move(job));
    CHECK(expected.error.empty() && *std::max_element(wav.left.begin(), wav.left.end()) > 0.05f);
    CHECK(wav.left == expected.left && wav.right == expected.right);
}

// A budget shared by inactive launch points and the pager's active read windows.
static size_t locked_bytes, lock_limit;
static bool budget_pin(const void*, size_t bytes, bool lock) {
    if (lock) {
        if (locked_bytes + bytes > lock_limit) return false;
        locked_bytes += bytes;
    } else {
        CHECK(bytes <= locked_bytes);
        locked_bytes -= bytes;
    }
    return true;
}

static void freeze_ring_wavs(const std::string& card, const std::string& plugin, unsigned count, unsigned rate, unsigned budget_mib) {
    dsp::device_rate.store(rate);
    lock_limit = size_t(budget_mib) << 20;
    StreamPager pager(budget_pin);
    PrintEngine printer(nullptr); printer.set_pager(&pager);
    PrintJob job;
    job.card_top = card; job.project_path = (fs::path(card) / "freeze.mldp").string();
    job.freeze = true; job.tap = PrintTap::PostFx; job.tail = PrintTail::Ring;
    job.project = std::make_unique<Project>(); job.bank = std::make_unique<PatternBank>();
    job.project->tempo = 1200; job.project->signature = 0; // 1/4
    auto& track = job.project->tracks[0]; load_sound(track, EngineKind::Plugin, 0); track.plugin = 0;
    std::snprintf(job.project->plugins[0].path, sizeof(PluginRef::path), "%s", plugin.c_str());
    track.fx.slots[0] = {uint8_t(EffectKind::Echo), false, {60, 0, 100, 60, 13, 0}};
    track.fx.slots[1] = {uint8_t(EffectKind::Spring), false, {250, 25, 100, 70, 60, 120}};
    for (uint8_t p = 0; p < count; ++p) {
        auto& pattern = job.bank->at[0][p]; pattern.length = job.project->bar_ticks();
        Step step; step.notes[0] = {uint8_t(60 + p), 110}; pattern.set_step(0, step);
        job.patterns.push_back(p);
    }
    // All fixtures print stereo tails longer than a second and have no other bar lines.
    const size_t head_chunks = (2 * rate + stream_chunk - 1) / stream_chunk;
    if (count * head_chunks * stream_chunk_bytes > lock_limit) {
        // The launch points alone exceed the budget. Exercise the sheet's freeze path through to its notice.
        auto host = std::make_unique<EngineHost>();
        auto shell = std::make_unique<Shell>(*host);
        shell->set_printer(&printer);
        auto& context = shell->context();
        context.project = *job.project; context.patterns = *job.bank; context.project_path = job.project_path;
        Context::PrintAsk ask; ask.all = true; ask.deep = true; ask.tail = PrintTail::Ring;
        context.freeze(ask);
        CHECK(!context.frozen(0));
        context.print_tick();
        const auto deadline = std::chrono::steady_clock::now() + patience;
        while (printer.busy() && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        CHECK(!printer.busy());
        context.print_tick();
        // Notices are three words since Melodee 0.16 (N9-A): the why goes to the print log.
        CHECK(std::string(shell->ui().notice) == "T1 not frozen" && printer.status().find("cannot hold") != std::string::npos);
        CHECK(!context.frozen(0) && !context.plugins_asleep() && !host->frozen_tracks());
        return;
    }
    run_job(printer, std::move(job));
    FreezeReady ready;
    CHECK(printer.take_ready(ready) && ready.error.empty() && ready.pack);
    std::unique_ptr<FreezePack> pack(ready.pack);
    CHECK(pack->owned.size() == count);
    PrintPlayer player; player.set_pager(&pager);
    // The first audible repeat arrives several launches later. The tail voices must each
    // retain their stream through the seam and release it even when playback is cut.
    // Leave the kit pager fully occupied. Ring overlaps have their own preallocated cursors.
    float sample = 0;
    ZonePart live;
    live.left = live.right = &sample; live.total = 1; live.pins.resize(1);
    std::array<int, StreamPager::stream_count> live_streams;
    for (int& stream : live_streams) {
        stream = pager.open(live, 0, false, 1, 0);
        CHECK(stream >= 0);
    }
    while (pager.pump()) {}
    const size_t launch_bytes = locked_bytes;
    float peak = 0;
    std::vector<PrintClip*> launched;
    for (unsigned n = 0; n < count + 14; ++n) {
        auto& clip = *pack->clips[n < count ? n : 0];
        launched.push_back(&clip);
        player.follow(&clip, 0, 0, clip.pass, float(clip.rate));
        for (unsigned at = 0; at < clip.pass; at += 128) {
            while (pager.pump()) {}
            float l[128] {}, r[128] {};
            unsigned frames = std::min(128u, clip.pass - at);
            player.render(l, r, frames);
            for (unsigned k = 0; k < frames; ++k) {
                float expected_l = 0, expected_r = 0;
                for (unsigned age = 0; age < launched.size(); ++age) {
                    const auto& source = *launched[n - age];
                    const unsigned frame = age * clip.pass + at + k;
                    if (frame >= source.frames) continue;
                    expected_l += source.data()[2 * frame];
                    expected_r += source.data()[2 * frame + 1];
                }
                CHECK(l[k] == expected_l && r[k] == expected_r);
                peak = std::max(peak, std::fabs(l[k]));
            }
        }
    }
    CHECK(peak > 0.1f && player.underruns == 0 && player.waits == 0);
    player.cut_all();
    while (pager.pump()) {}
    CHECK(locked_bytes == launch_bytes);
    for (int stream : live_streams) pager.close(stream);
    while (pager.pump()) {}
}

// Through the real Print sheet, print worker, audio command queue and render callback.
static void freeze_transitions(const std::string& card, const std::string& plugin, const std::string& mode) {
    constexpr unsigned rate = 48000, block = EngineHost::block;
    const bool memory = mode == "freeze-replace";
    const bool pattern_tempo = mode == "deep-freeze-empty-pattern-tempo";
    const bool empty_handoff = pattern_tempo || mode == "deep-freeze-empty-steady" || mode == "deep-freeze-empty-new-tempo";
    const bool change_tempo = mode == "deep-freeze-tempo" || mode == "deep-freeze-tempo-replace" || mode == "deep-freeze-empty-new-tempo";
    const bool other_lead = mode.rfind("deep-freeze-lead-", 0) == 0;
    const bool switched_off = mode == "deep-freeze-lead-off-stale" || mode == "deep-freeze-lead-off-compatible";
    const bool stale_launch = mode == "deep-freeze-lead-playing-stale" || mode == "deep-freeze-lead-off-stale";
    const bool reject = change_tempo || stale_launch || mode == "deep-freeze-lead-playing-clock-mismatch";
    const bool active_lead = mode == "deep-freeze-active-lead";
    const bool reload_fails = mode == "deep-freeze-active-reload-fails";
    const bool clock_reverts = mode == "deep-freeze-active-clock-reverts";
    const bool active_clock = active_lead || reload_fails || clock_reverts || mode == "deep-freeze-active-tempo";
    const bool unload_grace = mode == "deep-freeze-unload-grace";
    const bool short_bar = change_tempo || empty_handoff || other_lead || active_clock || unload_grace;
    const bool deep = short_bar || mode == "deep-freeze-live" || mode == "deep-freeze-replace";
    const bool prior_freeze = mode == "deep-freeze-replace" || mode == "deep-freeze-tempo-replace";
    const bool steady_freeze = mode == "freeze-steady"; // the live plug-in's steady_time while its print plays
    if (memory) {
        struct rlimit limit {};
        CHECK(getrlimit(RLIMIT_MEMLOCK, &limit) == 0 && limit.rlim_max >= 8 * 1024 * 1024);
        limit.rlim_cur = 8 * 1024 * 1024;
        CHECK(setrlimit(RLIMIT_MEMLOCK, &limit) == 0);
    }

    dsp::device_rate.store(rate);
    auto host = std::make_unique<EngineHost>();
    host->set_render_threads(0);
    auto rack = std::make_unique<PluginRack>(*host);
    rack->set_card(card);
    auto printer = std::make_unique<PrintEngine>(nullptr);
    printer->set_pager(&host->streams());
    auto shell = std::make_unique<Shell>(*host);
    shell->set_printer(printer.get());
    if (deep || steady_freeze) shell->set_plugins(rack.get());
    auto& c = shell->context();
    c.project_path = (fs::path(card) / (mode + ".mldp")).string();
    c.now = 1000;
    c.project.tempo = deep && !short_bar ? 300 : 1200;
    c.project.signature = short_bar ? common_time : deep ? 8 : 0; // 9/4 at 30 BPM is an 18-second bar
    if (pattern_tempo) {
        c.project.seq_tempo = true;
        c.project.pattern_tempo[0] = 1260;
        c.project.pattern_tempo[1] = 1320;
    }
    if (other_lead) {
        c.project.seq_tempo = true;
        c.project.pattern_tempo[0] = stale_launch ? 1200 : 1260;
        c.project.pattern_tempo[1] = 1200;
        load_sound(c.project.tracks[1], EngineKind::Sampler, 0); // quiet track that can take the tempo lead
    }
    if (active_lead) {
        c.project.seq_tempo = true;
        c.project.pattern_tempo[0] = 1200;
        c.project.pattern_tempo[1] = 1140;
        load_sound(c.project.tracks[1], EngineKind::Sampler, 0);
    }
    auto& track = c.project.tracks[0];
    load_sound(track, EngineKind::Plugin, 0);
    track.plugin = 0;
    std::snprintf(c.project.plugins[0].path, sizeof(PluginRef::path), "%s", plugin.c_str());
    if (memory) {
        track.fx.slots[0] = {uint8_t(EffectKind::Echo), false, {60, 0, 100, 60, 13, 0}};
        track.fx.slots[1] = {uint8_t(EffectKind::Spring), false, {250, 25, 100, 70, 60, 120}};
    }
    const unsigned count = memory ? 24 : prior_freeze || pattern_tempo ? 2 : 1;
    for (unsigned p = 0; p < count; ++p) {
        auto& pattern = c.patterns.at[0][p];
        pattern.length = c.project.bar_ticks() * (clock_reverts ? 4 : 1);
        const unsigned steps = deep && !unload_grace ? pattern.length / sixteenth_ticks : 1;
        for (unsigned i = 0; i < steps; ++i) {
            Step note;
            note.notes[0] = {uint8_t(60 + p), 110};
            note.length = deep ? 2 : 1;
            if (unload_grace) note.length = 12; // a single note should sustain through the tempo change
            pattern.set_step(i, note);
        }
    }
    constexpr unsigned audio_track = 4;
    if (mode == "freeze-rate") { // an audio track with a second's take beside the frozen one
        fs::create_directories(c.takes_folder());
        SampleData take;
        take.rate = rate;
        take.frames = rate;
        take.left.resize(rate);
        for (unsigned i = 0; i < rate; ++i) take.left[i] = 0.5f * std::sin(float(i) * 0.05f);
        take.right = take.left;
        CHECK(write_wav(c.takes_folder() + "/" + audio_take_name(1), take).empty());
        load_sound(c.project.tracks[audio_track], EngineKind::Audio, 0);
        AudioRegion region;
        region.take = 1;
        region.frames = region.take_frames = uint32_t(dsp::model_rate);
        region.tempo = c.project.tempo;
        c.patterns.at[audio_track][0].audio = region;
    }
    host->load(c.project, c.patterns);
    host->set_audio_format(rate, block);
    host->streams().start();
    std::array<int32_t, block * 2> audio {};
    auto render = [&] { host->render(audio.data(), block, 0.7f); };
    auto prepare = [&](uint64_t picks, bool unload = false) {
        c.open_print_sheet();
        auto& sheet = shell->ui().print_sheet;
        sheet.picks[0] = picks;
        sheet.tail = memory || active_lead ? PrintTail::Ring : PrintTail::Loop;
        c.print_sheet_go(unload);
        CHECK(sheet.printing);
        c.print_tick();
        auto until = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (printer->busy() && std::chrono::steady_clock::now() < until)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        CHECK(!printer->busy());
    };
    auto deliver = [&] { c.print_tick(); render(); };
    auto selected = [&](uint64_t mask) {
        c.print_tick(); // read the engine's confirmation
        CHECK(c.frozen(0) && (host->frozen_tracks() & 1));
        CHECK(c.prints.freeze[0].patterns[0] == mask);
    };

    if (mode == "freeze-take") {
        // A track frozen while Seq Record is on: what the take wrote is kept as one undo step, the print holds it, and
        // the take's end asks nothing.
        c.play();
        for (unsigned i = 0; i < 32; ++i) render();
        auto& pattern = c.patterns.at[0][0];
        const Pattern before = pattern;
        const size_t steps = c.edits.size();
        c.set_recording(true);
        c.key(78, 110, true);
        for (unsigned i = 0; i < 40; ++i) render();
        c.key(78, 0, false);
        const Pattern taken = pattern;
        CHECK(taken != before);
        prepare(1);
        CHECK(pattern == taken && c.edits.size() == steps + 1);
        c.set_mute(0, true); // its mute is no point of a clip the prints have already taken
        c.set_mute(0, false);
        CHECK(pattern == taken);
        deliver();
        for (unsigned i = 0; i < 5 * rate / block && !(host->frozen_tracks() & 1); ++i) render(); // to the next bar
        c.print_tick();
        CHECK(c.frozen(0));
        c.set_recording(false);
        CHECK(pattern == taken && c.edits.size() == steps + 1);
        CHECK(shell->ui().ask == UiState::Ask::None);
        c.unfreeze(0);
        render();
        c.print_tick();
        c.undo();
        CHECK(pattern == before);
        c.redo();
        CHECK(pattern == taken);
        // A clip's length turned just before its freeze (SEQ held, SAMPLE RECORD, its pad): kept as well.
        c.open(PageId::Stage);
        c.touch_scope(UndoScope {UndoScope::Kind::Pattern, 0, 0}, 1);
        CHECK(c.gesture.edit != nullptr);
        pattern.length *= 2;
        const Pattern longer = pattern;
        prepare(1);
        c.close_gesture();
        CHECK(pattern == longer && shell->ui().ask == UiState::Ask::None && c.edits.size() == steps + 2);
        c.print_sheet_cancel();
        c.unfreeze(0);
        render();
        c.print_tick();
        c.undo();
        CHECK(pattern == taken);
        // A step put in by a pad still held as a take begins is a step of its own before it.
        c.open(PageId::Roll);
        c.open_hold(0);
        CHECK(c.hold.edit != nullptr);
        Step note;
        note.notes[0] = {72, 110};
        note.length = 1;
        pattern.set_step(9, note);
        const Pattern stepped = pattern;
        c.set_recording(true);
        c.close_hold(0);
        c.set_recording(false);
        CHECK(pattern == stepped && c.edits.size() == steps + 2);
        c.undo();
        CHECK(pattern == taken);
        // A freeze refused for want of notes, in a take of Motion alone: nothing is kept, and the take is one step.
        pattern.events.clear();
        c.sync_pattern(0, 0);
        const Pattern bare = pattern;
        const size_t before_take = c.edits.size();
        c.set_recording(true);
        c.record_motion(motion_wheel, 35);
        for (unsigned i = 0; i < 40; ++i) render();
        CHECK(!pattern.motion.empty() && pattern.events.empty());
        Context::PrintAsk ask;
        ask.mode = Context::PrintAsk::Freeze;
        CHECK(!c.freeze(ask) && !c.freeze_pending(0) && c.edits.size() == before_take);
        for (unsigned i = 0; i < 40; ++i) render();
        c.record_motion(motion_wheel, 90);
        c.set_recording(false);
        CHECK(c.edits.size() == before_take + 1);
        c.undo();
        CHECK(pattern == bare);
    } else if (mode == "freeze-rate") {
        // Another sample rate (Settings > AUDIO): the engine lets go of prints and takes with the rate they were read
        // at. The frozen track, the deep-frozen one and the audio track sound again by themselves.
        auto pass = [&] {
            c.print_tick();
            render();
            std::this_thread::sleep_for(std::chrono::microseconds(500));
            ++c.now;
        };
        auto heard = [&](unsigned t) { // over two bars, from the top
            CHECK(host->send({Command::Type::Play}));
            float peak = 0;
            for (unsigned i = 0; i < 4 * rate / block; ++i) { pass(); peak = std::max(peak, host->meter(t)); }
            CHECK(host->send({Command::Type::Stop}));
            for (unsigned i = 0; i < 64; ++i) pass();
            return peak;
        };
        for (const bool unload : {false, true}) {
            for (unsigned i = 0; i < 200; ++i) pass();
            prepare(1, unload);
            deliver();
            selected(1);
            CHECK(c.deep(0) == unload);
            const float print = heard(0), take = heard(audio_track);
            CHECK(print > 0.01f && take > 0.1f);
            for (const unsigned next : {44100u, rate}) {
                host->set_audio_format(next, block);
                CHECK(c.reformat());
                for (unsigned i = 0; i < 8000 && !((host->frozen_tracks() & 1) && !c.freeze_pending(0)); ++i) pass();
                CHECK((host->frozen_tracks() & 1) && c.frozen(0) && c.deep(0) == unload);
                for (unsigned i = 0; i < 200; ++i) pass();
                CHECK(std::fabs(heard(0) - print) < 0.1f * print);
                CHECK(std::fabs(heard(audio_track) - take) < 0.1f * take);
            }
            // Asked for as the rate changes, and not playing yet: it is frozen all the same.
            c.unfreeze(0);
            for (unsigned i = 0; i < 8000 && (c.frozen(0) || (host->frozen_tracks() & 1)); ++i) pass(); // a deep one's plug-in opens first
            CHECK(!c.frozen(0) && !(host->frozen_tracks() & 1));
            prepare(1, unload);
            c.print_tick();
            CHECK(c.freeze_pending(0));
            host->set_audio_format(44100, block);
            CHECK(c.reformat());
            for (unsigned i = 0; i < 8000 && !c.frozen(0); ++i) pass();
            CHECK(c.frozen(0) && c.deep(0) == unload && (host->frozen_tracks() & 1));
            host->set_audio_format(rate, block);
            CHECK(c.reformat());
            for (unsigned i = 0; i < 8000 && c.freeze_pending(0); ++i) pass();
            CHECK(c.frozen(0) && (host->frozen_tracks() & 1));
            c.unfreeze(0);
            for (unsigned i = 0; i < 64; ++i) pass();
        }
    } else if (mode == "freeze-recording") {
        c.play();
        for (unsigned i = 0; i < 32; ++i) render();
        CHECK(host->playing() && host->position_of(0) >= 0);
        auto& pattern = c.patterns.at[0][0];
        c.set_recording(true);
        c.key(78, 110, true);
        for (unsigned i = 0; i < 80; ++i) render();
        const Pattern original = pattern;
        prepare(1);
        c.key(78, 0, false); // a note held before the snapshot cannot change length after it
        auto overdub = [&](int key) {
            c.key(key, 110, true);
            c.key(key, 0, false);
            c.record_motion(motion_wheel, 35);
        };
        overdub(79);
        CHECK(pattern == original); // the worker has already copied this pattern
        deliver();
        CHECK(!(host->frozen_tracks() & 1)); // sent, still waiting for its bar
        overdub(80);
        CHECK(pattern == original);
        c.unfreeze(0);
        render();
        c.print_tick();
        overdub(81);
        CHECK(pattern.events.size() == original.events.size() + 1 && !pattern.motion.empty());
        c.set_recording(false);
        for (unsigned i = 0; i < rate / block; ++i) render();
        CHECK(!c.frozen(0) && !(host->frozen_tracks() & 1));
    } else if (memory) {
        const uint64_t initial = (uint64_t{1} << 16) - 1, smaller = (uint64_t{1} << 15) - 1;
        prepare(initial);
        deliver();
        selected(initial);
        prepare(smaller);
        deliver();
        selected(smaller); // remapping the retained heads would exceed 8 MiB
        prepare((uint64_t{1} << count) - 1);
        deliver();
        selected(smaller); // 24 independent heads cannot fit even with reuse
        // Notices are three words since Melodee 0.16 (N9-A): the why goes to the print log.
        CHECK(std::string(shell->ui().notice) == "T1 print kept");
        CHECK(printer->status().find("kept its print: cannot hold") != std::string::npos);
        // Finish disposing of retired packs before driving the pager on this thread. The
        // accelerated render can then test the lock limit independently of host scheduling.
        shell->set_printer(nullptr);
        printer.reset();
        host->streams().stop();
        CHECK(host->send({Command::Type::Play}));
        bool sounded = false;
        // This fully wet Echo/Spring fixture first sounds several pattern passes later.
        for (unsigned i = 0; i < 8 * rate / block; ++i) {
            while (host->streams().pump()) {}
            render();
            sounded |= std::any_of(audio.begin(), audio.end(), [](int32_t v) { return v != 0; });
        }
        CHECK(host->printing_tracks() & 1);
        CHECK(sounded);
        CHECK(host->print_waits() == 0 && host->print_underruns() == 0);
    } else if (steady_freeze) {
        // Track 1 frozen and stopped: once its engine has been quiet a second it sleeps, its print in its place, and its
        // plug-in is not run. Time passes for the plug-in all the same: when a hand wakes the engine, its steady_time
        // has counted at least the blocks it was not run for (frozen_transitions' fixture keeps it, MELODEE_TEST_CLOCK).
        for (unsigned i = 0; i < 1500 && (i < 30 || rack->status(0) != PluginStatus::Ready); ++i) {
            c.plugins_tick(++c.now);
            render();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        CHECK(rack->status(0) == PluginStatus::Ready);
        struct Clock { int calls; double steady, frames; };
        auto clock = [&] {
            auto bytes = rack->state(0);
            CHECK(bytes.size() == 4 + 15 * sizeof(double));
            std::array<double, 15> v;
            std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
            return Clock {int(v[5]), v[6], v[7]};
        };
        prepare(1);
        deliver();
        selected(1);
        auto step = [&] { c.plugins_tick(++c.now); render(); };
        for (unsigned i = 0; i < 4 * rate / block && !(host->sleeping_tracks() & 1); ++i) step();
        CHECK(host->sleeping_tracks() & 1);
        const auto before = clock();
        constexpr unsigned quiet_blocks = 1000;
        for (unsigned i = 0; i < quiet_blocks; ++i) step();
        CHECK(clock().calls == before.calls && (host->sleeping_tracks() & 1));
        c.key(72, 110, true); // a hand wakes its engine
        for (unsigned i = 0; i < 8 && clock().calls == before.calls; ++i) step();
        const auto woken = clock();
        CHECK(woken.calls > before.calls);
        CHECK(woken.steady - before.steady - before.frames >= double(quiet_blocks) * block);
        c.key(72, 0, false);
    } else if (deep) {
        // An ordinary pack that covers only pattern 2 leaves pattern 1 playing live. Its
        // frozen bit must never count as acknowledgment of the requested deep freeze.
        for (unsigned i = 0; i < 1500 && (i < 30 || rack->status(0) != PluginStatus::Ready); ++i) {
            c.plugins_tick(++c.now);
            render();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        CHECK(rack->status(0) == PluginStatus::Ready);
        if (prior_freeze) {
            prepare(2);
            deliver();
            selected(2);
        }
        constexpr unsigned empty = 2;
        if (unload_grace) {
            CHECK(c.patterns.at[0][empty].empty());
            c.launch(0, empty, LaunchAt::NextBar);
            render();
            CHECK(host->pattern_of(0) == empty);
        }
        CHECK(host->send({Command::Type::Play}));
        for (unsigned i = 0; i < 96; ++i) render(); // ask in the body of the bar
        const auto previous = host->active_freeze_serial(0);
        prepare(1, true);
        deliver();
        CHECK(!c.deep(0) && !(host->printing_tracks() & 1));
        if (unload_grace) {
            c.launch(0, 0, LaunchAt::NextBar); // the print wins the first note of the filled pattern at the handoff bar
            for (unsigned n = 0; n < 4 * rate / block && !(host->printing_tracks() & 1); ++n) render();
            CHECK(host->pattern_of(0) == 0 && (host->printing_tracks() & 1));
            c.print_tick();
            CHECK(c.deep(0) && (c.deep_hold & 1));
            CHECK(rack->status(0) == PluginStatus::Ready && !rack->asleep(0));

            for (unsigned n = 0; n < 24; ++n) render(); // move past the first note-on while the plug-in is still held
            const auto audible = [&] { return std::any_of(audio.begin(), audio.end(), [](int32_t v) { return v != 0; }); };
            CHECK(host->position_of(0) > 2 && audible());
            c.set_tempo(1260);

            const uint32_t since = c.now;
            bool went_live = false;
            for (unsigned n = 0; n < 4 * rate / block; ++n) {
                c.now = since + uint32_t(uint64_t(n) * block * 1000 / rate);
                c.plugins_tick(c.now);
                c.print_tick();
                render();
                if (n < 160) CHECK(audible()); // the printed note has not reached its end
                if (host->frozen_tracks() & 1) continue;
                CHECK(n >= 160 && rack->status(0) == PluginStatus::Ready);
                CHECK(host->position_of(0) >= 0 && host->position_of(0) <= 2);
                went_live = true;
                c.print_tick();
                break;
            }
            CHECK(host->tempo_now() == 1260 && went_live && !c.frozen(0));
            CHECK(host->print_waits() == 0 && host->print_underruns() == 0);
            return;
        }
        if (change_tempo || stale_launch) c.set_tempo(1260); // after the audio engine has queued the 120 BPM pack
        if (other_lead) {
            if (switched_off) c.track_off(0, LaunchAt::NextBar);
            c.launch(1, 1, LaunchAt::NextBar); // another track leads the handoff bar at 120 BPM
        }
        if (empty_handoff) {
            CHECK(c.patterns.at[0][empty].empty());
            c.launch(0, empty, LaunchAt::NextBar);
        }

        const uint32_t begin = c.now;
        bool audible = false, switched = false, saw_empty = false, saw_other_lead = false;
        unsigned windows = 0;
        const unsigned seconds = short_bar ? 12 : 27;
        host->streams().stop(); // these seconds pass in a fraction of one: the pager keeps up with them, not with the clock
        for (unsigned i = 0; i < seconds * rate / block; ++i) {
            const unsigned frames = i * block;
            c.now = begin + uint32_t(uint64_t(frames) * 1000 / rate);
            if ((empty_handoff || other_lead) && frames == 4 * rate) c.launch(0, 0, LaunchAt::NextBar);
            if (i % 8 == 0) {
                c.plugins_tick(c.now);
                c.print_tick();
                std::this_thread::sleep_for(std::chrono::microseconds(350));
            }
            while (host->streams().pump()) {}
            render();
            switched |= (host->printing_tracks() & 1) != 0;
            saw_empty |= host->pattern_of(0) == empty;
            if (other_lead && frames < 4 * rate && host->pattern_of(1) == 1 && host->tempo_now() == 1200)
                saw_other_lead |= bool(host->stopped_tracks() & 1) == switched_off;
            if (!empty_handoff && !switched_off && !switched) CHECK(!(c.plugins_asleep() & 1) && !rack->asleep(0));
            audible |= std::any_of(audio.begin(), audio.end(), [](int32_t v) { return v != 0; });
            const unsigned elapsed = (frames + block) / rate;
            if (elapsed != windows) {
                // For an empty or switched-off handoff, check complete seconds after the filled pattern returns.
                if ((!empty_handoff && !switched_off) || elapsed > 6) CHECK(audible);
                audible = false;
                windows = elapsed;
            }
        }
        if (empty_handoff) CHECK(saw_empty && host->pattern_of(0) == 0 && !c.freeze_pending(0));
        if (other_lead) {
            CHECK(saw_other_lead && host->pattern_of(0) == 0 && host->tempo_now() == 1260);
            CHECK(!(host->stopped_tracks() & 1) && !c.freeze_pending(0));
        }
        if (reject) {
            CHECK(!switched && !c.deep(0) && !rack->asleep(0));
            CHECK(host->active_freeze_serial(0) == previous);
            CHECK(c.frozen(0) == prior_freeze && bool(host->frozen_tracks() & 1) == prior_freeze);
            if (prior_freeze) selected(2);
            // Notices are three words since Melodee 0.16 (N9-A): the why goes to the print log.
            CHECK(std::string(shell->ui().notice) == (prior_freeze ? "T1 print kept" : "T1 not frozen"));
            CHECK(printer->status().find("clock changed") != std::string::npos);
        } else {
            CHECK(switched && c.deep(0) && (c.plugins_asleep() & 1) && rack->asleep(0));
        }
        if (clock_reverts) {
            CHECK(rack->status(0) == PluginStatus::None && (host->printing_tracks() & 1));
            // The rack is left asleep until after the tempo reversal.
            const uint32_t since = c.now;
            c.set_tempo(600);
            for (unsigned n = 0; n < 7 * rate / block; ++n) {
                c.now = since + uint32_t(uint64_t(n) * block * 1000 / rate);
                while (host->streams().pump()) {}
                c.print_tick();
                render();
            }
            CHECK(host->tempo_now() == 600 && c.deep(0) && (c.thawing & 1) && rack->asleep(0));
            CHECK(host->print_waits() == 0 && host->print_underruns() == 0);
            c.set_tempo(1200);
            for (unsigned n = 0; n < 32; ++n) {
                if (n >= 6) while (host->streams().pump()) {} // no new pins for the first 16 ms
                c.print_tick();
                render();
                CHECK(std::any_of(audio.begin(), audio.end(), [](int32_t v) { return v != 0; }));
            }
            CHECK(host->tempo_now() == 1200 && c.deep(0) && rack->asleep(0));
            CHECK(host->printing_tracks() & 1);
            CHECK(host->print_waits() == 0 && host->print_underruns() == 0);
            return;
        }
        if (active_clock) {
            CHECK(rack->status(0) == PluginStatus::None && (host->printing_tracks() & 1));
            if (reload_fails) fs::rename(plugin, plugin + ".unavailable");
            const unsigned target = active_lead ? 1140 : 1260;
            if (active_lead) c.launch(1, 1, LaunchAt::NextBar);
            else c.set_tempo(int(target));

            const uint32_t since = c.now;
            bool saw_thaw = false, saw_live = false;
            for (unsigned sec = 0; sec < 12; ++sec) {
                bool sounded = false;
                for (unsigned i = 0; i < rate / block; ++i) {
                    c.now = since + 1000 * sec + uint32_t(uint64_t(i) * block * 1000 / rate);
                    if (i % 8 == 0) {
                        // Leave the rack asleep for three seconds to exercise the print on its own at the new clock.
                        if (sec >= 3) c.plugins_tick(c.now);
                        c.print_tick();
                        saw_thaw |= (c.thawing & 1) != 0;
                        std::this_thread::sleep_for(std::chrono::microseconds(350));
                    }
                    while (host->streams().pump()) {}
                    render();
                    sounded |= std::any_of(audio.begin(), audio.end(), [](int32_t v) { return v != 0; });
                    if (!saw_live && !(host->frozen_tracks() & 1)) {
                        CHECK(!reload_fails && rack->status(0) == PluginStatus::Ready);
                        CHECK(host->position_of(0) >= 0 && host->position_of(0) <= 2); // the live pattern starts on its own boundary
                        saw_live = true;
                    }
                }
                CHECK(sounded);
                if (sec == 2) {
                    CHECK(host->tempo_now() == target && saw_thaw && c.deep(0) && rack->asleep(0));
                    CHECK(host->printing_tracks() & 1);
                }
            }
            CHECK(saw_thaw && host->tempo_now() == target);
            CHECK(!(c.thawing & 1));
            if (reload_fails) {
                CHECK(!saw_live && c.deep(0) && (host->printing_tracks() & 1));
                CHECK(std::string(shell->ui().notice) == "Track 1 kept"); // its print kept: a plug-in offline (0.16 notice form)
            } else {
                CHECK(saw_live && !c.frozen(0) && !rack->asleep(0));
                CHECK(!(host->printing_tracks() & 1));
            }
        }
        CHECK(host->print_waits() == 0 && host->print_underruns() == 0);
    } else {
        auto fill_queue = [&] {
            Command swing {Command::Type::Swing};
            swing.value = 50;
            unsigned queued = 0;
            while (host->send(swing)) CHECK(++queued <= 4096);
            CHECK(queued > 4000);
        };
        prepare(1);
        fill_queue();
        c.print_tick();
        CHECK(shell->ui().print_sheet.printing && !c.frozen(0) && !(host->frozen_tracks() & 1));
        render();
        c.print_sheet_cancel(); // cancellation must invalidate a ready pack that could not be sent
        deliver();
        CHECK(!shell->ui().print_sheet.printing && !c.frozen(0) && !(host->frozen_tracks() & 1));

        prepare(1);
        fill_queue();
        deliver(); // delivery was refused, then the render drained the queue
        CHECK(shell->ui().print_sheet.printing && !c.frozen(0) && !(host->frozen_tracks() & 1));
        deliver();
        CHECK(!shell->ui().print_sheet.printing);
        selected(1);

        // Frozen again and called off just as its pack is ready, not yet taken: the pack that plays stays.
        const uint32_t playing = host->active_freeze_serial(0);
        prepare(1);
        c.print_sheet_cancel();
        for (int k = 0; k < 8; ++k) deliver();
        selected(1);
        CHECK(playing && host->active_freeze_serial(0) == playing);

        fill_queue();
        c.open_print_sheet();
        c.print_sheet_unfreeze();
        selected(1);
        CHECK(std::string(shell->ui().notice) == "Track 1 unfreezing"); // waits for room in the audio queue
        render();
        deliver();
        CHECK(!c.frozen(0) && !(host->frozen_tracks() & 1));
        CHECK(std::string(shell->ui().notice) == "Track 1 live");
    }
}

// A separate invocation starts a fresh project and a new plug-in instance.
// The simulated SD card is the only thing shared by the two invocations.
// An armed audio take on Song (Context::record_song_audio) started by a transport from outside: its clip goes on a
// bar the song plays from its top, where the take begins. A MIDI Continue inside a bar: the next bar (on the bar under
// way it would wait for a top that never comes). A MIDI clock Start: the song's top. MTC's Start: the bar its Cue put
// the cursor on, where the engine then places the song.
static void song_take_start(const std::string& card) {
    constexpr unsigned rate = 48000, block = EngineHost::block;
    dsp::device_rate.store(rate);
    struct Run {
        std::unique_ptr<EngineHost> host;
        std::unique_ptr<PrintEngine> printer;
        std::unique_ptr<Shell> shell;
    };
    auto make = [&](const std::string& name, MidiSync sync) {
        Run r;
        r.host = std::make_unique<EngineHost>();
        r.host->set_render_threads(0);
        r.printer = std::make_unique<PrintEngine>(nullptr);
        r.printer->set_pager(&r.host->streams());
        r.shell = std::make_unique<Shell>(*r.host);
        r.shell->set_printer(r.printer.get());
        auto& c = r.shell->context();
        c.project_path = (fs::path(card) / (name + ".mldp")).string();
        c.now = 1000;
        load_sound(r.shell->project().tracks[0], EngineKind::Audio, 0);
        r.host->load(r.shell->project(), r.shell->patterns());
        r.host->set_audio_format(rate, block);
        auto& ui = r.shell->ui();
        ui.settings.midi.sync_in = sync;
        ui.settings.midi.port = MidiPort::External;
        c.open(PageId::Song);
        ui.track = 0;
        return r;
    };
    std::array<int32_t, block * 2> out {};
    auto tick = [&](Run& r) {
        auto& c = r.shell->context();
        c.plugins_tick(++c.now);
        c.print_tick();
        while (r.host->streams().pump()) {}
        r.host->render(out.data(), block, 0.7f);
    };
    MidiPortInfo port;
    port.driver = "SerialMIDI"; // the 1/8" jacks
    port.input = true;
    auto midi = [&](Run& r, std::initializer_list<uint8_t> bytes) {
        MidiPacket packet;
        for (uint8_t b : bytes) packet.bytes[packet.size++] = b;
        packet.timestamp_ns = uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
        auto& c = r.shell->context();
        r.shell->midi(port, packet, ++c.now);
    };
    { // a Song Position at bar 3's second beat, then a Continue: the clip on bar 4, and the take runs once it plays
        auto r = make("continue", MidiSync::Clock);
        auto& c = r.shell->context();
        const unsigned sixteenths = 2 * 16 + 4;
        midi(r, {0xf2, uint8_t(sixteenths & 0x7f), uint8_t(sixteenths >> 7)});
        r.shell->ui().rec_armed = true;
        midi(r, {0xfb});
        for (int k = 0; k < 2; ++k) { midi(r, {0xf8}); tick(r); }
        CHECK(r.shell->ui().recording && c.song_take.track == 0 && c.song_take.bar == 3);
        CHECK(r.host->playing() && r.host->song_bar() == 2);
        for (int k = 0; k < 20000 && !(r.host->song_bar() == 3 && r.host->audio_take().running()); ++k) { midi(r, {0xf8}); tick(r); }
        CHECK(r.host->song_bar() == 3 && r.host->audio_take().running());
        midi(r, {0xfc});
        for (int k = 0; k < 8; ++k) tick(r);
    }
    { // a MIDI clock Start with the cursor on bar 6: the song's top
        auto r = make("start", MidiSync::Clock);
        auto& c = r.shell->context();
        r.shell->ui().song_cursor = 5;
        r.shell->ui().rec_armed = true;
        midi(r, {0xfa});
        for (int k = 0; k < 2; ++k) { midi(r, {0xf8}); tick(r); }
        CHECK(c.song_take.track == 0 && c.song_take.bar == 0);
        midi(r, {0xfc});
        for (int k = 0; k < 8; ++k) tick(r);
    }
    { // MTC's Start (midi_io.cpp, K::Start) after a Cue to bar 6: there
        auto r = make("mtc", MidiSync::Mtc);
        auto& c = r.shell->context();
        r.shell->ui().song_cursor = 5;
        r.shell->ui().rec_armed = true;
        c.play(true);
        tick(r);
        CHECK(c.song_take.track == 0 && c.song_take.bar == 5);
        c.stop();
        for (int k = 0; k < 8; ++k) tick(r);
    }
    std::printf("song-take-start ok\n");
}

// The picker's artwork: the picture beside a plug-in with its name, a folder's cover for one without, and the page
// drawing them: the row's and, larger, the one in hand's in the knob strip.
void picker_art(const std::string& card, const std::string& plugin) {
    const auto folder = fs::path(plugin).parent_path();
    auto write = [&](const fs::path& file, juce::Colour colour) {
        juce::Image image(juce::Image::RGB, 96, 96, true, juce::SoftwareImageType());
        image.clear(image.getBounds(), colour);
        juce::FileOutputStream out {juce::File(file.string())};
        CHECK(out.openedOk() && juce::PNGImageFormat().writeImageToStream(image, out));
    };
    for (const char* name : {"Bare.clap", "Own/Inside.clap"}) {
        fs::create_directories((folder / name).parent_path());
        fs::copy_file(plugin, folder / name);
    }
    fs::create_directories(folder / "Bundle.vst3");
    fs::create_directories(folder / "Kit 1.5");
    std::ofstream(folder / "Kit 1.5" / "plugin-meta.xml") << "<PLUGIN/>";
    write(folder / "Test.png", juce::Colours::red);
    write(folder / "bundle.PNG", juce::Colours::blue);
    write(folder / "Kit 1.5.png", juce::Colours::yellow);
    write(folder / "Own" / "cover.png", juce::Colours::lime);
    CHECK(packs::art_for(plugin).file == (folder / "Test.png").string());
    CHECK(packs::art_for((folder / "Bundle.vst3").string()).file == (folder / "bundle.PNG").string());
    CHECK(packs::art_for((folder / "Kit 1.5").string()).file == (folder / "Kit 1.5.png").string());
    CHECK(packs::art_for((folder / "Own/Inside.clap").string()).file == (folder / "Own/cover.png").string());
    CHECK(packs::art_for((folder / "Bare.clap").string()).empty());

    auto host = std::make_unique<EngineHost>();
    host->set_render_threads(0);
    auto rack = std::make_unique<PluginRack>(*host);
    auto shell = std::make_unique<Shell>(*host);
    rack->set_card(card);
    shell->set_plugins(rack.get());
    auto s = std::make_unique<Snapshot>();
    shell->snapshot(*s, 1000);
    s->ui.page = PageId::Plugins;
    s->ui.plugin_target = UiState::PluginTarget::Instrument;
    s->plugins = {};
    s->plugins.root = s->plugins.folder = folder.string();
    s->plugins.home = true;
    s->plugins.looking = false;
    for (const char* name : {"Bare.clap", "Test.clap"}) {
        PluginFile f;
        f.path = (folder / name).string(); f.name = fs::path(name).stem().string(); f.format = PluginFormat::Clap;
        f.library = f.path; f.instrument = 1; f.plugins = 1;
        s->plugins.files.push_back(f);
    }
    ui::covers_at_once(true);
    juce::Image screen(juce::Image::ARGB, 640, 480, true, juce::SoftwareImageType());
    auto red = [&](int x, int y, int w, int h) { // how much of the box is the red picture
        int n = 0;
        for (int v = y; v < y + h; ++v) for (int u = x; u < x + w; ++u) n += screen.getPixelAt(u, v) == juce::Colours::red;
        return double(n) / (w * h);
    };
    auto draw = [&](unsigned cursor) {
        s->ui.plugins_cursor = uint16_t(cursor);
        screen.clear(screen.getBounds(), juce::Colours::black);
        juce::Graphics g(screen);
        g.addTransform(juce::AffineTransform::scale(2.0f));
        ui::Paint p(g);
        page_spec(PageId::Plugins).draw(p, *s);
    };
    draw(1);
    CHECK(red(0, 88, 100, 2 * 23) == 0 && red(0, 88 + 2 * 24, 100, 2 * 23) > 0.2); // the second row's alone
    CHECK(red(540, 380, 88, 96) > 0.8);                                              // and in the knob strip
    draw(0);
    CHECK(red(540, 380, 88, 96) == 0 && red(0, 88 + 2 * 24, 100, 2 * 23) > 0.2); // one without: the strip empty
    ui::covers_at_once(false);
    shell->set_plugins(nullptr);
    std::printf("picker-art ok\n");
}

int main(int argc, char** argv) {
    CHECK(argc >= 4);
    const std::string card = argv[1], plugin = argv[2], mode = argv[3];
    if (mode == "ring-freeze") {
        CHECK(argc == 7);
        freeze_ring_wavs(card, plugin, std::stoul(argv[4]), std::stoul(argv[5]), std::stoul(argv[6]));
        return 0;
    }
    CHECK(argc == 4);
    if (mode == "freeze-steady") { setenv("MELODEE_TEST_TRANSPORT", "1", 1); setenv("MELODEE_TEST_CLOCK", "1", 1); }
    if (mode == "freeze-replace" || mode == "freeze-queue" || mode == "freeze-recording" || mode == "freeze-steady"
        || mode == "freeze-take" || mode == "freeze-rate"
        || mode.rfind("deep-freeze-", 0) == 0) {
        freeze_transitions(card, plugin, mode);
        return 0;
    }
    if (mode == "native-ring") { native_ring_wav(card, plugin); return 0; }
    if (mode == "print-again") { print_again(card, plugin); return 0; }
    if (mode.rfind("prints-", 0) == 0) { prints_kept(card, plugin, mode.substr(7)); return 0; }
    if (mode == "stale-stage") { stale_stage(card, plugin); return 0; }
    if (mode == "picker-art") { picker_art(card, plugin); return 0; }
    if (mode == "song-take-start") { song_take_start(card); return 0; }
    bool saving = mode == "save" || mode == "fxsave";
    bool fx = mode == "fxsave" || mode == "fxload"; // the fixture's effect in a chain, not a track's synth
    // Rack-level modes beside the preset ones: a failed save keeping the rack's state, a sleeping LV2 woken by
    // a value set, and a mono plug-in heard through the rack (fixture env hooks in tests/clap_fixture.cpp).
    bool failsave = mode == "failsave", lv2wake = mode == "lv2wake", mono = mode == "mono", dead_state = mode == "dead-state";
    const bool dynamicRing = mode == "dynamic-ring";
    if (dynamicRing) setenv("MELODEE_TEST_DYNAMIC_TAIL", "1", 1);
    if (mode == "ringtail") setenv("MELODEE_TEST_RING_TAIL", "1", 1);
    if (mono) setenv("MELODEE_TEST_MONO", "1", 1); // before the rack opens it: a mono main port
    const bool presetKeys = mode == "preset-keys", faceKeys = mode == "face-keys", brokenKeys = mode == "broken-keys";
    if (presetKeys) { // three presets of the fixture's own, in a folder beside it on the card
        const auto folder = fs::path(plugin).parent_path() / "TestPresets";
        fs::create_directories(folder);
        std::ofstream(folder / "Bank.tsp") << "Low\t0.25\nMid\t0.5\nHigh\t0.75\n";
        setenv("MELODEE_TEST_SLOW_OPEN", "1", 1);    // the fixture takes 60 ms to open, and 60 ms more to say where
        setenv("MELODEE_TEST_SLOW_PRESETS", "1", 1); // its presets are: both states last long enough to press keys in
    }
    // The fixture's three presets, as preset-keys has them, without its slow opening.
    if (mode == "stage-presets" || mode == "presets-track" || mode == "undo-state" || mode == "copy-presets" || mode == "copy-presets-late" || mode == "panel-lag"
        || mode == "turn-effect" || mode == "presets-frozen" || mode == "load-wake" || mode == "companion-frozen" || mode == "shared-frozen"
        || mode == "screen-held" || mode == "screen-late") {
        const auto folder = fs::path(plugin).parent_path() / "TestPresets";
        fs::create_directories(folder);
        std::ofstream(folder / "Bank.tsp") << "Low\t0.25\nMid\t0.5\nHigh\t0.75\nLoud\t1.5\tgain\n"; // and one of Test Gain's
    }
    if (mode == "shared-frozen") setenv("MELODEE_TEST_SCREEN_MUTE", "1", 1); // the fixture's page takes Mute after Push too
    if (mode == "screen-mode") setenv("MELODEE_TEST_SCREEN_MODE", "1", 1); // its screen's K1 and K2 follow its Mode
    const auto preset_hold = fs::path(card).parent_path() / "preset-hold";
    if (mode == "screen-held") setenv("MELODEE_TEST_PRESET_HOLD", preset_hold.c_str(), 1); // a preset load waits while that file is there
    const auto controls_hold = fs::path(card).parent_path() / "controls-hold";
    if (mode == "screen-late") setenv("MELODEE_TEST_CONTROLS_HOLD", controls_hold.c_str(), 1); // a screen asked its three waits while that file is there
    const bool steady = mode == "transport-steady", deaf = mode == "transport-off";
    if (mode == "relative-stage") { // a stage named relative to where it runs (its card's folder)
        fs::current_path(fs::path(card).parent_path());
        setenv("MELODEE_PLUGIN_STAGE", "relative-stage", 1);
    }
    if (mode == "stage-error") { // a stage named relative to a working folder that is gone: no absolute path for it
        const auto gone = fs::path(card).parent_path() / "gone";
        fs::create_directories(gone);
        fs::current_path(gone);
        fs::remove(gone);
        setenv("MELODEE_PLUGIN_STAGE", "relative-stage", 1);
    }
    if (mode == "reopen-turn") setenv("MELODEE_TEST_SLOW_OPEN", "1", 1); // the next one is a while opening
    const bool slept = mode == "steady-sleep", looped = mode == "song-loop";
    if (mode == "transport-wake" || mode == "load-wake" || steady || deaf || slept || looped) setenv("MELODEE_TEST_TRANSPORT", "1", 1); // the fixture keeps the transport it was told
    if (slept || looped) setenv("MELODEE_TEST_CLOCK", "1", 1); // and its steady_time and loop
    const bool side = mode == "sidechain";
    if (side) setenv("MELODEE_TEST_SIDECHAIN", "1", 1); // Test Gain has a sidechain input
    if (mode == "undo-steps") { // one instrument a file, and another beside the fixture
        setenv("MELODEE_TEST_ONE_PLUGIN", "1", 1);
        fs::copy_file(plugin, fs::path(plugin).parent_path() / "C.clap");
    }
    if (mode == "undo-entries") { // the same
        setenv("MELODEE_TEST_ONE_PLUGIN", "1", 1);
        fs::copy_file(plugin, fs::path(plugin).parent_path() / "B.clap");
    }
    if (mode == "probe-closed") { // each file one instrument, eight more in a folder, each 60 ms to ask its kind
        setenv("MELODEE_TEST_ONE_PLUGIN", "1", 1);
        setenv("MELODEE_TEST_SLOW_ENTRY", "1", 1);
        const auto many = fs::path(plugin).parent_path() / "Many";
        fs::create_directories(many);
        for (int n = 1; n <= 8; ++n) fs::copy_file(plugin, many / ("M" + std::to_string(n) + ".clap"));
    }
    if (mode == "picker-rows") { // each file one instrument, so a row loads; two more beside it, and one in each of two folders
        setenv("MELODEE_TEST_ONE_PLUGIN", "1", 1);
        const auto folder = fs::path(plugin).parent_path();
        for (const char* name : {"B.clap", "C.clap", "Alpha/One.clap", "Beta/Two.clap"}) {
            fs::create_directories((folder / name).parent_path());
            fs::copy_file(plugin, folder / name);
        }
    }
    const unsigned entry = fx ? 2 : mode == "load" ? 4 : 0;
    auto host = std::make_unique<EngineHost>();
    host->set_render_threads(0);
    auto rack = std::make_unique<PluginRack>(*host, dynamicRing ? "print-" : "", dynamicRing);
    auto shell = std::make_unique<Shell>(*host);
    auto& c = shell->context();
    auto& ui = shell->ui();
    auto& project = shell->project();
    auto& tr = project.tracks[0];
    auto& ref = project.plugins[entry];
    rack->set_card(card);
    shell->set_plugins(rack.get());
    std::snprintf(ref.path, sizeof(ref.path), "%s", (brokenKeys ? plugin + ".gone" : plugin).c_str()); // not on the card
    if (fx) {
        load_sound(tr, EngineKind::Sampler, 0);
        ref.id = clap_id_hash("org.melodee.test.gain");
        auto& slot = project.chain(master_chain).slots[0]; // the master's chain: mixed (so run) even in silence
        slot.kind = plugin_effect_kind;
        slot.params[0] = int16_t(entry);
    } else {
        load_sound(tr, EngineKind::Plugin, 0);
        tr.plugin = uint8_t(entry);
    }
    // Two already-open instances must both see a new patch.
    if (saving && !fx) {
        project.plugins[1] = ref;
        load_sound(project.tracks[1], EngineKind::Plugin, 0);
        project.tracks[1].plugin = 1;
    }
    auto kit_on = [&](unsigned t) { // a kit with a sample on its first pad
        load_sound(project.tracks[t], EngineKind::Sampler, 0);
        project.tracks[t].set_name("DRUMS");
        project.tracks[t].pads[0].sample = 3;
    };
    if (mode == "picker-track" || mode == "undo-state") kit_on(1);
    if (mode == "picker-track") { // and a second kit, named
        kit_on(2);
        project.tracks[2].set_name("BASS");
    }
    if (mode == "undo-state") { // and the fixture's effect on the master's chain
        project.plugins[2] = ref;
        project.plugins[2].id = clap_id_hash("org.melodee.test.gain");
        auto& slot = project.chain(master_chain).slots[0];
        slot.kind = plugin_effect_kind;
        slot.params[0] = 2;
    }
    if (steady) { project.tempo = 1270; project.swing = 60; } // a tick no whole number of frames, and swung
    if (mode == "transport-wake" || steady || deaf || slept || side) { // and Test Gain on the master's chain (mixed, so run, even in silence)
        project.plugins[2] = ref;
        project.plugins[2].id = clap_id_hash("org.melodee.test.gain");
        auto& slot = project.chain(master_chain).slots[0];
        slot.kind = plugin_effect_kind;
        slot.params[0] = 2;
        if (deaf) project.plugins[2].transport = false; // TRANSPORT off: it hears the song stopped throughout
    }
    if (slept) { // and Test Notes in a MIDI FX slot of MIDI track 4
        project.plugins[4] = ref;
        project.plugins[4].id = clap_id_hash("org.melodee.test.notes");
        load_sound(project.tracks[3], EngineKind::Midi, 0);
        auto& slot = project.tracks[3].note_fx.slots[0];
        slot.kind = NoteFxKind::Plugin;
        slot.params[0] = 4;
    }
    if (mode == "effect-page") kit_on(1); // and a kit, with effects of Melodee's own
    if (mode == "turn-effect" || mode == "bypassed-turn" || mode == "effect-page") { // Test Gain on track 1's chain too
        project.plugins[3] = ref;
        project.plugins[3].id = clap_id_hash("org.melodee.test.gain");
        auto& slot = project.chain(0).slots[0];
        slot.kind = plugin_effect_kind;
        slot.params[0] = 3;
    }
    if (mode == "frozen-elsewhere") // Test Gain on the master's chain (2) and on track 1's (3)
        for (unsigned at : {2u, 3u}) {
            project.plugins[at] = ref;
            project.plugins[at].id = clap_id_hash("org.melodee.test.gain");
            auto& slot = project.chain(at == 2 ? unsigned(master_chain) : 0u).slots[0];
            slot.kind = plugin_effect_kind;
            slot.params[0] = int16_t(at);
        }
    if (mode == "freeze-race") { // a second track of the synth, its own instance
        project.plugins[1] = ref;
        load_sound(project.tracks[1], EngineKind::Plugin, 0);
        project.tracks[1].plugin = 1;
    }
    if (mode == "copy-full" || mode == "shared-frozen") { // a second plug-in track, and every other entry in use: effects that will not open
        project.plugins[1] = ref;
        load_sound(project.tracks[1], EngineKind::Plugin, 0);
        project.tracks[1].plugin = 1;
        for (unsigned e = 2; e < max_plugins; ++e) {
            std::snprintf(project.plugins[e].path, sizeof(project.plugins[e].path), "/nowhere/X%u.clap", e);
            auto& slot = project.chain(2 + (e - 2) / track_slots).slots[(e - 2) % track_slots];
            slot.kind = plugin_effect_kind;
            slot.params[0] = int16_t(e);
        }
    }
    if (mode == "undo-entries") // every other plug-in entry set once (another project's), none in use
        for (unsigned k = 1; k < max_plugins; ++k) std::snprintf(project.plugins[k].path, sizeof(project.plugins[k].path), "/nowhere/X%u.clap", k);
    const bool late = mode == "copy-presets-late"; // copy-presets with every other entry in use: effects that will not open
    if (mode == "presets-track" || mode == "copy-presets" || late || mode == "panel-lag" || mode == "screen-mode"
        || mode == "screen-held" || mode == "screen-late") { // two tracks of the same synth, each its own instance, and a kit
        project.plugins[1] = ref;
        load_sound(project.tracks[1], EngineKind::Plugin, 0);
        project.tracks[1].plugin = 1;
        kit_on(2);
        for (unsigned at : {3u, 4u}) { // Test Gain on the second track's chain and on the master's
            project.plugins[at] = ref;
            project.plugins[at].id = clap_id_hash("org.melodee.test.gain");
            auto& slot = project.chain(at == 3 ? 1u : unsigned(master_chain)).slots[0];
            slot.kind = plugin_effect_kind;
            slot.params[0] = int16_t(at);
        }
        if (mode == "presets-track") { // track 6: a plug-in that will not open (no list to follow)
            project.plugins[5] = ref;
            std::snprintf(project.plugins[5].path, sizeof(project.plugins[5].path), "/nowhere/Gone.clap");
            load_sound(project.tracks[5], EngineKind::Plugin, 0);
            project.tracks[5].plugin = 5;
        }
        if (late)
            for (unsigned e = 2, n = 0; e < max_plugins; ++e) {
                if (e == 3 || e == 4) continue;
                std::snprintf(project.plugins[e].path, sizeof(project.plugins[e].path), "/nowhere/X%u.clap", e);
                auto& slot = project.chain(4 + n / track_slots).slots[n % track_slots]; // tracks 5 to 9's chains
                slot.kind = plugin_effect_kind;
                slot.params[0] = int16_t(e);
                ++n;
            }
    }
    if (slept) { // and Test Gain on track 3's chain, the track left empty: the engine plays neither
        project.plugins[3] = ref;
        project.plugins[3].id = clap_id_hash("org.melodee.test.gain");
        auto& slot = project.chain(2).slots[0];
        slot.kind = plugin_effect_kind;
        slot.params[0] = 3;
    }
    if (slept) { // track 1's pattern a note every sixteenth: a note's frame splits the block its instrument is played in
        Step step;
        step.notes[0] = {69, 100};
        step.length = 6;
        auto& pattern = shell->patterns().at[0][0];
        for (unsigned n = 0; n < 16; ++n) pattern.set_step(n, step);
    }
    if (mode == "midi-start") { // a song of eight bars of track 1's pattern, for Song
        Clip clip;
        clip.track = 0; clip.pattern = 0; clip.bar = 0; clip.bars = 8;
        CHECK(project.song.place(clip));
    }
    if (looped) { // a song of five bars of track 1's pattern at 240 BPM, its loop braced round bars 2 and 3
        project.tempo = 2400;
        Clip clip;
        clip.track = 0; clip.pattern = 0; clip.bar = 0; clip.bars = 5;
        CHECK(project.song.place(clip));
        project.song.loop_start = 1;
        project.song.loop_end = 3;
    }
    if (mono || dynamicRing) {
        Step step;
        step.notes[0] = {69, 100};
        step.length = 16;
        auto& pattern = shell->patterns().at[0][0];
        if (dynamicRing) pattern.length = sixteenth_ticks;
        pattern.set_step(0, step);
    }
    host->load(project, shell->patterns());
    host->set_audio_format(steady ? 44100 : 48000, 384); // transport-steady: the MPC's own rate
    Command reload {Command::Type::Reload};
    reload.pack = new ProjectPack(project, shell->patterns());
    host->send(reload);
    ui.track = 0;
    c.open(PageId::Edit);
    uint32_t now = 1000;
    std::array<int32_t, EngineHost::block * 2> audio {};
    auto tick = [&] {
        c.plugins_tick(now += 5);
        host->render(audio.data(), EngineHost::block, 0.7f);
        const ProjectPack* done = nullptr;
        while (host->take_done_pack(done)) delete done;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    };
    auto wait = [&](auto predicate, int line = __builtin_LINE()) {
        auto until = std::chrono::steady_clock::now() + patience;
        while (!predicate() && std::chrono::steady_clock::now() < until) tick();
        if (!predicate()) throw std::runtime_error("line " + std::to_string(line) + ": not within the time");
    };
    auto button = [&](SurfaceButton b, bool down) {
        SurfaceEvent event;
        event.input.kind = SurfaceInput::Kind::Button;
        event.input.index = uint8_t(b);
        event.input.pressed = down;
        shell->surface(event, ++now);
    };
    auto tap = [&](SurfaceButton b) { button(b, true); button(b, false); };
    auto chord = [&] {
        button(SurfaceButton::Shift, true);
        tap(SurfaceButton::SampleSelect);
        button(SurfaceButton::Shift, false);
    };
    auto pad = [&](unsigned n) { // a pad hit and let go, as the surface sends it
        for (uint8_t velocity : {uint8_t(100), uint8_t(0)}) {
            SurfaceEvent event;
            event.pad = int(n);
            event.midi.status = velocity ? 0x90 : 0x80;
            event.midi.value = velocity;
            shell->surface(event, ++now);
        }
    };
    auto pick_track = [&](unsigned n) { // Pad Bank + pad
        button(SurfaceButton::PadBank, true);
        pad(n);
        button(SurfaceButton::PadBank, false);
    };
    auto shifted = [&](SurfaceButton b) {
        button(SurfaceButton::Shift, true);
        tap(b);
        button(SurfaceButton::Shift, false);
    };
    auto undo = [&] { shifted(SurfaceButton::Minus); };
    auto redo = [&] { shifted(SurfaceButton::Plus); };
    auto turn = [&](int detents) { // the wheel
        SurfaceEvent event;
        event.input.kind = SurfaceInput::Kind::Control;
        event.input.index = uint8_t(SurfaceControl::Wheel);
        event.input.delta = detents;
        shell->surface(event, ++now);
    };
    auto values = [&](unsigned at) { // a fixture's Level, Wave and Gain, from its state
        auto bytes = rack->state(at);
        CHECK(bytes.size() == 4 + 3 * sizeof(double));
        std::array<double, 3> v;
        std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
        return v;
    };
    auto ready = [&](unsigned at) { return rack->status(at) == PluginStatus::Ready && !rack->programs(at).finding; };
    // The picker's row for a file or folder of that name on the card (-1 none), and the cursor put on it with the wheel.
    auto row_of = [&](const std::string& name) {
        const auto view = rack->view();
        for (size_t n = 0; n < view.files.size(); ++n)
            if (fs::path(view.files[n].path).filename() == name && view.files[n].id == 0) return int(n);
        return -1;
    };
    // The picker shows that folder, whole: the rack, the shell's count and the page drawn; `kinds`: each plug-in in it
    // opened once, its kind known.
    auto drawn = std::make_unique<Snapshot>();
    auto listing = [&](const std::string& folder, size_t rows, bool kinds = true, int line = __builtin_LINE()) {
        wait([&] {
            const auto view = rack->view();
            if (fs::path(view.folder).filename() != folder || view.files.size() != rows || ui.plugins_count != rows) return false;
            for (const auto& f : view.files) if (kinds && !f.folder && f.instrument < 0) return false;
            shell->snapshot(*drawn, now);
            for (const auto& f : drawn->plugins.files) if (kinds && !f.folder && f.instrument < 0) return false; // as Push acts on them
            return fs::path(drawn->plugins.folder).filename() == folder && drawn->plugins.files.size() == rows;
        }, line);
    };
    // The same for a folder whose rows are not counted here: read, not still LOOKING (its rows are none until then).
    auto listed = [&](const std::string& folder, bool kinds = true, int line = __builtin_LINE()) {
        wait([&] { const auto v = rack->view(); return !v.looking && fs::path(v.folder).filename() == folder; }, line);
        listing(folder, rack->view().files.size(), kinds, line);
    };
    auto cursor_on = [&](const std::string& name, int line = __builtin_LINE()) {
        if (row_of(name) < 0) throw std::runtime_error("line " + std::to_string(line) + ": no " + name + " in " + rack->view().folder);
        turn(row_of(name) - int(ui.plugins_cursor));
        CHECK(int(ui.plugins_cursor) == row_of(name));
    };
    auto open_picker = [&] { // Stage's PRESETS on the track in hand, then Shift + B1 PLUG-INS
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        c.open(PageId::Stage);
        shifted(SurfaceButton::TopLeft);
        CHECK(ui.page == PageId::Plugins && ui.plugin_target == UiState::PluginTarget::Instrument);
    };
    auto has_patch = [&](unsigned slot) {
        for (const auto& p : rack->programs(slot).list) if (p.user() && p.name == "My Patch") return true;
        return false;
    };
    auto state = [&] {
        auto bytes = rack->state(entry);
        CHECK(bytes.size() == 4 + 3 * sizeof(double));
        std::array<double, 3> values;
        std::memcpy(values.data(), bytes.data() + 4, sizeof(values));
        return values;
    };
    // A plug-in that would not open, on Stage's first page: the wheel has no preset to walk to and asks nothing;
    // Minus / Plus are the octave, as Melodee's.
    if (brokenKeys) {
        wait([&] { return rack->status(entry) == PluginStatus::Failed; });
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        c.open(PageId::Stage);
        const int8_t octave = tr.octave;
        auto wheel = [&](int detents) {
            SurfaceEvent event;
            event.input.kind = SurfaceInput::Kind::Control;
            event.input.index = uint8_t(SurfaceControl::Wheel);
            event.input.delta = detents;
            shell->surface(event, ++now);
        };
        wheel(1);
        CHECK(tr.octave == octave && !ui.preset_due);
        c.freeze_requested[0].state = FreezeState::Frozen; // nothing would load: no question either
        wheel(1);
        CHECK(!ui.preset_due && ui.ask == UiState::Ask::None);
        c.freeze_requested[0] = {};
        tap(SurfaceButton::Plus);
        CHECK(tr.octave == octave + 1 && !ui.preset_due);
        tap(SurfaceButton::Minus);
        CHECK(tr.octave == octave && !ui.preset_due);
        shell->set_plugins(nullptr);
        return 0;
    }
    wait([&] { return rack->status(entry) == PluginStatus::Ready && !rack->programs(entry).finding; });
    if (mode.rfind("knob-", 0) == 0) {
        ui.settings.knob_takeover = mode == "knob-pickup" ? Takeover::Pickup
                                  : mode == "knob-instant" ? Takeover::Instant : Takeover::Scaled;
        stage_go(ui, EngineKind::Plugin, StageKind::PluginScreen);
        c.open(PageId::Stage);
        auto knob = [&](SurfaceControl k, int position, bool sync = false) {
            SurfaceEvent event;
            event.input.kind = SurfaceInput::Kind::Control;
            event.input.index = uint8_t(k);
            event.input.value = uint8_t(position);
            event.syncing = sync;
            shell->surface(event, ++now);
        };
        wait([&] { return ui.plugin_panel.screen && std::string(ui.plugin_panel.params[1].name) == "Wave"; });
        auto k2 = [&](int position, bool sync = false) { knob(SurfaceControl::K2, position, sync); };
        if (mode == "knob-scaled") {
            knob(SurfaceControl::K1, 10, true);
            knob(SurfaceControl::K1, 11);
            wait([&] { return int(std::lround(state()[0] * 1000)) == 504; });
        }
        const auto level_pot = ui.pots[0];
        k2(0, true);
        k2(127);
        wait([&] { return state()[1] == 2; });
        const auto old = ui.plugin_panel;
        tap(SurfaceButton::Minus);
        CHECK(!rack->set_screen_param(old, 1, 0, false)); // navigation queued, the shell still shows the old card
        wait([&] { return ui.plugin_panel.screen && std::string(ui.plugin_panel.params[1].name) == "Level"; });
        CHECK(!rack->set_screen_param(old, 1, 0, false)); // the screen remapped K2 between the panel read and the write
        auto snapshot = std::make_unique<Snapshot>();
        shell->snapshot(*snapshot, now); // showing the reassignment must preserve K1's fractional Scaled travel
        CHECK(ui.pots[0].scaled == level_pot.scaled);
        CHECK(ui.plugin_panel.params[1].value == (mode == "knob-scaled" ? 504 : 500));
        k2(126);
        const int expected = mode == "knob-scaled" ? 500 : mode == "knob-pickup" ? 500 : 992;
        CHECK(ui.plugin_panel.params[1].value == expected);
        wait([&] { return int(std::lround(state()[0] * 1000)) == expected; });
        CHECK(state()[1] == 2);
        if (mode == "knob-scaled") {
            k2(0); // catch Level at its minimum, then move it using the screen's editor
            wait([&] { return state()[0] == 0; });
            const auto before_wheel = ui.plugin_panel;
            CHECK(c.plugin_screen_input(ScreenKey::Wheel, 60));
            wait([&] { return ui.plugin_panel.params[1].value == 600; });
            CHECK(!rack->set_screen_param(before_wheel, 1, 0, true)); // same assignment but the starting value went stale
            k2(1);
            CHECK(ui.plugin_panel.params[1].value == 603);
            wait([&] { return int(std::lround(state()[0] * 1000)) == 603; });
            CHECK(rack->set_screen_param(before_wheel, 1, 1000, false)); // an absolute edit only needs the same target
            wait([&] { return state()[0] == 1; });
        }
        shell->set_plugins(nullptr);
        return 0;
    }
    // Rack slots follow each fixture's remote-controls page, which can differ from its parameter order.
    auto set_control_of = [&](unsigned at, const char* name, int value) {
        PluginPanel panel;
        rack->panel(at, 0, panel);
        for (unsigned k = 0; k < panel.window.size(); ++k) {
            const auto& control = panel.window[k];
            if (control.used && std::strcmp(control.name, name) == 0) {
                rack->set_param(at, panel.window_first + k, value);
                return;
            }
        }
        throw std::runtime_error(std::string("missing fixture control: ") + name);
    };
    auto set_control = [&](const char* name, int value) { set_control_of(entry, name, value); };
    // the picker opened on a plug-in track, then another track picked (Pad Bank + pad). Push loads onto the
    // track in hand: over a kit it asks first, as over another plug-in, and one undo brings the kit back.
    if (mode == "picker-track") {
        auto& kit = project.tracks[1];
        open_picker();
        listing("Plugins", 1);
        wait([&] { return rack->view().files[0].several(); });
        tap(SurfaceButton::WheelPush); // the fixture's library: its three plug-ins
        listing("Test.clap", 3);
        const auto rows = rack->view().files;
        const auto named = std::find_if(rows.begin(), rows.end(), [](const PluginFile& f) { return f.name == "Test Sine"; });
        CHECK(named != rows.end());
        const int sine = int(named - rows.begin());
        CHECK(rows[size_t(sine)].name == "Test Sine");
        turn(sine - int(ui.plugins_cursor));
        const size_t steps = c.edits.size();
        pick_track(1);
        CHECK(ui.track == 1 && ui.page == PageId::Plugins);
        tap(SurfaceButton::WheelPush); // Melodee 0.16 (D1-A): what undo restores is done at once, not asked: the kit replaced, one undo step
        CHECK(ui.ask == UiState::Ask::None && kit.engine == EngineKind::Plugin && kit.plugin == 1);
        CHECK(project.tracks[2].engine == EngineKind::Sampler); // the track in hand only
        CHECK(c.edits.size() == steps + 1 && ui.page == PageId::Stage);
        CHECK(tr.engine == EngineKind::Plugin && tr.plugin == entry); // the track the picker was opened on: as it was
        wait([&] { return ready(1) && ready(entry); });
        undo();
        CHECK(kit.engine == EngineKind::Sampler && kit.pads[0].sample == 3 && std::string(kit.name) == "DRUMS");
        wait([&] { return rack->status(1) == PluginStatus::None; });
        redo();
        CHECK(kit.engine == EngineKind::Plugin && kit.plugin == 1);
        wait([&] { return ready(1) && ready(entry); });
        // The picker opened for the kit itself, Stage's engine card turned to PLUGIN: Push asks before the kit goes.
        auto& bass = project.tracks[2];
        pick_track(2);
        std::array<EngineKind, size_t(EngineKind::Count)> engines {};
        const unsigned kinds = available_engines(engines);
        const auto plugin_kind = std::find(engines.begin(), engines.begin() + kinds, EngineKind::Plugin);
        CHECK(plugin_kind != engines.begin() + kinds);
        c.apply(Binding {Binding::Kind::Engine, 0, 0, int(kinds) - 1, 0}, int(plugin_kind - engines.begin()));
        CHECK(ui.page == PageId::Plugins && bass.engine == EngineKind::Sampler);
        listing("Test.clap", 3);
        turn(sine - int(ui.plugins_cursor));
        tap(SurfaceButton::WheelPush); // Melodee 0.16 (D1-A): what undo restores is done at once, not asked: replaced, and undo brings the kit back
        CHECK(ui.ask == UiState::Ask::None && bass.engine == EngineKind::Plugin);
        wait([&] { return ready(bass.plugin); });
        undo();
        CHECK(bass.engine == EngineKind::Sampler && std::string(bass.name) == "BASS");
        shell->set_plugins(nullptr);
        return 0;
    }
    // the picker's rows fill in from the rack's thread. The plug-in a question was asked about is the one
    // REPLACE loads, though the list moved meanwhile; a folder's cursor starts at its top when the folder lists, not
    // before; and Push acts on the row the page draws under the cursor.
    if (mode == "picker-rows") {
        const auto folder = fs::path(plugin).parent_path();
        auto loaded = [&] { return fs::path(ref.path).filename().string(); };
        open_picker();
        shell->snapshot(*drawn, now); // drawn at once: the card's rows as the rack has them, never NO CARD
        CHECK(!drawn->plugins.root.empty() && !drawn->plugins.top);
        listing("Plugins", 5); // Alpha, Beta, B, C, Test
        cursor_on("C.clap");
        tap(SurfaceButton::WheelPush); // Melodee 0.16 (D1-A): what undo restores is done at once, not asked
        CHECK(ui.ask == UiState::Ask::None && loaded() == "C.clap");
        wait([&] { return ready(entry); });
        fs::copy_file(plugin, folder / "A.clap"); // the web page installs one: the rows below it move down
        rack->card_changed();

        // Push on the second folder, and again before it has listed (the rack's thread is busy opening a plug-in):
        // the second Push is not another row's.
        setenv("MELODEE_TEST_SLOW_OPEN", "1", 1);
        open_picker();
        listing("Plugins", 6);
        cursor_on("Beta");
        rack->reload(entry);
        tick(); // the plug-in opens again: the listings asked for now wait their turn
        tap(SurfaceButton::WheelPush);
        tap(SurfaceButton::WheelPush);
        wait([&] { return ready(entry); });
        listing("Beta", 1); // its plug-in's kind too, though the rack had other work queued behind the listing (its presets)
        for (int k = 0; k < 40; ++k) tick();
        CHECK(fs::path(rack->view().folder).filename() == "Beta" && ui.plugins_cursor == 0 && ui.plugins_count == 1);
        unsetenv("MELODEE_TEST_SLOW_OPEN");

        // B1 BACK, and Push once the folder above has listed but before the shell has matched its cursor to it: the page
        // drew none of its rows yet (LOOKING), so Push picks nothing, never the folder that is first there.
        tap(SurfaceButton::TopLeft);
        const auto until = std::chrono::steady_clock::now() + patience;
        while (fs::path(rack->view().folder).filename() != "Plugins" && std::chrono::steady_clock::now() < until)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        CHECK(fs::path(rack->view().folder).filename() == "Plugins");
        shell->snapshot(*drawn, now);
        const std::string was = loaded();
        tap(SurfaceButton::WheelPush);
        CHECK(ui.ask == UiState::Ask::None && loaded() == was && ui.page == PageId::Plugins && fs::path(rack->view().folder).filename() == "Plugins");
        listing("Plugins", 6);
        cursor_on("Beta");
        tap(SurfaceButton::WheelPush);
        listing("Beta", 1);
        tap(SurfaceButton::WheelPush); // Melodee 0.16 (D1-A): what undo restores is done at once, not asked
        CHECK(ui.ask == UiState::Ask::None && loaded() == "Two.clap");
        wait([&] { return ready(entry); });
        open_picker(); // where it was left (Melodee 1.0)
        listing("Beta", 1);
        tap(SurfaceButton::TopLeft);
        listing("Plugins", 6);

        // A plug-in deleted from the web page: its row goes. (Melodee 0.16 asks nothing before a replace, so no
        // question can be left open over a file that went.)
        fs::remove(folder / "B.clap");
        rack->card_changed();
        listing("Plugins", 5);
        CHECK(row_of("B.clap") < 0 && loaded() == "Two.clap");

        // B1 from Beta, and B1 again while the plug-in opens again: the listing shown again meanwhile (the one the
        // first B1 asked for) leaves the cursor alone, and the folder above lands on the one it came out of.
        fs::create_directories(folder.parent_path() / "Aaa"); // so Plugins is not the Melodee folder's first row
        setenv("MELODEE_TEST_SLOW_OPEN", "1", 1);
        cursor_on("Beta");
        tap(SurfaceButton::WheelPush);
        listing("Beta", 1, false);
        tap(SurfaceButton::TopLeft);
        listing("Plugins", 5);
        CHECK(int(ui.plugins_cursor) == row_of("Beta"));
        rack->reload(entry);
        tick(); // the plug-in opens again (60 ms)
        tap(SurfaceButton::TopLeft); // up to Melodee: listed once it has opened
        rack->reload(entry);
        tick(); // asked again: the rack's listing, still Plugins', is shown again
        wait([&] { return ready(entry); });
        const auto melodee = fs::path(folder).parent_path().filename().string();
        listed(melodee, false);
        CHECK(row_of("Plugins") > 0 && int(ui.plugins_cursor) == row_of("Plugins"));

        // Into Beta, then B1 while the plug-in opens again, and the web page changes the card before the folder above is
        // in: listed again, it still lands on the folder B1 left, not its top.
        cursor_on("Plugins");
        tap(SurfaceButton::WheelPush);
        listing("Plugins", 5, false);
        cursor_on("Beta");
        tap(SurfaceButton::WheelPush);
        listing("Beta", 1, false);
        rack->reload(entry);
        tick();
        tap(SurfaceButton::TopLeft);
        rack->card_changed();
        tick();
        wait([&] { return ready(entry); });
        listing("Plugins", 5, false);
        for (int k = 0; k < 20; ++k) tick();
        CHECK(int(ui.plugins_cursor) == row_of("Beta"));
        tap(SurfaceButton::TopLeft); // back up to Melodee, as the next part starts
        wait([&] { return fs::path(rack->view().folder).filename() == melodee; });
        listed(melodee, false);

        // Push into Plugins while the plug-in opens again, and the web page changes the card before the listing is
        // in: the folder listed again is Plugins, the one asked for, not the one shown.
        cursor_on("Plugins");
        rack->reload(entry);
        tick();
        tap(SurfaceButton::WheelPush);
        fs::copy_file(plugin, folder / "D.clap");
        rack->card_changed();
        tick();
        wait([&] { return ready(entry); });
        listing("Plugins", 6, false);
        for (int k = 0; k < 40; ++k) tick();
        shell->snapshot(*drawn, now);
        CHECK(fs::path(rack->view().folder).filename() == "Plugins" && fs::path(drawn->plugins.folder).filename() == "Plugins");

        // With the picker closed, the rack leaves a listed plug-in's kind for later: opening it to ask would hold up a
        // job behind it (a thaw's, a freeze's). Open again, the picker gets it.
        fs::create_directories(folder / "Gamma");
        fs::copy_file(plugin, folder / "Gamma" / "Three.clap");
        rack->card_changed();
        wait([&] { return row_of("Gamma") >= 0 && fs::path(rack->view().folder).filename() == "Plugins"; });
        listed("Plugins");
        cursor_on("Gamma");
        rack->reload(entry);
        tick(); // the plug-in opens again (60 ms): Gamma lists behind it, then its presets are looked for
        tap(SurfaceButton::WheelPush);
        c.open(PageId::Stage); // and the picker closed meanwhile
        wait([&] { return ready(entry) && fs::path(rack->view().folder).filename() == "Gamma"; });
        for (int k = 0; k < 60; ++k) tick();
        CHECK(rack->view().files.size() == 1 && rack->view().files[0].instrument < 0);
        open_picker();
        listing("Gamma", 1);

        // B1 from Gamma while the plug-in opens again, the picker closed and opened again before that listing is in: a web
        // page change after both are in lists again on the row under the cursor, not on the row B1 was to land on.
        rack->reload(entry);
        tick(); // the plug-in opens again (60 ms): B1's listing waits behind it
        tap(SurfaceButton::TopLeft); // BACK, to land on Gamma
        open_picker(); // listed afresh: a later listing than B1's
        wait([&] { return ready(entry) && fs::path(rack->view().folder).filename() == "Plugins"; });
        listed("Plugins", false);
        cursor_on("C.clap");
        fs::copy_file(plugin, folder / "Ab.clap"); // the web page installs one
        rack->card_changed();
        wait([&] { return row_of("Ab.clap") >= 0; });
        listed("Plugins", false);
        for (int k = 0; k < 20; ++k) tick();
        CHECK(row_of("Ab.clap") >= 0 && int(ui.plugins_cursor) == row_of("C.clap"));
        unsetenv("MELODEE_TEST_SLOW_OPEN");

        // Asked first (the stock profile), another folder listed before the answer: the one asked about is loaded, as
        // it is still on the card. One taken off the card meanwhile is not.
        app_profile().stock_controls = true;
        const std::string had = loaded();
        for (const bool there : {true, false}) {
            open_picker();
            rack->browse(folder.string()); // it opens on the folder it was left on
            wait([&] { return fs::path(rack->view().folder).filename() == "Plugins" && row_of("Ab.clap") >= 0; });
            listed("Plugins", false);
            cursor_on(there ? "Ab.clap" : "D.clap");
            const std::string before = loaded();
            tap(SurfaceButton::WheelPush);
            CHECK(ui.ask == UiState::Ask::ReplacePlugin && loaded() == before && before == (there ? had : "Ab.clap"));
            if (!there) fs::remove(folder / "D.clap");
            rack->browse((folder / "Beta").string());
            wait([&] { return fs::path(rack->view().folder).filename() == "Beta" && rack->view().files.size() == 1; });
            tap(SurfaceButton::TopRight); // REPLACE
            CHECK(ui.ask == UiState::Ask::None && loaded() == "Ab.clap");
            CHECK(there || std::string(ui.notice) == "Not found");
            wait([&] { return ready(entry); });
        }
        app_profile().stock_controls = false;
        shell->set_plugins(nullptr);
        return 0;
    }
    if (mode == "reopen-park") {
        // Its file changed on the card: the rack's thread marks it to open again. The track cleared before the shell's
        // next sync: what the plug-in was is kept all the same, so an undo brings it back as it was, not at its defaults.
        wait([&] { return ready(entry); });
        set_control("Wave", 1000);
        wait([&] { return values(entry)[1] == 2; });
        fs::last_write_time(plugin, fs::last_write_time(plugin) + std::chrono::seconds(1));
        std::string said; // no tick meanwhile: no sync
        for (int k = 0; k < 500 && (said = rack->reload_notice()).empty(); ++k) std::this_thread::sleep_for(std::chrono::milliseconds(20));
        CHECK(said.find("Test") != std::string::npos); // since Melodee 0.16 the rack gives the file's name; the shell words the notice
        c.open(PageId::Master); // Clear Track: Pad Bank + Erase + its pad, then B3
        button(SurfaceButton::PadBank, true);
        button(SurfaceButton::Erase, true);
        pad(0);
        button(SurfaceButton::Erase, false);
        button(SurfaceButton::PadBank, false);
        CHECK(ui.ask == UiState::Ask::None && !tr.used()); // Melodee 0.16 (D1-A): cleared at once, undo brings it back
        wait([&] { return rack->status(entry) == PluginStatus::None; });
        for (int k = 0; k < 20; ++k) tick();
        undo();
        wait([&] { return ready(entry); });
        CHECK(tr.engine == EngineKind::Plugin && tr.plugin == entry && values(entry)[1] == 2);
        std::printf("reopen-park ok\n");
        shell->set_plugins(nullptr);
        return 0;
    }
    // A value set just before the plug-in opens again (another sample rate; its file changed, or it asked) is kept: one no
    // block has given it when its state is read, and one set on the instance still in place while the next one opens.
    if (mode == "reopen-turn") {
        wait([&] { return ready(entry); });
        PluginPanel panel;
        rack->panel(entry, 0, panel);
        auto shown = [&](const char* name) {
            for (unsigned k = 0; k < panel.window.size(); ++k)
                if (panel.window[k].used && std::strcmp(panel.window[k].name, name) == 0) return panel.window_first + k;
            throw std::runtime_error(std::string("missing fixture control: ") + name);
        };
        const unsigned level = shown("Level"), wave = shown("Wave");
        for (const bool rate : {true, false}) {
            const auto was = values(entry);
            const int to = rate ? 750 : 250, form = rate ? 1000 : 0;
            CHECK(was[0] != to / 1000.0 && was[1] != form / 500.0);
            rack->set_param(entry, level, to);
            if (rate) { host->set_audio_format(44100, EngineHost::block); CHECK(c.reformat()); } // Settings > AUDIO
            else rack->reload(entry);
            c.sync_plugins();
            CHECK(rack->status(entry) == PluginStatus::Loading);
            tick(); // the block that takes it, too late for the state read
            CHECK(rack->status(entry) == PluginStatus::Loading);
            rack->set_param(entry, wave, form);
            wait([&] { return ready(entry) && values(entry)[0] == to / 1000.0 && values(entry)[1] == form / 500.0; });
        }
        // In the order they were set: here Wave sets Level, as a model sets its knobs. Level turned after it stays as turned,
        // and turned before it is what Wave made of it, though Level is the first of the two parameters. The first of them set
        // once more after both: Wave to what it is changes nothing, Level turned back up is turned last.
        for (const bool again : {false, true})
        for (const bool after : {true, false}) {
            setenv("MELODEE_TEST_WAVE_SETS_LEVEL", "1", 1);
            const int form = after ? 0 : 1000;
            if (after) rack->set_param(entry, wave, 1000);
            for (int k = 0; k < 4; ++k) tick();
            CHECK(values(entry)[1] != form / 500.0);
            rack->reload(entry);
            c.sync_plugins();
            CHECK(rack->status(entry) == PluginStatus::Loading);
            rack->set_param(entry, after ? wave : level, after ? form : 750); // (0.75 is itself as a float)
            tick();
            rack->set_param(entry, after ? level : wave, after ? 750 : form);
            tick();
            if (again) { rack->set_param(entry, after ? wave : level, after ? form : 750); tick(); }
            CHECK(rack->status(entry) == PluginStatus::Loading);
            wait([&] { return ready(entry); });
            for (int k = 0; k < 4; ++k) tick();
            CHECK(values(entry)[1] == form / 500.0);
            CHECK(values(entry)[0] == (after || again ? 0.75 : 0.5));
            unsetenv("MELODEE_TEST_WAVE_SETS_LEVEL");
        }
        // Not where it opens with a state given to it: a project's, or an undo's.
        const auto kept = rack->state(entry);
        rack->set_param(entry, level, 700);
        rack->restore(entry, kept);
        c.sync_plugins();
        wait([&] { return ready(entry); });
        for (int k = 0; k < 10; ++k) tick();
        CHECK(rack->state(entry) == kept);
        shell->set_plugins(nullptr);
        return 0;
    }
    // undo after Clear Track, a track copied over it, or its effect removed brings the plug-in back as it was
    // let go: its values and its preset, not its defaults.
    if (mode == "undo-state") {
        const unsigned gain = 2;
        wait([&] { return ready(gain); });
        const auto list = rack->programs(entry).list;
        CHECK(list.size() == 3);
        const auto high = std::find_if(list.begin(), list.end(), [](const PluginProgram& p) { return p.name == "High"; });
        CHECK(high != list.end());
        c.pick_plugin_program(entry, high->index); // a preset, then a value of its own on top of it
        wait([&] { return values(entry)[0] == 0.75 && rack->programs(entry).current == high->index; });
        set_control("Wave", 1000);
        wait([&] { return values(entry)[1] == 2; });
        const std::string preset = ref.preset;
        CHECK(!preset.empty());
        double wave = 2;
        auto as_it_was = [&] {
            wait([&] { return ready(entry); });
            CHECK(tr.engine == EngineKind::Plugin && tr.plugin == entry);
            CHECK(values(entry)[0] == 0.75 && values(entry)[1] == wave);
            CHECK(std::string(ref.preset) == preset && rack->programs(entry).current == high->index);
        };
        auto let_go = [&](unsigned at) { // the rack has dropped it, and ticked on
            wait([&] { return rack->status(at) == PluginStatus::None; });
            for (int k = 0; k < 20; ++k) tick();
        };
        // Clear Track: Pad Bank + Erase + its pad, then B3. From the master's page, where the effect is too.
        c.open(PageId::Master);
        button(SurfaceButton::PadBank, true);
        button(SurfaceButton::Erase, true);
        pad(0);
        button(SurfaceButton::Erase, false);
        button(SurfaceButton::PadBank, false);
        CHECK(ui.ask == UiState::Ask::None && !tr.used()); // Melodee 0.16 (D1-A): cleared at once, undo brings it back
        let_go(entry);
        CHECK(rack->states()[entry].empty()); // nothing uses it: the project saved now does not carry it
        undo();
        as_it_was();
        set_control("Wave", 500); // a value changed since, then cleared again: that comes back too
        wait([&] { return values(entry)[1] == 1; });
        wave = 1;
        redo();
        CHECK(!tr.used());
        let_go(entry);
        undo();
        as_it_was();
        // The kit copied over it.
        copy_track(c, 1, 0);
        CHECK(tr.engine == EngineKind::Sampler);
        let_go(entry);
        undo();
        as_it_was();
        // Its effect out of the master's chain: Erase on the chain's page.
        set_control_of(gain, "Gain", 250);
        wait([&] { return values(gain)[2] == 0.5; });
        CHECK(ui.page == PageId::Master && project.chain(master_chain).count() == 1);
        tap(SurfaceButton::Erase);
        CHECK(project.chain(master_chain).count() == 0);
        let_go(gain);
        undo();
        CHECK(project.chain(master_chain).count() == 1 && project.chain(master_chain).slots[0].params[0] == int(gain));
        wait([&] { return ready(gain); });
        CHECK(values(gain)[2] == 0.5);
        as_it_was(); // and the track's own was not touched
        // Another project: nothing of this one's comes back. The same plug-in in the same entry opens from its defaults.
        c.new_project();
        wait([&] { return rack->status(entry) == PluginStatus::None && rack->status(gain) == PluginStatus::None; });
        for (int k = 0; k < 20; ++k) tick();
        c.load_sound(0, EngineKind::Plugin, 0);
        tr.plugin = uint8_t(entry);
        std::snprintf(ref.path, sizeof(ref.path), "%s", plugin.c_str());
        wait([&] { return ready(entry); });
        CHECK(values(entry)[0] == 0.5 && values(entry)[1] == 0);
        shell->set_plugins(nullptr);
        return 0;
    }
    // Both plug-in tracks left on PANEL (their own screens). Another track picked (Pad Bank + pad, or as MIDI Remote
    // picks one), or Stage opened again from the master's page: − / + and the wheel go to that track's PANEL at once,
    // never to its PRESETS (the panel the shell reads twenty times a second still being the other track's, or none).
    if (mode == "panel-lag") {
        wait([&] { return ready(1); });
        const auto panel = stage_find(EngineKind::Plugin, StageKind::PluginScreen);
        CHECK(panel.found);
        for (unsigned t : {0u, 1u}) { ui.stage_group[t] = uint8_t(panel.at.group); ui.stage_sub[t] = uint8_t(panel.at.sub); }
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.has_screen && ui.plugin_panel.status == PluginStatus::Ready; });
        auto shown = [&] { const auto& t = project.tracks[ui.track % track_count]; return stage_page_now(ui, t, stage_skip(project, ui, t)).kind; };
        CHECK(shown() == StageKind::PluginScreen);
        // The first wheel turn on the other track's PANEL, straight after Pad Bank + pad, reaches its own screen.
        pick_track(1);
        CHECK(values(1)[0] == 0.5);
        turn(10);
        wait([&] { return values(1)[0] == 0.6; });
        wait([&] { return ui.plugin_panel.entry == 1 && ui.plugin_panel.screen; }); // drawn, so its panel names its three
        pick_track(0);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.screen; });
        // K1 straight after a track change (as MIDI Remote picks one: no button between) turns the new track's plug-in,
        // the parameter its screen names on K1 (Level), not the old track's: the very first turn, though the rack's
        // screen thread has yet to ask that screen its three for the page now in view.
        ui.settings.knob_takeover = Takeover::Instant;
        auto k1 = [&](int position, bool sync = false) {
            SurfaceEvent event;
            event.input.kind = SurfaceInput::Kind::Control;
            event.input.index = uint8_t(SurfaceControl::K1);
            event.input.value = uint8_t(position);
            event.syncing = sync;
            shell->surface(event, ++now);
        };
        const auto level = values(entry)[0];
        c.select_track(1);
        k1(127); // one turn, no tick or wait between: the shell's panel follows the pot, and the rack takes it at once
        CHECK(ui.plugin_panel.entry == 1 && ui.plugin_panel.screen && std::string(ui.plugin_panel.params[0].name) == "Level");
        wait([&] { return values(1)[0] > 0.99; });
        CHECK(values(entry)[0] == level);
        c.select_track(0);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.screen; });
        const int first = rack->programs(entry).current, second = rack->programs(1).current;
        auto none_armed = [&](SurfaceButton key, int detents) {
            tap(key);
            CHECK(!ui.preset_due);
            turn(detents);
            CHECK(!ui.preset_due && shown() == StageKind::PluginScreen);
        };
        pick_track(1);
        none_armed(SurfaceButton::Plus, 1);
        c.select_track(0); // as MIDI Remote picks a track: no button between
        none_armed(SurfaceButton::Minus, -1);
        c.select_track(1);
        c.open(PageId::Master);
        for (int k = 0; k < 30; ++k) tick();
        c.open(PageId::Stage);
        none_armed(SurfaceButton::Plus, 1);
        c.stage_tick(UINT32_MAX);
        for (int k = 0; k < 20; ++k) tick();
        CHECK(rack->programs(entry).current == first && rack->programs(1).current == second);
        shell->set_plugins(nullptr);
        return 0;
    }
    // The three a screen names follow its state: Test Sine's K1 is Level, or Wave with its Mode up. Track 2's Mode put
    // up while track 1's page is in view (track 2's screen not asked its three meanwhile), then track 2 picked as MIDI
    // Remote picks it and K1 turned at once: the turn waits for the screen thread to ask the screen its three, and
    // goes to Wave, the one it names now; Level, the one it named before, stays as it was.
    if (mode == "screen-mode") {
        wait([&] { return ready(1); });
        const auto panel = stage_find(EngineKind::Plugin, StageKind::PluginScreen);
        CHECK(panel.found);
        for (unsigned t : {0u, 1u}) { ui.stage_group[t] = uint8_t(panel.at.group); ui.stage_sub[t] = uint8_t(panel.at.sub); }
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.screen; });
        c.select_track(1);
        wait([&] { return ui.plugin_panel.entry == 1 && ui.plugin_panel.screen; }); // drawn, so its panel names its three
        CHECK(std::string(ui.plugin_panel.params[0].name) == "Level");
        c.select_track(0);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.screen; });
        rack->set_param_index(1, rack->live_generation(1), 2, plugin_param_max); // Mode up, out of view
        for (int k = 0; k < 20; ++k) tick();
        const auto before = values(1);
        ui.settings.knob_takeover = Takeover::Instant;
        SurfaceEvent turn_k1;
        turn_k1.input.kind = SurfaceInput::Kind::Control;
        turn_k1.input.index = uint8_t(SurfaceControl::K1);
        turn_k1.input.value = 127;
        c.select_track(1);
        shell->surface(turn_k1, ++now); // at once: no tick between
        wait([&] { return values(1)[1] == 2; }); // Wave to its top
        CHECK(values(1)[0] == before[0]);
        wait([&] { return std::string(ui.plugin_panel.params[0].name) == "Wave"; }); // and the card says so, read again
        shell->set_plugins(nullptr);
        return 0;
    }
    // A turn held for a page whose screen cannot be asked its three yet is given on that page only, not when the page
    // is opened again later. Track 2's plug-in busy loading a preset (its main lock held, so its screen cannot answer),
    // its page left and opened again, K1 turned (held), Song opened, the load let finish, then track 2's page again:
    // the old turn is not given then.
    if (mode == "screen-held") {
        wait([&] { return ready(1) && rack->programs(1).list.size() >= 2; });
        const auto panel = stage_find(EngineKind::Plugin, StageKind::PluginScreen);
        CHECK(panel.found);
        for (unsigned t : {0u, 1u}) { ui.stage_group[t] = uint8_t(panel.at.group); ui.stage_sub[t] = uint8_t(panel.at.sub); }
        c.open(PageId::Stage);
        c.select_track(1);
        wait([&] { return ui.plugin_panel.entry == 1 && ui.plugin_panel.screen; }); // drawn: its panel names its three
        for (int k = 0; k < 20; ++k) tick();
        ui.settings.knob_takeover = Takeover::Instant;
        std::ofstream(preset_hold) << "hold";
        const auto list = rack->programs(1).list;
        rack->select_program(1, list[1].index); // the rack's thread loads it, and waits holding the plug-in's lock
        const auto started = std::chrono::steady_clock::now();
        while (!fs::exists(fs::path(preset_hold.string() + ".in")) && std::chrono::steady_clock::now() - started < patience)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        CHECK(fs::exists(fs::path(preset_hold.string() + ".in")));
        // No tick while it waits: a panel read would wait on that lock too. The rack told of each page by hand.
        auto view = [&](PageId page) { c.open(page); c.tell_screen_view(); std::this_thread::sleep_for(std::chrono::milliseconds(60)); };
        view(PageId::Song);
        view(PageId::Stage); // back on track 2's page: its screen not asked its three again (busy)
        SurfaceEvent turn_k1;
        turn_k1.input.kind = SurfaceInput::Kind::Control;
        turn_k1.input.index = uint8_t(SurfaceControl::K1);
        turn_k1.input.value = 127;
        shell->surface(turn_k1, ++now); // held
        view(PageId::Song);
        fs::remove(preset_hold);
        wait([&] { return rack->programs(1).current == list[1].index; });
        for (int k = 0; k < 20; ++k) tick();
        const auto loaded = values(1);
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.entry == 1 && ui.plugin_panel.screen; }); // back, its three asked again
        for (int k = 0; k < 40; ++k) tick();
        CHECK(values(1) == loaded);
        shell->set_plugins(nullptr);
        return 0;
    }
    // The screen thread still at track 1's screen, asking its three, when track 2 is picked and K1 turned at once: that
    // turn is held for track 2's page, and what the thread was at then ends without letting it go.
    if (mode == "screen-late") {
        wait([&] { return ready(1); });
        const auto panel = stage_find(EngineKind::Plugin, StageKind::PluginScreen);
        CHECK(panel.found);
        for (unsigned t : {0u, 1u}) { ui.stage_group[t] = uint8_t(panel.at.group); ui.stage_sub[t] = uint8_t(panel.at.sub); }
        c.open(PageId::Stage);
        for (unsigned t : {1u, 0u}) { // both drawn, so each one's panel names its three
            c.select_track(t);
            wait([&] { return ui.plugin_panel.entry == project.tracks[t].plugin && ui.plugin_panel.screen; });
        }
        wait([&] { return rack->screen_settled(); });
        ui.settings.knob_takeover = Takeover::Instant;
        const auto first = values(entry);
        std::ofstream(controls_hold) << "hold";
        ScreenInput wheel;
        wheel.key = ScreenKey::Wheel; wheel.value = 0; // no turn at all, but its screen is drawn and asked again
        CHECK(rack->screen_input(entry, wheel));
        const auto started = std::chrono::steady_clock::now();
        while (!fs::exists(fs::path(controls_hold.string() + ".in")) && std::chrono::steady_clock::now() - started < patience)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        CHECK(fs::exists(fs::path(controls_hold.string() + ".in")));
        SurfaceEvent turn_k1;
        turn_k1.input.kind = SurfaceInput::Kind::Control;
        turn_k1.input.index = uint8_t(SurfaceControl::K1);
        turn_k1.input.value = 127;
        c.select_track(1);
        shell->surface(turn_k1, ++now);
        CHECK(ui.plugin_panel.entry == 1 && ui.plugin_panel.screen);
        fs::remove(controls_hold);
        wait([&] { return values(1)[0] > 0.99; });
        CHECK(values(entry) == first);
        shell->set_plugins(nullptr);
        return 0;
    }
    // The whole PRESETS list of track 1's plug-in open, then track 1 copied onto track 4 (Pad Bank + B3 COPY + pad 1 +
    // pad 4): the copy gets a plug-in entry of its own at once. The list then is never track 1's while track 4 is in
    // hand, so a preset picked there never changes track 1's sound. copy-presets-late: every entry in use, so the copy
    // shares track 1's plug-in (the list is both tracks') until an entry is free, and gets one at the next tick
    // (split_shared_plugins); the list follows it then.
    if (mode == "copy-presets" || late) {
        wait([&] { return ready(1); });
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.programs == 3; });
        tap(SurfaceButton::WheelPush);
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == entry);
        button(SurfaceButton::PadBank, true);
        tap(SurfaceButton::TopRight); // COPY
        pad(0);
        pad(3);
        button(SurfaceButton::PadBank, false);
        for (int k = 0; k < 20; ++k) tick();
        auto& t4 = project.tracks[3];
        if (late) {
            CHECK(ui.track == 3 && t4.engine == EngineKind::Plugin && t4.plugin == entry);
            CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == entry);
            c.set_effect(4, 0, EffectKind::None); // taken off with no undo step left naming its entry (one gone past the 32 kept)
            CHECK(!c.edits.can_redo());
            tick();
        }
        CHECK(ui.track == 3 && t4.engine == EngineKind::Plugin && t4.plugin != entry && tr.plugin == entry);
        CHECK(ui.page != PageId::PluginPresets || ui.presets_entry == t4.plugin);
        wait([&] { return ready(t4.plugin); });
        if (ui.page != PageId::PluginPresets) { // back on track 4's Stage, on its own page; its PRESETS: Push opens its list
            CHECK(ui.page == PageId::Stage);
            // The list closed: the track's page as it was (B1's first). copy-presets-late: the list followed the
            // shared plug-in first, so that track went to its PRESETS then.
            if (late) CHECK(stage_page_now(ui, t4, false).kind == StageKind::PluginSound);
            else CHECK(ui.stage_group[3] == 0 && ui.stage_sub[3] == 0);
            CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
            wait([&] { return ui.plugin_panel.entry == t4.plugin && ui.plugin_panel.programs == 3; });
            tap(SurfaceButton::WheelPush);
        }
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == t4.plugin);
        const auto list = rack->programs(t4.plugin).list;
        const auto rows = preset_rows(list, "", rack->programs(t4.plugin).current);
        turn(1 - int(ui.presets_cursor));
        tap(SurfaceButton::WheelPush);
        wait([&] { return rack->programs(t4.plugin).current == list[rows[1].at].index; });
        for (int k = 0; k < 20; ++k) tick();
        CHECK(rack->programs(entry).current < 0 && ref.preset[0] == 0); // track 1's plug-in: as it was
        shell->set_plugins(nullptr);
        return 0;
    }
    // TRANSPORT off, a plug-in hears the song stopped throughout: Play, a locate and Stop wake nothing. Turning its
    // TRANSPORT on runs it once, so it hears the song as it is now; turning it off again, the same.
    if (deaf) {
        const unsigned gain = 2;
        auto heard = [&] {
            auto bytes = rack->state(gain);
            CHECK(bytes.size() == 4 + 6 * sizeof(double));
            std::array<double, 6> v;
            std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
            return std::pair<int, int> {int(v[3]), int(v[5])}; // playing, calls
        };
        wait([&] { return ready(gain) && rack->idling(gain); });
        const int before = heard().second;
        CHECK(host->send({Command::Type::Play}));
        for (int k = 0; k < 40; ++k) tick();
        Command jump {Command::Type::Locate};
        jump.position = 0;
        CHECK(host->send(jump));
        for (int k = 0; k < 40; ++k) tick();
        CHECK(heard().second == before && rack->idling(gain));
        c.toggle_plugin_transport(gain); // TRANSPORT on
        tick();
        CHECK(heard().second > before && heard().first == 1);
        wait([&] { return rack->idling(gain); });
        const int on = heard().second;
        c.toggle_plugin_transport(gain); // and off again
        tick();
        CHECK(heard().second > on && heard().first == 0);
        wait([&] { return rack->idling(gain); });
        const int off = heard().second;
        CHECK(host->send({Command::Type::Stop}));
        for (int k = 0; k < 40; ++k) tick();
        CHECK(heard().second == off);
        shell->set_plugins(nullptr);
        return 0;
    }
    // At the MPC's 44.1 kHz, 127 BPM and swing 60 the engine's song position wobbles a little about a straight line
    // (ticks on a block's edge, swung ticks). A sleeping effect sleeps on while the song plays with nothing changed;
    // a locate by a sixteenth and Stop still wake it, each for its block.
    if (steady) {
        const unsigned gain = 2;
        struct Heard { int playing; double beats; int calls; };
        auto heard = [&] {
            auto bytes = rack->state(gain);
            CHECK(bytes.size() == 4 + 6 * sizeof(double));
            std::array<double, 6> v;
            std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
            return Heard {int(v[3]), v[4], int(v[5])};
        };
        wait([&] { return ready(entry) && ready(gain) && rack->idling(gain); });
        CHECK(host->send({Command::Type::Play}));
        for (int k = 0; k < 400; ++k) tick(); // over a second of song: woken by Play, asleep again
        CHECK(rack->idling(gain));
        const int before = heard().calls;
        int awake = 0;
        for (int k = 0; k < 1500; ++k) { tick(); awake += rack->idling(gain) ? 0 : 1; }
        CHECK(heard().calls == before && awake == 0);
        const auto at = heard();
        Command back {Command::Type::Locate};
        back.position = host->ticks() - sixteenth_ticks; // a sixteenth back
        CHECK(host->send(back));
        tick();
        CHECK(heard().calls > at.calls && heard().playing == 1);
        for (int k = 0; k < 400; ++k) tick();
        const int still = heard().calls;
        CHECK(host->send({Command::Type::Stop}));
        tick();
        CHECK(heard().calls > still && heard().playing == 0);
        shell->set_plugins(nullptr);
        return 0;
    }
    // A sleeping plug-in given a preset (one of its own, or a user preset, which opens it again with that state): it is
    // run for at least the next block, so it can take the new values; one nobody touched sleeps on.
    if (mode == "load-wake") {
        auto calls = [&] {
            auto bytes = rack->state(entry);
            CHECK(bytes.size() == 4 + 6 * sizeof(double));
            double v[6];
            std::memcpy(v, bytes.data() + 4, sizeof(v));
            return int(v[5]);
        };
        auto asleep_then = [&](auto load) { // asleep a while, then the load: run for the block after it
            wait([&] { return ready(entry) && rack->idling(entry); });
            const int before = calls();
            for (int k = 0; k < 40; ++k) tick();
            CHECK(calls() == before && rack->idling(entry));
            load();
        };
        wait([&] { return ready(entry) && rack->programs(entry).list.size() == 3; });
        const auto list = rack->programs(entry).list;
        int was = 0;
        asleep_then([&] { was = calls(); c.pick_plugin_program(entry, list[1].index); }); // as PRESETS or a companion screen picks
        wait([&] { return rack->programs(entry).current == list[1].index && calls() > was; });
        // A user preset: saved, then loaded while it sleeps (the rack opens it again with the preset's state).
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        c.open(PageId::Stage);
        button(SurfaceButton::Shift, true);
        tap(SurfaceButton::SampleSelect);
        button(SurfaceButton::Shift, false);
        CHECK(ui.name.target == NameTarget::PluginPreset);
        tap(SurfaceButton::TopRight);
        wait([&] { return rack->programs(entry).list.size() == 4 && !rack->programs(entry).finding; });
        c.open(PageId::Master);
        asleep_then([&] { rack->load_user_preset(entry, "My Patch"); });
        wait([&] { return ready(entry) && std::string(ref.preset) == "/user/My Patch"; });
        wait([&] { return !rack->idling(entry) && calls() > 0; });
        shell->set_plugins(nullptr);
        return 0;
    }
    // A plug-in effect picked into an empty slot (the effect picker's Plug-ins, from a chain's plus) is one undo step:
    // undo empties the slot again, redo brings the effect back as it was, its values too.
    if (mode == "effect-undo") {
        const auto& master = project.chain(master_chain);
        CHECK(master.count() == 0);
        c.open(PageId::Master);
        c.open_plugin_picker(UiState::PluginTarget::Effect, master_chain, 0);
        listing("Plugins", 1);
        tap(SurfaceButton::WheelPush); // the fixture's library: its three plug-ins
        listing("Test.clap", 3);
        const auto rows = rack->view().files;
        const int gain_row = rows[0].name == "Test Gain" ? 0 : 1;
        CHECK(rows[size_t(gain_row)].name == "Test Gain");
        turn(gain_row - int(ui.plugins_cursor));
        const size_t steps = c.edits.size();
        tap(SurfaceButton::WheelPush);
        CHECK(master.count() == 1 && master.slots[0].kind == plugin_effect_kind && c.edits.size() == steps + 1);
        const unsigned gain = unsigned(master.slots[0].params[0]);
        wait([&] { return ready(gain); });
        set_control_of(gain, "Gain", 250);
        wait([&] { return values(gain)[2] == 0.5; });
        c.open(PageId::Master);
        undo();
        CHECK(master.count() == 0);
        wait([&] { return rack->status(gain) == PluginStatus::None; });
        for (int k = 0; k < 20; ++k) tick();
        redo();
        CHECK(master.count() == 1 && master.slots[0].kind == plugin_effect_kind && unsigned(master.slots[0].params[0]) == gain);
        wait([&] { return ready(gain); });
        CHECK(values(gain)[2] == 0.5);
        shell->set_plugins(nullptr);
        return 0;
    }
    // A program picked by a companion screen (Context::pick_plugin_program) for a frozen track's plug-in asks to
    // unfreeze first, as PRESETS and Stage do; not frozen, it loads.
    if (mode == "companion-frozen") {
        wait([&] { return ready(entry) && rack->programs(entry).list.size() == 3; });
        const auto list = rack->programs(entry).list;
        c.freeze_requested[0].state = FreezeState::Frozen;
        c.pick_plugin_program(entry, list[1].index);
        CHECK(ui.ask == UiState::Ask::Unfreeze);
        tap(SurfaceButton::TopLeft);
        for (int k = 0; k < 20; ++k) tick();
        CHECK(rack->programs(entry).current < 0 && ref.preset[0] == 0);
        c.freeze_requested[0] = {};
        c.pick_plugin_program(entry, list[1].index);
        wait([&] { return rack->programs(entry).current == list[1].index; });
        shell->set_plugins(nullptr);
        return 0;
    }
    // Push on a preset in the whole PRESETS list of a frozen track's plug-in asks to unfreeze first, as a turn on Stage
    // does; B1 there leaves its sound as it was. Not frozen, Push loads it.
    if (mode == "presets-frozen") {
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.programs == 3; });
        tap(SurfaceButton::WheelPush); // the whole list
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == entry);
        const auto list = rack->programs(entry).list;
        const auto rows = preset_rows(list, "", -1);
        turn(1 - int(ui.presets_cursor));
        c.freeze_requested[0].state = FreezeState::Frozen;
        tap(SurfaceButton::WheelPush);
        CHECK(ui.ask == UiState::Ask::Unfreeze);
        tap(SurfaceButton::TopLeft); // not now
        for (int k = 0; k < 20; ++k) tick();
        CHECK(ui.ask == UiState::Ask::None && rack->programs(entry).current < 0 && ref.preset[0] == 0);
        c.freeze_requested[0] = {};
        tap(SurfaceButton::WheelPush);
        wait([&] { return rack->programs(entry).current == list[rows[1].at].index; });
        shell->set_plugins(nullptr);
        return 0;
    }
    // A value set while its slot is bypassed (so it is run in no block) reaches the plug-in all the same: what it saves is
    // what its page shows. Off and on again after it: still that value.
    if (mode == "bypassed-turn") {
        const unsigned gain = 3;
        wait([&] { return ready(gain); });
        CHECK(values(gain)[2] == 1);
        c.toggle_bypass(0, 0);
        CHECK(project.chain(0).slots[0].bypass);
        for (int k = 0; k < 40; ++k) tick();
        set_control_of(gain, "Gain", 250);
        wait([&] { return values(gain)[2] == 0.5; });
        PluginPanel panel;
        rack->panel(gain, 0, panel);
        CHECK(panel.params[0].value == 250);
        c.toggle_bypass(0, 0);
        for (int k = 0; k < 40; ++k) tick();
        CHECK(values(gain)[2] == 0.5);
        shell->set_plugins(nullptr);
        return 0;
    }
    // A plug-in effect's full page open on its chain, then another track picked, or its slot bypassed by something else:
    // the page goes, and the chain page takes Minus / Plus, Mute and Push again.
    if (mode == "effect-page") {
        const unsigned gain = 3;
        for (unsigned k = 0; k < 3; ++k) c.set_effect(1, k, EffectKind(1 + k));
        wait([&] { return ready(gain); });
        c.open(PageId::Rack);
        auto full_page = [&] {
            wait([&] { return ui.plugin_panel.entry == gain && plugin_screen_place(project, ui).area == 1; });
            tap(SurfaceButton::WheelPush);
            CHECK(ui.fx_panel);
            for (int k = 0; k < 40; ++k) tick(); // drawn a while: it stays
            CHECK(ui.fx_panel && ui.plugin_panel.screen);
        };
        full_page();
        pick_track(1);
        CHECK(ui.track == 1 && ui.page == PageId::Rack && !ui.fx_panel);
        tap(SurfaceButton::Plus);
        CHECK(ui.fx_cursor[UiState::cursor_of(1)] == 1);
        tap(SurfaceButton::Mute);
        CHECK(project.chain(1).slots[1].bypass && !ui.mute_latch);
        tap(SurfaceButton::WheelPush);
        CHECK(ui.sheet_open);
        ui.sheet_open = false;
        pick_track(0);
        CHECK(!ui.fx_panel);
        full_page();
        c.toggle_bypass(0, 0); // as an undo or MIDI Remote does under it
        tick();
        CHECK(!ui.fx_panel);
        tap(SurfaceButton::Mute);
        CHECK(!project.chain(0).slots[0].bypass && !ui.mute_latch);
        full_page();
        c.prints.freeze[0].state = FreezeState::Deep; // its track deep-frozen under it: its plug-ins are let go
        c.prints.freeze[0].set(0, true);
        wait([&] { return rack->asleep(gain) && ui.plugin_panel.entry == gain && ui.plugin_panel.status == PluginStatus::None; });
        tick();
        CHECK(!ui.fx_panel);
        tap(SurfaceButton::Plus);
        CHECK(ui.fx_cursor[UiState::cursor_of(0)] == 1);
        c.prints.freeze[0] = {};
        wait([&] { return ready(gain); });
        shell->set_plugins(nullptr);
        return 0;
    }
    // A user preset picked is one undo step, as one of the plug-in's own is: undo brings back the sound before it, a value
    // turned by hand since the last preset included, and its name; redo the preset. One in by MIDI keeps none.
    if (mode == "undo-user-preset") {
        wait([&] { return ready(entry); });
        auto keep_as = [&](const char* name, int level) {
            set_control("Level", level);
            wait([&] { return std::abs(values(entry)[0] - level / 1000.0) < 1e-6; });
            rack->save_user_preset(entry, rack->preset_generation(entry), name);
            wait([&] { return std::string(ref.preset) == std::string("/user/") + name; });
        };
        auto place = [&](const std::string& name) {
            const auto list = rack->programs(entry).list;
            for (size_t n = 0; n < list.size(); ++n) if (list[n].user() && list[n].name == name) return int(n);
            return -1;
        };
        auto heard = [&](double level, const char* preset) {
            wait([&] { return ready(entry) && std::abs(values(entry)[0] - level) < 1e-6; });
            CHECK(std::string(ref.preset) == preset);
        };
        keep_as("Mine", 900);
        keep_as("Other", 330);
        set_control("Level", 250); // by hand, on top of Other
        heard(0.25, "/user/Other");
        const size_t steps = c.edits.size();
        c.choose_plugin_program(entry, place("Mine"));
        heard(0.9, "/user/Mine");
        CHECK(c.edits.size() == steps + 1);
        undo();
        heard(0.25, "/user/Other");
        redo();
        heard(0.9, "/user/Mine");
        c.midi_program(1, unsigned(place("Other")));
        heard(0.33, "/user/Other");
        CHECK(c.edits.size() == steps + 1);
        shell->set_plugins(nullptr);
        return 0;
    }
    // A preset turned on Stage's PRESETS, and within the quarter second before it loads, the PRESETS list of an effect
    // on the track's chain opened (its slot's sheet): the turn still lands on the track's plug-in, and the effect's
    // list takes the cursor over only then; the effect plays on as it was.
    if (mode == "turn-effect") {
        const unsigned gain = 3;
        wait([&] { return ready(entry) && ready(gain) && rack->programs(gain).list.size() == 1; });
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.programs == 3; });
        const auto list = rack->programs(entry).list;
        CHECK(rack->programs(entry).current < 0);
        turn(1); // none yet: the first
        CHECK(ui.preset_due && ui.turn_entry == entry && ui.turn_at == 0);
        c.open(PageId::Rack);
        c.open_plugin_presets(gain);
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == gain);
        c.stage_tick(now += stage_preset_ms);
        wait([&] { return rack->programs(entry).current == list[0].index; });
        for (int k = 0; k < 20; ++k) tick();
        CHECK(rack->programs(gain).current < 0 && ui.presets_entry == gain);
        shell->set_plugins(nullptr);
        return 0;
    }
    // Track 1 in hand and frozen: a plug-in that plays no part of its print is edited without asking. Test Gain on the
    // master's chain, by K1 on Master and by a companion screen's edit; Test Gain on track 1's own chain, by K1 on Rack
    // while track 1 is frozen Pre FX (that print holds no chain). Their cards carry no snowflake then. Frozen Post FX,
    // K1 on track 1's chain asks about track 1, and its card has the snowflake; with its slot bypassed, it does not.
    if (mode == "frozen-elsewhere") {
        const unsigned master_gain = 2, own_gain = 3;
        wait([&] { return ready(entry) && ready(master_gain) && ready(own_gain); });
        ui.settings.knob_takeover = Takeover::Instant;
        auto k1 = [&](int position, bool sync = false) {
            SurfaceEvent event;
            event.input.kind = SurfaceInput::Kind::Control;
            event.input.index = uint8_t(SurfaceControl::K1);
            event.input.value = uint8_t(position);
            event.syncing = sync;
            shell->surface(event, ++now);
        };
        auto k1_frozen = [&](PrintTap tap) { // K1's card as drawn with track 1 frozen at that tap: its snowflake
            shell->snapshot(*drawn, now);
            drawn->freeze[0].state = FreezeState::Frozen;
            drawn->freeze[0].tap = tap;
            return cards_of(*drawn)[0].frozen;
        };
        auto& frozen = c.freeze_requested[0];
        frozen.state = FreezeState::Frozen; // Post FX
        c.open(PageId::Master);
        ui.fx_cursor[UiState::cursor_of(master_chain)] = 0;
        wait([&] { return ui.plugin_panel.entry == master_gain && ui.plugin_panel.rows; });
        CHECK(!k1_frozen(PrintTap::PostFx));
        k1(0, true);
        k1(127); // Gain to its top
        CHECK(ui.ask == UiState::Ask::None);
        wait([&] { return values(master_gain)[2] == 2; });
        c.apply({Binding::Kind::PluginParam, plugin_binding(master_gain, plugin_index_slot), 0, plugin_param_max, 0}, 250); // a companion's edit
        CHECK(ui.ask == UiState::Ask::None);
        wait([&] { return values(master_gain)[2] == 0.5; });
        frozen.tap = PrintTap::PreFx;
        c.open(PageId::Rack);
        ui.fx_cursor[UiState::cursor_of(0)] = 0;
        wait([&] { return ui.plugin_panel.entry == own_gain && ui.plugin_panel.rows; });
        CHECK(!k1_frozen(PrintTap::PreFx) && k1_frozen(PrintTap::PostFx));
        k1(0, true);
        k1(127);
        CHECK(ui.ask == UiState::Ask::None);
        wait([&] { return values(own_gain)[2] == 2; });
        frozen.tap = PrintTap::PostFx; // its chain in the print
        k1(0);
        CHECK(ui.ask == UiState::Ask::Unfreeze && ui.ask_target == 0);
        tap(SurfaceButton::TopLeft); // not now
        for (int k = 0; k < 20; ++k) tick();
        CHECK(ui.ask == UiState::Ask::None && values(own_gain)[2] == 2);
        frozen = {};
        c.toggle_bypass(0, 0); // its slot bypassed: it passes the sound through, and plays no part of a print
        CHECK(project.chain(0).slots[0].bypass);
        frozen.state = FreezeState::Frozen; // Post FX
        CHECK(!k1_frozen(PrintTap::PostFx));
        k1(0);
        CHECK(ui.ask == UiState::Ask::None && ui.plugin_panel.params[0].value == 0);
        frozen = {};
        c.toggle_bypass(0, 0); // on again: the plug-in, run once more, has the value it was given
        wait([&] { return values(own_gain)[2] == 0; });
        shell->set_plugins(nullptr);
        return 0;
    }
    // A deep freeze lets track 1's plug-in go (PluginRack::sync with its track asleep) while the rack's thread is busy
    // opening another (60 ms), so the freeze's Sleep, which takes the plug-in's state, is still to run. Its track
    // cleared then, or woken again, before it runs: the plug-in comes back as it was edited, not as it was opened.
    if (mode == "freeze-race") {
        wait([&] { return ready(entry) && ready(1); });
        const auto fresh = rack->state(entry); // as opened: what another project's file gives this entry below
        set_control("Wave", 1000);
        wait([&] { return values(entry)[1] == 2; });
        setenv("MELODEE_TEST_SLOW_OPEN", "1", 1);
        auto busy_then_frozen = [&] {
            rack->reload(1);
            rack->sync(project, 0); // the other plug-in opening again, on the rack's thread
            rack->sync(project, 1); // track 1 deep frozen: its plug-in to sleep once that is done
            CHECK(rack->asleep(entry));
        };
        busy_then_frozen();
        tr.engine = EngineKind::None; // cleared, the Sleep still to run
        rack->sync(project, 1);
        wait([&] { return ready(1) && rack->status(entry) == PluginStatus::None; });
        for (int k = 0; k < 20; ++k) tick();
        tr.engine = EngineKind::Plugin; // and back (an undo)
        tr.plugin = uint8_t(entry);
        wait([&] { return ready(entry); });
        CHECK(values(entry)[1] == 2);
        set_control("Wave", 500);
        wait([&] { return values(entry)[1] == 1; });
        busy_then_frozen();
        rack->sync(project, 0); // thawed before the Sleep ran
        wait([&] { return ready(entry) && ready(1); });
        for (int k = 0; k < 20; ++k) tick();
        CHECK(values(entry)[1] == 1);
        // Another project opens while the Sleep waits, the same plug-in in the same entry and awake there: it opens with
        // that project's state, not this one's edits.
        PluginStates next {};
        next[entry] = fresh;
        next[1] = fresh;
        busy_then_frozen();
        rack->set_states(next);
        rack->sync(project, 0);
        CHECK(rack->state(entry) == fresh); // what a save now would keep
        wait([&] { return ready(entry) && ready(1); });
        for (int k = 0; k < 20; ++k) tick();
        CHECK(values(entry)[1] == 0);
        // Another project opens in which that track is deep frozen: the Sleep keeps that project's state for the thaw.
        set_control("Wave", 1000);
        wait([&] { return values(entry)[1] == 2; });
        rack->set_states(next);
        rack->sync(project, 1);
        CHECK(rack->state(entry) == fresh);
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (rack->status(entry) != PluginStatus::None && std::chrono::steady_clock::now() < until) // no tick: it would wake it
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        std::this_thread::sleep_for(std::chrono::milliseconds(300)); // the rack's thread lets it go
        CHECK(rack->state(entry) == fresh);
        rack->sync(project, 0); // thawed: opened with it
        wait([&] { return ready(entry) && ready(1); });
        CHECK(values(entry)[1] == 0);
        // Another project opens (set_states), or a state is put back (restore), while the plug-in is opening again with
        // the state it had, and that load is done before the shell's next sync: the plug-in it opened is not this
        // state's. A read then (a save, a copy's clone) gives the state put in, and the next sync opens it with that.
        for (bool whole : {true, false}) {
            set_control("Wave", 1000);
            wait([&] { return values(entry)[1] == 2; });
            rack->reload(entry);
            rack->sync(project, 0); // opening again (60 ms), with Wave 2
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            CHECK(rack->status(entry) == PluginStatus::Loading);
            if (whole) rack->set_states(next);
            else rack->restore(entry, fresh);
            std::this_thread::sleep_for(std::chrono::milliseconds(300)); // no tick: the load is done meanwhile
            CHECK(rack->state(entry) == fresh);
            rack->sync(project, 0);
            wait([&] { return ready(entry) && ready(1); });
            for (int k = 0; k < 20; ++k) tick();
            CHECK(values(entry)[1] == 0 && rack->state(entry) == fresh);
        }
        unsetenv("MELODEE_TEST_SLOW_OPEN");
        shell->set_plugins(nullptr);
        return 0;
    }
    // A plug-in its gate has put to sleep hears the transport change: on Play, on a jump and on Stop it runs the very
    // block that carries the new transport, with that block's song position; with no change it sleeps on.
    if (mode == "transport-wake") {
        const unsigned gain = 2;
        struct Heard { int playing; double beats; int calls; };
        auto heard = [&](unsigned at) {
            auto bytes = rack->state(at);
            CHECK(bytes.size() == 4 + 6 * sizeof(double));
            std::array<double, 6> v;
            std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
            return Heard {int(v[3]), v[4], int(v[5])};
        };
        auto sleeps_on = [&](unsigned at) { // no change: no process call for a while
            const int calls = heard(at).calls;
            for (int k = 0; k < 40; ++k) tick();
            CHECK(rack->idling(at) && heard(at).calls == calls);
        };
        wait([&] { return ready(entry) && ready(gain); });
        wait([&] { return rack->idling(entry) && rack->idling(gain); }); // stopped, silent: both asleep
        sleeps_on(entry);
        sleeps_on(gain);
        const int effect_before = heard(gain).calls;
        CHECK(host->send({Command::Type::Play}));
        tick(); // the block that starts the song
        CHECK(heard(gain).calls > effect_before && heard(gain).playing == 1 && heard(gain).beats < 0.25);
        CHECK(heard(entry).playing == 1); // an instrument is run while the song plays anyway
        wait([&] { return rack->idling(gain); }); // the effect asleep again, the song playing on
        sleeps_on(gain);
        const auto before_jump = heard(gain);
        CHECK(before_jump.playing == 1 && before_jump.beats > 0.5);
        Command jump {Command::Type::Locate};
        jump.position = 0; // back to the patterns' top
        CHECK(host->send(jump));
        tick();
        CHECK(heard(gain).calls > before_jump.calls && heard(gain).playing == 1 && heard(gain).beats < 0.25);
        wait([&] { return rack->idling(gain); });
        sleeps_on(gain);
        // A Stop and a Play taken before one block, at the same place: playing before and after, the place as it was.
        // That block is run all the same.
        const auto before_turns = heard(gain);
        Command again {Command::Type::Play};
        again.position = host->ticks(); // where it is
        CHECK(host->send({Command::Type::Stop}) && host->send(again));
        tick();
        CHECK(heard(gain).calls > before_turns.calls && heard(gain).playing == 1);
        wait([&] { return rack->idling(gain); });
        const int instrument_before = heard(entry).calls, effect_still = heard(gain).calls;
        CHECK(host->send({Command::Type::Stop}));
        tick(); // the block that stops it: the effect asleep, the instrument quiet long enough to sleep at once
        CHECK(heard(gain).calls > effect_still && heard(gain).playing == 0);
        CHECK(heard(entry).calls > instrument_before && heard(entry).playing == 0);
        wait([&] { return rack->idling(entry) && rack->idling(gain); }); // and both sleep again
        sleeps_on(entry);
        sleeps_on(gain);
        // Stopped, a Play and a Stop taken before one block: stopped before and after, and that block run too.
        const int effect_stopped = heard(gain).calls;
        CHECK(host->send({Command::Type::Play}) && host->send({Command::Type::Stop}));
        tick();
        CHECK(heard(gain).calls > effect_stopped && heard(gain).playing == 0);
        shell->set_plugins(nullptr);
        return 0;
    }
    // Test Gain on the master's chain, keyed by track 1 through its SIDECHAIN page; and its own page (it draws one).
    if (side) {
        const unsigned gain = 2;
        auto& slot = project.chain(master_chain).slots[0];
        auto resets = [&] {
            auto bytes = rack->state(gain);
            CHECK(bytes.size() == 4 + 4 * sizeof(double));
            std::array<double, 4> v;
            std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
            return int(v[3]);
        };
        auto loudest = [&](unsigned blocks) {
            int64_t most = 0;
            for (unsigned b = 0; b < blocks; ++b) {
                tick();
                for (auto x : audio) most = std::max(most, int64_t(std::llabs(int64_t(x))));
            }
            return double(most);
        };
        wait([&] { return ready(entry) && ready(gain); });
        c.open(PageId::Master);
        wait([&] { return ui.plugin_panel.entry == gain && ui.plugin_panel.screen; }); // its own strip under the slots
        CHECK(ui.plugin_panel.side && !ui.plugin_panel.key_row && ui.plugin_panel.rows == 2);
        CHECK(plugin_screen_place(project, ui).area == 1);
        turn(1); // one turn on: SIDECHAIN, KEY on K1
        tick();
        CHECK(ui.plugin_panel.key_row && !ui.plugin_panel.screen && std::string(ui.plugin_panel.page_name) == "SIDECHAIN");
        const auto cards = door_effect_cards(project, ui, master_chain, false);
        CHECK(cards[0].kind == Binding::Kind::FxKey && cards[0].value == 0 && cards[1].kind != Binding::Kind::FxKey);
        tap(SurfaceButton::WheelPush); // its full page is its own, not SIDECHAIN
        wait([&] { return ui.fx_panel && ui.plugin_panel.screen; });
        CHECK(!ui.plugin_panel.key_row && plugin_screen_place(project, ui).area == 0);
        tap(SurfaceButton::TopRight); // B3: the chain
        CHECK(!ui.fx_panel);
        wait([&] { return ui.plugin_panel.screen; });
        turn(1);
        tick();
        CHECK(ui.plugin_panel.key_row);
        turn(-1); // back: its strip
        wait([&] { return ui.plugin_panel.screen; });
        CHECK(!ui.plugin_panel.key_row);
        // Track 1 plays through the master; its key heard as well, twice as loud. KEY off again: as before.
        CHECK(host->send({Command::Type::NoteOn, 0, 0, 69, 100}));
        loudest(100);
        const double alone = loudest(200);
        CHECK(alone > 1000000);
        c.set_effect_key(master_chain, 0, fx_key_track(0));
        CHECK(slot.key == fx_key_track(0));
        loudest(20);
        const double keyed = loudest(200);
        CHECK(keyed > alone * 1.5);
        c.set_effect_key(master_chain, 0, 0);
        loudest(20);
        const double off = loudest(200);
        CHECK(std::fabs(off - alone) < alone * 0.01);
        CHECK(host->send({Command::Type::NoteOff, 0, 0, 69, 0}));
        // Stop while stopped, its slot bypassed: let go though nothing runs it, so the first block it plays again is
        // whole, cleared before it. Not bypassed: cleared by the block after the one that fades it.
        CHECK(!host->playing() && resets() == 0);
        c.toggle_bypass(master_chain, 0);
        loudest(4);
        c.stop();
        loudest(4);
        CHECK(resets() == 0); // not run
        c.toggle_bypass(master_chain, 0);
        set_control_of(gain, "Gain", 400); // it runs a block for it
        tick();
        CHECK(resets() == 1);
        c.stop();
        loudest(4);
        set_control_of(gain, "Gain", 500);
        tick();
        CHECK(resets() == 2);
        shell->set_plugins(nullptr);
        return 0;
    }
    // CLAP's steady_time is a steady sample counter: a plug-in can tell from it how long it slept. Test Gain on the
    // master's chain run for a value set, left to fall asleep, then run again for another: that call's steady_time is
    // the first's plus every frame since, the ones it slept through too.
    if (slept) {
        const unsigned gain = 2;
        struct Clock { int calls; double steady, frames; };
        auto clock = [&] {
            auto bytes = rack->state(gain);
            CHECK(bytes.size() == 4 + 15 * sizeof(double));
            std::array<double, 15> v;
            std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
            return Clock {int(v[5]), v[6], v[7]};
        };
        wait([&] { return ready(gain) && rack->idling(gain); });
        const int before = clock().calls;
        set_control_of(gain, "Gain", 500);
        tick(); // a block runs for it
        const auto first = clock();
        CHECK(first.calls == before + 1 && first.frames == EngineHost::block);
        uint64_t blocks = 0; // every one rendered since, each EngineHost::block frames
        while (!rack->idling(gain) && blocks < 20000) { tick(); ++blocks; }
        for (int k = 0; k < 100; ++k) { tick(); ++blocks; }
        const auto asleep = clock();
        CHECK(rack->idling(gain) && asleep.calls > first.calls && uint64_t(asleep.calls - first.calls) < blocks);
        set_control_of(gain, "Gain", 600);
        tick();
        ++blocks;
        const auto woken = clock();
        CHECK(woken.calls == asleep.calls + 1);
        CHECK(woken.steady == first.steady + double(blocks * EngineHost::block));
        // Its slot bypassed for 200 blocks: not run, and its steady_time counts them too.
        set_control_of(gain, "Gain", 700);
        tick();
        const auto run = clock();
        c.toggle_bypass(master_chain, 0);
        for (int k = 0; k < 200; ++k) tick();
        CHECK(clock().calls == run.calls);
        c.toggle_bypass(master_chain, 0);
        set_control_of(gain, "Gain", 800);
        tick();
        const auto back = clock();
        CHECK(back.calls == run.calls + 1 && back.steady == run.steady + run.frames + 200.0 * EngineHost::block);
        // Test Gain on empty track 3's chain: the engine plays no chain of a track with no sound, so it is not run. Once
        // the track is a kit its chain plays, and its steady_time has counted every block it was not run for.
        auto clock_of = [&](unsigned at) {
            auto bytes = rack->state(at);
            CHECK(bytes.size() == 4 + 15 * sizeof(double));
            std::array<double, 15> v;
            std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
            return Clock {int(v[5]), v[6], v[7]};
        };
        wait([&] { return ready(3); });
        const auto unplayed = clock_of(3);
        constexpr unsigned unplayed_blocks = 300;
        for (unsigned k = 0; k < unplayed_blocks; ++k) tick();
        CHECK(clock_of(3).calls == unplayed.calls);
        c.load_sound(2, EngineKind::Sampler, 0);
        for (int k = 0; k < 8 && clock_of(3).calls == unplayed.calls; ++k) tick();
        const auto chained = clock_of(3);
        CHECK(chained.calls > unplayed.calls);
        CHECK(chained.steady - unplayed.steady - unplayed.frames >= double(unplayed_blocks) * EngineHost::block);
        struct Parts { double steady, frames, prior_steady, prior_frames, gaps, fewest; };
        auto parts_of = [&](unsigned at) {
            auto bytes = rack->state(at);
            CHECK(bytes.size() == 4 + 15 * sizeof(double));
            std::array<double, 15> v;
            std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
            return Parts {v[6], v[7], v[11], v[12], v[13], v[14]};
        };
        // Track 4's Test Notes, a MIDI FX: run every block, each counted once.
        wait([&] { return ready(4); });
        const auto noted = clock_of(4);
        for (int k = 0; k < 50; ++k) tick();
        const auto notes = parts_of(4);
        CHECK(clock_of(4).calls >= noted.calls + 50 && notes.steady == notes.prior_steady + notes.prior_frames);
        CHECK(notes.steady - noted.steady == double(clock_of(4).calls - noted.calls) * EngineHost::block);
        // Track 1's Test Sine played while its pattern plays, in parts of a block where a note's frame falls: each call's
        // steady_time is the one before's plus the frames of that one before, whatever their sizes.
        auto parts = [&] { return parts_of(entry); };
        CHECK(host->send({Command::Type::Play}));
        for (int k = 0; k < 20; ++k) tick(); // awake now, the song playing
        const double gaps = parts().gaps;
        bool unequal = false; // a call whose size was not the one before's
        for (int k = 0; k < 400; ++k) {
            tick();
            const auto now_parts = parts();
            unequal |= now_parts.frames != now_parts.prior_frames;
            CHECK(now_parts.steady == now_parts.prior_steady + now_parts.prior_frames);
        }
        const auto played = parts();
        CHECK(played.gaps == gaps && played.fewest < EngineHost::block && unequal);
        CHECK(host->send({Command::Type::Stop}));
        shell->set_plugins(nullptr);
        return 0;
    }
    // The loop a plug-in is told (CLAP_TRANSPORT_IS_LOOP_ACTIVE, loop_start_beats, loop_end_beats): the song's on Song
    // with its loop braced while the place is inside the brace, in quarter notes from the song's top as its place is
    // told (bars 2 and 3 of 4/4: 4 to 12). Played from past the brace, or with the brace moved behind the place, none
    // is told, and the song plays to its end and stops rather than on for ever. Patterns play on with the place
    // counting up (each loops on its own, the place never does): no loop told.
    if (looped) {
        struct Told { int playing; double loop, from, to; };
        auto told = [&] {
            auto bytes = rack->state(entry);
            CHECK(bytes.size() == 4 + 15 * sizeof(double));
            std::array<double, 15> v;
            std::memcpy(v.data(), bytes.data() + 4, sizeof(v));
            return Told {int(v[3]), v[8], v[9], v[10]};
        };
        wait([&] { return ready(entry); });
        CHECK(host->send({Command::Type::Play, 0, 0, 1, 1})); // the song, from its second bar: inside the brace
        wait([&] { return told().playing == 1; });
        for (int k = 0; k < 4; ++k) tick();
        auto song = told();
        CHECK(song.playing == 1 && song.loop == 1 && song.from == 4 && song.to == 12);
        wait([&] { return host->song_bar() == 2; });
        wait([&] { return host->song_bar() == 1; }); // round the loop
        CHECK(host->playing() && told().loop == 1);
        CHECK(host->send({Command::Type::Stop}));
        wait([&] { return told().playing == 0; });
        CHECK(host->send({Command::Type::Play, 0, 0, 4, 1})); // from bar 5, past the brace
        wait([&] { return told().playing == 1; });
        for (int k = 0; k < 4; ++k) tick();
        CHECK(told().loop == 0);
        wait([&] { return !host->playing(); }); // the song's end, a bar on
        CHECK(host->send({Command::Type::Play, 0, 0, 1, 1}));
        wait([&] { return told().playing == 1 && told().loop == 1; });
        CHECK(host->send({Command::Type::SongLoop, 0, 0, 0, 1})); // the brace moved round bar 1, behind the place
        for (int k = 0; k < 4; ++k) tick();
        CHECK(host->playing() && told().loop == 0);
        wait([&] { return !host->playing(); }); // bars 2 to 5, then the end
        wait([&] { return told().playing == 0; });
        CHECK(host->send({Command::Type::Play})); // the patterns
        wait([&] { return told().playing == 1; });
        for (int k = 0; k < 4; ++k) tick();
        auto patterns = told();
        CHECK(patterns.playing == 1 && patterns.loop == 0);
        shell->set_plugins(nullptr);
        return 0;
    }
    // Every plug-in entry in use, some undo history, then track 1 copied onto track 2 (a plug-in track): no entry can
    // be had for the copy without the one only the copy's own step names, so none is taken. The history stays, the
    // copy's step with it (the copy shares track 1's plug-in meanwhile), and undo brings track 2's plug-in back.
    if (mode == "copy-full") {
        wait([&] { return ready(entry) && ready(1); });
        for (int n = 0; n < 5; ++n) { Edit step; step.what = "Step"; c.edits.push(std::move(step)); }
        c.open(PageId::Master);
        button(SurfaceButton::PadBank, true);
        tap(SurfaceButton::TopRight); // COPY
        pad(0);
        pad(1);
        button(SurfaceButton::PadBank, false);
        auto& t2 = project.tracks[1];
        CHECK(t2.engine == EngineKind::Plugin && t2.plugin == entry);
        CHECK(c.edits.size() == 6);
        for (int k = 0; k < 10; ++k) tick();
        CHECK(c.edits.size() == 6 && c.edits.can_undo() && t2.plugin == entry);
        undo();
        CHECK(t2.engine == EngineKind::Plugin && t2.plugin == 1 && fs::path(project.plugins[1].path).filename() == "Test.clap");
        wait([&] { return ready(1); });
        CHECK(c.edits.size() == 5);
        shell->set_plugins(nullptr);
        return 0;
    }
    // A folder of eight plug-ins whose kinds the picker asks one at a time (60 ms each), closed while it asks: the rack
    // stops asking at the next one, as other work would stop it; a probe left for later can hold up a thaw's job.
    if (mode == "probe-closed") {
        auto probed = [&] {
            unsigned n = 0;
            const auto view = rack->view();
            if (fs::path(view.folder).filename() != "Many") return 0u;
            for (const auto& f : view.files) n += f.plugins > 0; // asked: how many it holds is known
            return n;
        };
        wait([&] { return ready(entry); });
        open_picker();
        listing("Plugins", 2, false); // Many, Test
        cursor_on("Many");
        tap(SurfaceButton::WheelPush);
        wait([&] { return probed() >= 1; });
        c.open(PageId::Stage); // the picker closed
        tick();
        const unsigned at_close = probed();
        CHECK(at_close < 8);
        for (int k = 0; k < 400; ++k) tick(); // 0.8 s or more: all eight would have been asked by now
        CHECK(probed() <= at_close + 1); // the one being asked as it closed, and no more
        open_picker(); // open again, the rest are asked
        wait([&] { return probed() == 8; });
        unsetenv("MELODEE_TEST_SLOW_ENTRY");
        shell->set_plugins(nullptr);
        return 0;
    }
    // Track 1 copied onto track 2 with every entry in use: the copy shares track 1's plug-in. Track 2 frozen, a program
    // or preset loaded into that plug-in asks "Unfreeze track 2?" first, from track 1 too: a companion screen's pick,
    // Push on PRESETS and − / + on Stage's PRESETS; so does a turn of one of its parameters (K2 on PANEL), and the
    // wheel, Push and − on its own screen, from track 1 and from frozen track 2 while its print is being made. Both
    // frozen, the question names the track in hand first, for the screen as for K2. Not now (B1) leaves it as it was;
    // unfrozen, the screen, the turn and the pick go through. Once track 2's print is made, its own PANEL shows the
    // print, not the screen: input there is the page's, and asks nothing. Back on track 1's, Erase its page takes
    // asks too.
    if (mode == "shared-frozen") {
        wait([&] { return ready(entry) && ready(1) && rack->programs(entry).list.size() == 3; });
        c.open(PageId::Master);
        button(SurfaceButton::PadBank, true);
        tap(SurfaceButton::TopRight); // COPY
        pad(0);
        pad(1);
        button(SurfaceButton::PadBank, false);
        auto& t2 = project.tracks[1];
        CHECK(t2.engine == EngineKind::Plugin && t2.plugin == entry && tr.plugin == entry);
        c.freeze_requested[1].state = FreezeState::Frozen;
        const auto list = rack->programs(entry).list;
        auto unchanged = [&] {
            CHECK(ui.ask == UiState::Ask::Unfreeze);
            tap(SurfaceButton::TopLeft); // not now
            for (int k = 0; k < 20; ++k) tick();
            CHECK(ui.ask == UiState::Ask::None && rack->programs(entry).current < 0 && ref.preset[0] == 0);
        };
        c.pick_plugin_program(entry, list[1].index);
        unchanged();
        c.select_track(0);
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.programs == 3; });
        turn(1); // Stage's PRESETS: the next preset, with the wheel
        unchanged();
        tap(SurfaceButton::WheelPush); // the whole list
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == entry);
        turn(1 - int(ui.presets_cursor));
        tap(SurfaceButton::WheelPush);
        unchanged();
        ui.settings.knob_takeover = Takeover::Instant;
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginScreen));
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.screen && ui.plugin_panel.entry == entry && std::string(ui.plugin_panel.params[1].name) == "Wave"; });
        { // track 1's cards for the plug-in frozen track 2 plays carry its snowflake
            shell->snapshot(*drawn, now);
            drawn->freeze[1].state = FreezeState::Frozen;
            const auto cards = cards_of(*drawn);
            CHECK(cards[0].frozen && cards[1].frozen);
        }
        auto k2 = [&](int position, bool sync = false) {
            SurfaceEvent event;
            event.input.kind = SurfaceInput::Kind::Control;
            event.input.index = uint8_t(SurfaceControl::K2);
            event.input.value = uint8_t(position);
            event.syncing = sync;
            shell->surface(event, ++now);
        };
        k2(0, true);
        k2(127); // Wave to its top
        unchanged();
        CHECK(values(entry)[1] == 0);
        const auto as_was = values(entry); // Level 0.5, Wave 0
        auto screen_asks = [&] { // the fixture's screen: the wheel moves Level, Push Wave, − its bank
            turn(3);
            unchanged();
            tap(SurfaceButton::WheelPush);
            unchanged();
            tap(SurfaceButton::Minus);
            unchanged();
            ui.plugin_panel.screen_set.sets = 1; // as a page that turns knobs of its own (a Schwung module's file, say)
            CHECK(c.plugin_screen_pot(0, 2));
            unchanged();
            CHECK(values(entry) == as_was);
        };
        screen_asks();
        c.select_track(1); // the frozen track itself, on its PANEL, its print still to be made: the screen shows, and asks
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginScreen));
        wait([&] { return ui.plugin_panel.screen && ui.plugin_panel.entry == entry; });
        // Track 1 frozen too: the wheel on its screen and K2 each ask about track 2, the track in hand, first.
        c.freeze_requested[0].state = FreezeState::Frozen;
        turn(3);
        CHECK(ui.ask == UiState::Ask::Unfreeze && ui.ask_target == 1);
        unchanged();
        k2(0, true);
        k2(127);
        CHECK(ui.ask == UiState::Ask::Unfreeze && ui.ask_target == 1);
        unchanged();
        CHECK(values(entry) == as_was);
        c.freeze_requested[0] = {};
        CHECK(plugin_screen_place(project, ui, c.prints.freeze).entry == int(entry));
        screen_asks();
        c.select_track(0);
        wait([&] { return ui.plugin_panel.screen && ui.plugin_panel.entry == entry; });
        c.freeze_requested[1] = {};
        turn(3); // unfrozen: the screen's own
        wait([&] { return values(entry)[0] > as_was[0]; });
        k2(126);
        k2(127);
        wait([&] { return values(entry)[1] == 2; });
        tap(SurfaceButton::WheelPush); // Wave on; the fixture's page takes Mute (and Erase) from now on
        wait([&] { return values(entry)[1] == 0 && (rack->screen_keys(entry) & screen_key_mute); });
        // Track 2's print made: Stage of track 2 draws it, so on its own PANEL the plug-in's screen is not in view. The
        // wheel, Push, − and Mute take the page's own jobs there, with no question and nothing handed to the plug-in;
        // Mute latches. The screen is not told it is in view (the panel says so once read again).
        c.prints.freeze[1].state = FreezeState::Frozen;
        c.select_track(1);
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginScreen));
        CHECK(plugin_screen_place(project, ui, c.prints.freeze).entry < 0);
        const auto printed = values(entry);
        turn(3);
        CHECK(ui.ask == UiState::Ask::None);
        tap(SurfaceButton::WheelPush);
        CHECK(ui.ask == UiState::Ask::None);
        tap(SurfaceButton::Minus);
        CHECK(ui.ask == UiState::Ask::None && !ui.mute_latch);
        tap(SurfaceButton::Mute);
        CHECK(ui.ask == UiState::Ask::None && ui.mute_latch);
        tap(SurfaceButton::Mute);
        CHECK(ui.ask == UiState::Ask::None && !ui.mute_latch);
        wait([&] { return ui.plugin_panel.entry == entry && !ui.plugin_panel.screen; });
        for (int k = 0; k < 20; ++k) tick();
        CHECK(values(entry) == printed && (rack->screen_keys(entry) & screen_key_mute));
        c.prints.freeze[1] = {};
        // Back on track 1's PANEL, its screen in view and its page taking Erase: track 2 frozen, an Erase tap asks
        // first and hands nothing on (the fixture's Erase sets Level to 0).
        c.select_track(0);
        wait([&] { return ui.plugin_panel.screen && ui.plugin_panel.entry == entry; });
        CHECK(rack->screen_keys(entry) & screen_key_erase);
        c.freeze_requested[1].state = FreezeState::Frozen;
        const auto erased = values(entry);
        CHECK(erased[0] > 0);
        tap(SurfaceButton::Erase);
        CHECK(ui.ask == UiState::Ask::Unfreeze && ui.ask_target == 1);
        unchanged();
        for (int k = 0; k < 40; ++k) tick();
        CHECK(values(entry) == erased && (rack->screen_keys(entry) & screen_key_erase));
        c.freeze_requested[1] = {};
        c.pick_plugin_program(entry, list[1].index);
        wait([&] { return rack->programs(entry).current == list[1].index; });
        shell->set_plugins(nullptr);
        return 0;
    }
    // A plug-in stage given relative to where Melodee runs: the plug-in support is unpacked beside it all the same, at an
    // absolute path (the 32-bit bridge is found there through juce::File, which takes no relative one).
    if (mode == "relative-stage") {
        wait([&] { return ready(entry); });
        const fs::path support = plugin_support_folder();
        CHECK(support.is_absolute() && fs::is_directory(support));
        CHECK(support == fs::absolute("relative-stage-support"));
        CHECK(fs::path(plugin_stage_folder()) == fs::absolute("relative-stage")); // the rack's copies there too
        shell->set_plugins(nullptr);
        return 0;
    }
    // The same with the working folder gone, so no absolute path can be had for it: the stage and the support fall back
    // to folders of this process's own (its pid in the name), never a relative path, nor the app's shared ones, whose
    // support another process would remove and rewrite under it.
    if (mode == "stage-error") {
        wait([&] { return ready(entry); });
        const std::string stage = plugin_stage_folder(), support = plugin_support_folder(), pid = "-" + std::to_string(::getpid());
        CHECK(fs::path(stage).is_absolute() && fs::path(support).is_absolute());
        CHECK(stage.find(pid) != std::string::npos && support.find(pid) != std::string::npos);
        CHECK(stage.find("/melodee-plugins/") == std::string::npos && support.find("/melodee-plugins/") == std::string::npos);
        shell->set_plugins(nullptr);
        return 0;
    }
    // MIDI Start on MIDI Config's port, Sync In on Clock, while the song plays: it plays again from the top, as a Start
    // does. The Stop it makes first reaches the engine only with the next block, so the song still reads as playing
    // when Play is asked for; Play must go in after that Stop all the same.
    if (mode == "midi-start") {
        ui.settings.midi.sync_in = MidiSync::Clock;
        ui.settings.midi.port = MidiPort::External;
        MidiPortInfo port;
        port.driver = "SerialMIDI"; // the 1/8" jacks
        port.input = true;
        auto midi = [&](uint8_t byte) {
            MidiPacket packet;
            packet.bytes[0] = byte;
            packet.size = 1;
            packet.timestamp_ns = uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
            shell->midi(port, packet, ++now);
        };
        auto clocked = [&](int blocks) { for (int k = 0; k < blocks; ++k) { midi(0xf8); tick(); } }; // a pulse a block
        midi(0xfa); // Start
        clocked(2);
        wait([&] { midi(0xf8); return host->playing() && host->position_of(0) > 0; });
        clocked(40);
        const int before = host->position_of(0);
        CHECK(host->playing() && before > 0);
        midi(0xfa); // Start again, while playing
        clocked(2);
        CHECK(host->playing() && host->position_of(0) < before);
        midi(0xfc); // Stop
        tick();
        CHECK(!host->playing());
        // On Song: a Start plays the song from its top, wherever its cursor is; a Song Position, then a Continue while
        // playing, carries on from that place, bar and beat (MIDI counts sixteenths from the song's top).
        c.open(PageId::Song);
        ui.song_cursor = 3;
        midi(0xfa);
        clocked(4);
        CHECK(host->playing() && host->song_playing() && host->song_bar() == 0 && host->ticks() < ticks_per_quarter);
        const unsigned bar = project.bar_ticks(), sixteenths = 2 * 16 + 4; // bar 3, its second beat
        CHECK(bar == 4 * ticks_per_quarter);
        {
            MidiPacket position;
            position.bytes[0] = 0xf2;
            position.bytes[1] = uint8_t(sixteenths & 0x7f);
            position.bytes[2] = uint8_t(sixteenths >> 7);
            position.size = 3;
            shell->midi(port, position, ++now);
        }
        midi(0xfb); // Continue, while playing
        clocked(2);
        const uint32_t at = 2 * bar + ticks_per_quarter;
        CHECK(host->playing() && host->song_playing() && host->song_bar() == 2 && host->ticks() >= at && host->ticks() < at + ticks_per_quarter / 4);
        midi(0xfc);
        tick();
        CHECK(!host->playing());
        // A Start, clocks to bar 4 and two beats, a Stop, then a Continue with no Song Position (a simple master, a
        // pause): the song goes on from where it stopped, its bar and the tick in it, not from an old Song Position, the
        // top, or that bar's top (half a bar out under the master's clock).
        midi(0xfa);
        for (int k = 0; k < 20000 && !(host->song_bar() == 3 && host->ticks() % bar >= 2 * ticks_per_quarter); ++k) clocked(1);
        CHECK(host->playing() && host->song_bar() == 3 && host->ticks() % bar >= 2 * ticks_per_quarter);
        midi(0xfc);
        tick();
        CHECK(!host->playing());
        midi(0xfb);
        clocked(2);
        CHECK(host->playing() && host->song_playing() && host->song_bar() == 3 && host->ticks() % bar >= 2 * ticks_per_quarter);
        midi(0xfc);
        tick();
        // The patterns likewise: a Continue with none told since the Stop goes on from where they stopped, each track
        // at its own place: the song's tick, past track 1's one-bar pattern coming round (not that track's place in it).
        c.open(PageId::Edit);
        midi(0xfa);
        clocked(2);
        CHECK(host->playing() && !host->song_playing() && host->ticks() < ticks_per_quarter);
        for (int k = 0; k < 20000 && host->ticks() < bar + ticks_per_quarter; ++k) clocked(1);
        const int stopped_at = host->position_of(0);
        const uint32_t stopped_ticks = host->ticks();
        CHECK(host->playing() && !host->song_playing() && stopped_ticks >= bar + ticks_per_quarter && stopped_at > 0);
        midi(0xfc);
        tick();
        midi(0xfb);
        clocked(2);
        CHECK(host->playing() && host->ticks() >= stopped_ticks && host->position_of(0) >= stopped_at);
        midi(0xfc);
        tick();
        // On Song, with the last Play the patterns' (as after a boot): a Song Position at bar 3, then a Continue, plays
        // the song there, as a Start and MTC go by the page in view.
        c.open(PageId::Song);
        {
            MidiPacket position;
            position.bytes[0] = 0xf2;
            position.bytes[1] = 32; // sixteenths: bar 3's top
            position.bytes[2] = 0;
            position.size = 3;
            shell->midi(port, position, ++now);
        }
        midi(0xfb);
        clocked(2);
        CHECK(host->playing() && host->song_playing() && host->song_bar() == 2);
        midi(0xfc);
        tick();
        // The whole song braced (bars 1-8): a Song Position past its end (bar 17) is the song gone round its loop under
        // a longer timeline, as MTC there places it: a Continue plays bar 1, in phase, rather than stopping.
        project.song.loop_start = 0;
        project.song.loop_end = 8;
        CHECK(host->send({Command::Type::SongLoop, 0, 0, 0, 8}));
        {
            MidiPacket position;
            position.bytes[0] = 0xf2;
            position.bytes[1] = 0; // 256 sixteenths: bar 17's top
            position.bytes[2] = 2;
            position.size = 3;
            shell->midi(port, position, ++now);
        }
        midi(0xfb);
        clocked(2);
        CHECK(host->playing() && host->song_playing() && host->song_bar() == 0);
        midi(0xfc);
        tick();
        project.song.loop_start = project.song.loop_end = 0;
        CHECK(host->send({Command::Type::SongLoop, 0, 0, 0, 0}));
        // MTC: a cue while stopped, on Song, puts the cursor on the bar the master's time falls in, past the song's loop
        // (bars 3 and 4) too, where Play plays on, as MTC places a song there.
        ui.settings.midi.sync_in = MidiSync::Mtc;
        project.song.loop_start = 2;
        project.song.loop_end = 4;
        {
            MidiPacket cue; // a full frame, 0:00:10:00 at 25 fps: bar 6 at 120 BPM
            const uint8_t bytes[] {0xf0, 0x7f, 0x7f, 0x01, 0x01, 0x20, 0x00, 0x0a, 0x00, 0xf7};
            std::memcpy(cue.bytes.data(), bytes, sizeof(bytes));
            cue.size = sizeof(bytes);
            shell->midi(port, cue, ++now);
        }
        CHECK(ui.song_cursor == 5);
        // The whole song braced (bars 1-8): a cue past its end (0:00:30:06, bar 16) is the song gone round its loop
        // under a longer timeline: the cursor on bar 8, in phase.
        project.song.loop_start = 0;
        project.song.loop_end = 8;
        {
            MidiPacket cue;
            const uint8_t bytes[] {0xf0, 0x7f, 0x7f, 0x01, 0x01, 0x20, 0x00, 0x1e, 0x06, 0xf7};
            std::memcpy(cue.bytes.data(), bytes, sizeof(bytes));
            cue.size = sizeof(bytes);
            shell->midi(port, cue, ++now);
        }
        CHECK(ui.song_cursor == 7);
        // With a tempo lane, the cue counts the time through it, as MTC places the song: 60 BPM from bar 1 (4 s a bar),
        // so 0:00:10:00 is bar 3, not bar 6 at the project's 120.
        project.song.loop_start = project.song.loop_end = 0;
        CHECK(project.song.tempo.set(0, 600, false));
        {
            MidiPacket cue;
            const uint8_t bytes[] {0xf0, 0x7f, 0x7f, 0x01, 0x01, 0x20, 0x00, 0x0a, 0x00, 0xf7};
            std::memcpy(cue.bytes.data(), bytes, sizeof(bytes));
            cue.size = sizeof(bytes);
            shell->midi(port, cue, ++now);
        }
        CHECK(ui.song_cursor == 2);
        project.song.tempo = {};
        // A cue on a bar line counts as that bar, as MTC places the song there (rounded up, not down): at 125 BPM,
        // 0:00:36:12 is bar 20's line, though the time works out a hair under it in floating point.
        project.tempo = 1250;
        {
            MidiPacket cue;
            const uint8_t bytes[] {0xf0, 0x7f, 0x7f, 0x01, 0x01, 0x20, 0x00, 0x24, 0x0c, 0xf7};
            std::memcpy(cue.bytes.data(), bytes, sizeof(bytes));
            cue.size = sizeof(bytes);
            shell->midi(port, cue, ++now);
        }
        CHECK(ui.song_cursor == 19);
        project.tempo = 1200;
        shell->set_plugins(nullptr);
        return 0;
    }
    // Plug-in entries and undo: an entry an undo still names is never given to a new plug-in, even once all 32 have
    // been set; a track copy undone and done again keeps the one entry it had (none taken each time); and when every
    // entry is named, the oldest undo step goes so a new plug-in still has one.
    if (mode == "undo-entries") {
        auto set = [&] { unsigned n = 0; for (const auto& p : project.plugins) n += p.used(); return n; };
        set_control("Wave", 1000);
        wait([&] { return values(entry)[1] == 2; });
        c.open(PageId::Master);
        button(SurfaceButton::PadBank, true);
        button(SurfaceButton::Erase, true);
        pad(0);
        button(SurfaceButton::Erase, false);
        button(SurfaceButton::PadBank, false);
        tap(SurfaceButton::TopRight); // Clear track 1
        CHECK(!tr.used());
        wait([&] { return rack->status(entry) == PluginStatus::None; });
        for (int k = 0; k < 20; ++k) tick();
        c.select_track(3);
        c.open_plugin_picker(UiState::PluginTarget::Instrument);
        listing("Plugins", 2);
        cursor_on("B.clap");
        tap(SurfaceButton::WheelPush); // B.clap onto empty track 4: not into track 1's entry
        auto& t4 = project.tracks[3];
        CHECK(t4.engine == EngineKind::Plugin && t4.plugin != entry);
        CHECK(fs::path(ref.path).filename() == "Test.clap" && fs::path(project.plugins[t4.plugin].path).filename() == "B.clap");
        wait([&] { return ready(t4.plugin); });
        CHECK(values(t4.plugin)[1] == 0); // a new plug-in from its defaults
        c.open(PageId::Master);
        undo(); // the new track
        CHECK(!t4.used());
        undo(); // the clear: track 1's own plug-in back, as it was
        CHECK(tr.engine == EngineKind::Plugin && tr.plugin == entry && fs::path(ref.path).filename() == "Test.clap");
        wait([&] { return ready(entry); });
        CHECK(values(entry)[1] == 2);

        // Track 1 copied onto track 5, then undone and done again five times: the copy keeps one entry and its state.
        const unsigned before = set();
        button(SurfaceButton::PadBank, true);
        tap(SurfaceButton::TopRight); // COPY
        pad(0);
        pad(4);
        button(SurfaceButton::PadBank, false);
        auto& t5 = project.tracks[4];
        CHECK(t5.engine == EngineKind::Plugin && t5.plugin != entry && tr.plugin == entry);
        const unsigned copy = t5.plugin;
        wait([&] { return ready(copy); });
        CHECK(values(copy)[1] == 2);
        set_control_of(copy, "Wave", 500);
        wait([&] { return values(copy)[1] == 1; });
        for (int round = 0; round < 5; ++round) {
            undo();
            CHECK(!t5.used());
            for (int k = 0; k < 10; ++k) tick();
            redo();
            CHECK(t5.engine == EngineKind::Plugin && t5.plugin == copy);
            wait([&] { return ready(copy); });
        }
        for (int k = 0; k < 10; ++k) tick();
        CHECK(set() == before && t5.plugin == copy && tr.plugin == entry && values(copy)[1] == 1 && values(entry)[1] == 2);

        // Every entry nothing uses named by an undo step: the oldest step goes, and B.clap still gets an entry.
        c.edits.clear();
        std::array<bool, max_plugins> in_use {};
        for (unsigned e = 0; e < max_plugins; ++e) in_use[e] = plugin_used_by(project, e);
        unsigned named = 0, oldest = max_plugins;
        for (unsigned e = 0; e < max_plugins; ++e) {
            if (in_use[e]) continue;
            Edit step;
            step.what = "Replace X";
            step.plugin = std::make_unique<PluginSwap>();
            step.plugin->entry = uint8_t(e);
            if (oldest == max_plugins) oldest = e;
            c.edits.push(std::move(step));
            ++named;
        }
        CHECK(named > 0 && c.edits.size() == named);
        c.select_track(6);
        c.open_plugin_picker(UiState::PluginTarget::Instrument);
        listing("Plugins", 2);
        cursor_on("B.clap");
        tap(SurfaceButton::WheelPush);
        auto& t7 = project.tracks[6];
        CHECK(t7.engine == EngineKind::Plugin && t7.plugin == oldest);
        CHECK(c.edits.size() == named); // the oldest step dropped, the new track's kept
        CHECK(std::string(ui.notice) == "Undo step dropped"); // and said (0.16 notice form)
        shell->set_plugins(nullptr);
        return 0;
    }
    // Undo two steps at once (no tick between them): a plug-in replaced, edited, its track cleared. The first step brings
    // the track back, the second the plug-in before; redo then brings the edited one back as it was, not its defaults.
    if (mode == "undo-steps") {
        auto loaded = [&] { return fs::path(ref.path).filename().string(); };
        open_picker();
        listing("Plugins", 2);
        cursor_on("C.clap");
        tap(SurfaceButton::WheelPush); // Melodee 0.16 (D1-A): replaced at once
        CHECK(ui.ask == UiState::Ask::None && loaded() == "C.clap");
        wait([&] { return ready(entry); });
        set_control("Wave", 1000);
        wait([&] { return values(entry)[1] == 2; });
        c.open(PageId::Master);
        button(SurfaceButton::PadBank, true);
        button(SurfaceButton::Erase, true);
        pad(0);
        button(SurfaceButton::Erase, false);
        button(SurfaceButton::PadBank, false);
        tap(SurfaceButton::TopRight);
        CHECK(!tr.used());
        wait([&] { return rack->status(entry) == PluginStatus::None; });
        for (int k = 0; k < 20; ++k) tick();
        undo(); // the clear
        undo(); // and the replace, in the same tick
        CHECK(tr.used() && loaded() == "Test.clap");
        wait([&] { return ready(entry) && loaded() == "Test.clap"; });
        CHECK(values(entry)[1] == 0);
        redo();
        CHECK(loaded() == "C.clap");
        wait([&] { return ready(entry); });
        for (int k = 0; k < 20; ++k) tick();
        CHECK(values(entry)[1] == 2);
        shell->set_plugins(nullptr);
        return 0;
    }
    // Stage left on PANEL, and PANEL passed over (plug-in screens switched off in Settings): the page shows
    // PRESETS, and what it draws from holds the track's plug-in's presets.
    if (mode == "stage-presets") {
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginScreen));
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.has_screen && ui.plugin_panel.programs == 3; });
        auto shown = [&] { return stage_page_now(ui, tr, stage_skip(project, ui, tr)).kind; };
        CHECK(shown() == StageKind::PluginScreen);
        auto frame = std::make_unique<Snapshot>();
        shell->snapshot(*frame, now);
        ui.settings.plugin_skins = false; // Settings > SCREEN > Plug-in screens: off
        CHECK(shown() == StageKind::PluginSound);
        shell->snapshot(*frame, ++now);
        CHECK(frame->presets.list.size() == 3);
        turn(1); // and the wheel walks the list it shows
        CHECK(ui.preset_due && ui.turn_at == 0);
        shell->set_plugins(nullptr);
        return 0;
    }
    // the whole PRESETS list opened for a track's plug-in, then another track picked: the list is the plug-in
    // of the track in hand, and a track with no presets leaves the page.
    if (mode == "presets-track") {
        wait([&] { return ready(1); });
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        c.open(PageId::Stage);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.programs == 3; });
        tap(SurfaceButton::WheelPush); // Push on Stage's PRESETS: the whole list
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == entry);
        pick_track(1);
        CHECK(ui.track == 1 && ui.page == PageId::PluginPresets && ui.presets_entry == 1);
        const auto list = rack->programs(1).list;
        const auto rows = preset_rows(list, "", -1);
        CHECK(list.size() == 3 && rows.size() == 3 && !rows[1].folder);
        turn(1 - int(ui.presets_cursor));
        tap(SurfaceButton::WheelPush);
        const auto& picked = list[rows[1].at];
        wait([&] { return rack->programs(1).current == picked.index; });
        CHECK(std::string(project.plugins[1].preset) == program_key(picked));
        for (int k = 0; k < 20; ++k) tick();
        CHECK(rack->programs(entry).current < 0 && ref.preset[0] == 0); // the first track's plug-in: as it was
        tap(SurfaceButton::TopLeft); // B1: back where the list was opened from, now this track's Stage
        CHECK(ui.page == PageId::Stage && ui.track == 1);
        tap(SurfaceButton::WheelPush);
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == 1);
        pick_track(2); // a kit has no presets list
        CHECK(ui.track == 2 && ui.page == PageId::Stage);
        // An effect's list: one on the old track's chain goes back once another track is picked; the master's stays.
        wait([&] { return ready(3) && ready(4) && rack->programs(3).list.size() == 1 && rack->programs(4).list.size() == 1; });
        pick_track(1);
        c.open(PageId::Rack); // the track's chain, and its slot sheet's PRESETS
        c.open_plugin_presets(3);
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == 3);
        pick_track(0);
        CHECK(ui.track == 0 && ui.page == PageId::Rack);
        c.open(PageId::Master);
        c.open_plugin_presets(4);
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == 4);
        pick_track(1);
        CHECK(ui.track == 1 && ui.page == PageId::PluginPresets && ui.presets_entry == 4);
        // A track whose plug-in has no list (it would not open): the list closes on that track's Stage, on the page
        // it was left on (here B1's first), not moved to its PRESETS.
        c.open(PageId::Stage);
        pick_track(0);
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.programs == 3; });
        tap(SurfaceButton::WheelPush);
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == entry);
        pick_track(5);
        CHECK(ui.track == 5 && ui.page == PageId::Stage && ui.stage_group[5] == 0 && ui.stage_sub[5] == 0);
        shell->set_plugins(nullptr);
        return 0;
    }
    // Stage's PRESETS on a plug-in track: the wheel walks its presets and stops at the list's ends. Minus / Plus
    // are Melodee's there, as on the track's other pages: the octave (the Drums layout: the bank), never a preset;
    // the plug-in decides what its pads' keys play (a drum map). Its PANEL and EDIT: its own screen's, Sample held
    // or not.
    if (presetKeys || faceKeys) {
        for (unsigned n = 0; n < unsigned(PageId::Count); ++n) { // every page: the shell calls its handlers unasked
            const auto& spec = page_spec(PageId(n));
            CHECK(spec.draw && spec.pad && spec.wheel && spec.push && spec.soft && spec.nudge);
        }
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        c.open(PageId::Stage);
        const int8_t octave = tr.octave;
        const uint8_t bank = tr.bank;
        // Minus / Plus move the octave (or the bank) and back, and arm no preset.
        auto keys_move_octave = [&] {
            tap(SurfaceButton::Plus);
            CHECK(tr.octave == octave + 1 && tr.bank == bank && !ui.preset_due);
            tap(SurfaceButton::Minus);
            CHECK(tr.octave == octave && tr.bank == bank && !ui.preset_due);
        };
        if (faceKeys) {
            wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.status == PluginStatus::Ready; });
            CHECK(!ui.plugin_panel.programs);
            keys_move_octave();
            shell->set_plugins(nullptr);
            return 0;
        }
        keys_move_octave(); // still opening: the octave, as Melodee
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.programs == 3; });
        const auto list = rack->programs(entry).list;
        CHECK(list.size() == 3);
        auto level = [&](unsigned n) { return list[n].name == "Low" ? 0.25 : list[n].name == "Mid" ? 0.5 : 0.75; };
        auto rest = [&] { c.stage_tick(now += stage_preset_ms); }; // the turning stopped: the lights' tick loads it
        auto lands = [&](unsigned n) {
            CHECK(ui.preset_due && ui.turn_at == n);
            rest();
            wait([&] { return rack->programs(entry).current == list[n].index && state()[0] == level(n); });
        };
        auto wheel = [&](int detents) {
            SurfaceEvent event;
            event.input.kind = SurfaceInput::Kind::Control;
            event.input.index = uint8_t(SurfaceControl::Wheel);
            event.input.delta = detents;
            shell->surface(event, ++now);
        };
        CHECK(rack->programs(entry).current < 0);
        keys_move_octave(); // presets listed: the keys are the octave still
        CHECK(rack->programs(entry).current < 0);
        wheel(-1); // none yet: the first, whichever way
        CHECK(ui.preset_due && ui.turn_at == 0);
        ui.preset_due = 0; // let go before it landed: none still
        wheel(1);
        lands(0);
        wheel(1);
        lands(1);
        button(SurfaceButton::Sample, true); // Sample held: Keys' octave too
        tap(SurfaceButton::Plus);
        CHECK(tr.octave == octave + 1 && !ui.preset_due);
        tap(SurfaceButton::Minus);
        CHECK(tr.octave == octave && !ui.preset_due);
        button(SurfaceButton::Sample, false);
        // The plug-in's PANEL and EDIT: its own screen's or its pages, Sample held or not; never the octave.
        for (auto kind : {StageKind::PluginScreen, StageKind::PluginEdit}) {
            for (bool held : {false, true}) {
                CHECK(stage_go(ui, EngineKind::Plugin, kind));
                CHECK(stage_page_now(ui, tr, stage_skip(project, ui, tr)).kind == kind);
                if (held) button(SurfaceButton::Sample, true);
                tap(SurfaceButton::Plus);
                tap(SurfaceButton::Minus);
                if (held) button(SurfaceButton::Sample, false);
                CHECK(tr.octave == octave && !ui.preset_due);
            }
        }
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::Arp)); // the track's other pages: the octave
        keys_move_octave();
        CHECK(stage_go(ui, EngineKind::Plugin, StageKind::PluginSound));
        tr.layout = PadLayout::Drums; // a drum machine's pads: the bank, as Melodee
        tap(SurfaceButton::Plus);
        CHECK(tr.octave == octave && tr.bank == bank + 1 && !ui.preset_due);
        tap(SurfaceButton::Minus);
        CHECK(tr.bank == bank && !ui.preset_due);
        tr.layout = PadLayout::Scale;
        auto edit = [&] { set_control("Level", 1000); wait([&] { return state()[0] == 1; }); };
        auto kept = [&](unsigned n) { // nothing is sent to the plug-in: the preset it plays, as it was edited
            c.dirty = false;
            rest();
            CHECK(!c.dirty && !ui.preset_due);
            for (int k = 0; k < 20; ++k) tick();
            CHECK(state()[0] == 1 && rack->programs(entry).current == list[n].index);
        };
        edit();
        wheel(1); // a turn taken back before it lands
        wheel(-1);
        CHECK(ui.preset_due && ui.turn_at == 1);
        kept(1);
        wheel(1);
        lands(2);
        wheel(-1);
        lands(1);
        for (int n = 0; n < 3; ++n) wheel(1); // three detents from the second: the last, no further
        lands(2);
        edit();
        wheel(1); // against the end: nothing is armed
        CHECK(!ui.preset_due);
        kept(2);
        wheel(-1);
        lands(1);
        wheel(-1);
        lands(0);
        wheel(-1); // and against the start
        CHECK(!ui.preset_due);

        ui.plugin_panel.status = PluginStatus::Crashed; // the page shows it STOPPED (a bridge that died): no preset
        CHECK(ui.plugin_panel.entry == entry);
        wheel(1);
        CHECK(!ui.preset_due);
        keys_move_octave();
        wait([&] { return ui.plugin_panel.status == PluginStatus::Ready; }); // read from the rack again

        // Two user presets: loading one opens the plug-in again, then its presets are looked for again.
        auto save = [&](const char* name, size_t count) {
            chord();
            CHECK(ui.name.target == NameTarget::PluginPreset);
            if (name) ui.name.set(name);
            tap(SurfaceButton::TopRight);
            wait([&] { return rack->programs(entry).list.size() == count && ui.plugin_panel.programs == count; });
        };
        save(nullptr, 4);
        save("Other", 5);
        const auto all = rack->programs(entry).list; // High, Low, Mid, My Patch, Other
        CHECK(all[3].user() && all[3].name == "My Patch" && all[4].user() && all[4].name == "Other");
        auto playing = [&] { return rack->programs(entry).current; };
        auto opening = [&] { return rack->status(entry) == PluginStatus::Loading; };
        auto looking = [&] { return rack->status(entry) == PluginStatus::Ready && rack->programs(entry).finding; };
        auto whole = [&] { return rack->status(entry) == PluginStatus::Ready && !rack->programs(entry).finding && ui.plugin_panel.programs == 5; };
        auto to_factory = [&] { // back onto Mid, the last of the plug-in's own
            wait(whole);
            while (playing() != all[2].index) {
                wheel(-1);
                rest();
                wait([&] { return whole() && playing() == all[ui.turn_at].index; });
            }
        };
        to_factory();
        wheel(1);
        CHECK(ui.preset_due && ui.turn_at == 3);
        rest(); // My Patch: read from the card, then the plug-in opens again
        wait(opening);
        wheel(1); // nothing moves while it opens
        CHECK(!ui.preset_due);
        c.freeze_requested[0].state = FreezeState::Frozen; // nothing would load while it opens: no question either
        wheel(1);
        CHECK(ui.ask == UiState::Ask::None && opening() && !ui.preset_due);
        c.freeze_requested[0] = {};
        wait(looking); // open again, its list not whole yet: said, and nothing moves
        ui.notice[0] = 0;
        wheel(1);
        CHECK(std::string(ui.notice) == "Still loading" && !ui.preset_due); // Melodee 0.16's words
        wait(whole);
        CHECK(playing() == all[3].index && std::string(ref.preset) == "/user/My Patch");

        // A turn that lands while the list is looked for again is dropped: its place would name another preset.
        to_factory();
        wheel(1);
        rest(); // My Patch again
        wheel(-1); // before the plug-in has it: from Mid to Low, the second of the whole list
        CHECK(ui.preset_due && ui.turn_at == 1);
        wait(looking); // only the user presets are listed: the second is Other
        rest();
        CHECK(!ui.preset_due);
        bool again = false;
        for (int k = 0; k < 120; ++k) { tick(); again |= opening() || std::string(ref.preset) != "/user/My Patch"; }
        CHECK(!again && whole() && playing() == all[3].index);

        // The Remote preset CC with the whole PRESETS list open (its cursor a row of the folder in view, the User
        // Presets folder among them): the turn keeps its own place in the whole list and loads that once it rests; the
        // list's row is the list's, and its wheel turned meanwhile loads nothing of its own.
        to_factory(); // Mid
        c.open_plugin_presets(entry);
        CHECK(ui.page == PageId::PluginPresets && ui.presets_entry == entry);
        const uint16_t row = ui.presets_cursor;
        CHECK(row != 1);
        c.remote_preset(-1); // Low, the second of the whole list
        CHECK(ui.preset_due && ui.turn_entry == entry && ui.turn_at == 1 && ui.presets_cursor == row && ui.page == PageId::PluginPresets);
        CHECK(std::string(ui.notice) == all[1].name);
        wheel(-1); // the list's cursor a row back (Mid is its last row)
        CHECK(ui.presets_cursor != row && ui.turn_at == 1);
        rest();
        wait([&] { return whole() && playing() == all[1].index; });
        CHECK(std::string(ref.preset) == program_key(all[1]) && ui.page == PageId::PluginPresets);
        tap(SurfaceButton::TopLeft); // B1: back to Stage
        c.midi_program(1, 4); // Other, so the walks below start past Mid
        wait([&] { return whole() && playing() == all[4].index; });

        // Receive program change while the plug-in opens again (a user preset) or looks for its presets: held, and
        // the place asked last taken from the whole list, not from the user presets listed alone meanwhile.
        to_factory();
        wheel(1);
        rest(); // My Patch: the plug-in opens again
        wait(opening);
        c.midi_program(1, 1); // Low, while it opens
        CHECK(c.program_waiting[entry] == 1 && std::string(ui.notice) == "Looking for presets");
        wait(looking);
        c.midi_program(1, 4); // then Other, while the list is not whole: the last asked wins
        CHECK(c.program_waiting[entry] == 4);
        wait([&] { return whole() && c.program_waiting[entry] < 0 && playing() == all[4].index; });
        wait([&] { return whole() && std::string(ref.preset) == "/user/Other"; });
        to_factory();
        c.midi_program(1, 4); // the list whole: taken at once (Other again, so the walks below start past Mid)
        CHECK(c.program_waiting[entry] < 0 && std::string(ui.notice) == "Program 5 \xc2\xb7 Other"); // Melodee 0.16's form
        wait([&] { return whole() && playing() == all[4].index; });

        // A frozen track asks before its preset changes, and not for a turn against the list's end; the keys,
        // the octave, ask nothing.
        to_factory();
        for (int n = 0; n < 2; ++n) wheel(1);
        CHECK(ui.preset_due && ui.turn_at == 4);
        rest();
        wait([&] { return whole() && playing() == all[4].index; });
        c.freeze_requested[0].state = FreezeState::Frozen;
        wheel(1);
        CHECK(ui.ask == UiState::Ask::None && !ui.preset_due);
        wheel(-1);
        CHECK(ui.ask == UiState::Ask::Unfreeze && !ui.preset_due);
        tap(SurfaceButton::TopLeft); // B1: not now
        CHECK(ui.ask == UiState::Ask::None);
        c.freeze_requested[0] = {};
        CHECK(tr.octave == octave && tr.bank == bank);
        shell->set_plugins(nullptr);
        return 0;
    }
    if (failsave) { // the rack keeps its good state when the plug-in's save fails (state_now), at rack level
        CHECK(rack->instrument(entry) == 1);
        set_control("Level", 750);
        wait([&] { return state()[0] == 0.75; });
        const uint32_t before = rack->preset_generation(entry);
        CHECK(before != 0);
        rack->reload(entry); // takes what it is now as the kept state, and reopens with it
        wait([&] {
            uint32_t gen = rack->preset_generation(entry);
            return gen != 0 && gen != before && !rack->programs(entry).finding && state()[0] == 0.75;
        });
        auto good = rack->state(entry);
        CHECK(good.size() == 4 + 3 * sizeof(double) && rack->states()[entry] == good);
        set_control("Level", 250); // the live plug-in moves on, and is read at 0.25: that is the last good state
        wait([&] { return state()[0] == 0.25; });
        const auto latest = rack->state(entry);
        CHECK(latest != good && latest.size() == good.size());
        setenv("MELODEE_TEST_FAIL_SAVES", "1", 1);
        CHECK(rack->state(entry) == latest); // a failed save gives the last good state, never an empty or part one
        CHECK(rack->states()[entry] == latest);
        unsetenv("MELODEE_TEST_FAIL_SAVES");
        shell->set_plugins(nullptr);
        return 0;
    }
    // A project saved with an edited plug-in, then saved again once the plug-in gives no state (a dead bridge, a save
    // that fails): the second save keeps the edits the first saved, not the state the plug-in was opened with.
    if (dead_state) {
        const auto opened = rack->state(entry);
        set_control("Wave", 1000);
        wait([&] { return state()[1] == 2; });
        const auto edited = rack->states()[entry];
        CHECK(edited != opened && !edited.empty());
        setenv("MELODEE_TEST_FAIL_SAVES", "1", 1);
        CHECK(rack->states()[entry] == edited && rack->state(entry) == edited);
        unsetenv("MELODEE_TEST_FAIL_SAVES");
        shell->set_plugins(nullptr);
        return 0;
    }
    if (lv2wake) { // a sleeping non-CLAP plug-in runs a block for a value the rack sets (note_change)
        CHECK(rack->instrument(entry) == 1);
        wait([&] { return rack->idling(entry); }); // silent, no key, stopped: it sleeps
        set_control("Level", 250);
        wait([&] { return !rack->idling(entry); }); // woken for the value, no note needed
        shell->set_plugins(nullptr);
        return 0;
    }
    if (dynamicRing) {
        CHECK(host->print_tail_seconds(0, true) == 0);
        const auto made = render_print(*host, 0, sixteenth_ticks, PrintTap::PostFx, PrintTail::Ring);
        CHECK(made.error.empty() && made.pass == 6000);
        CHECK(made.left.size() > 24960 && made.left[24960] > 0.7f); // the repeat at 520 ms, after the old quiet cutoff
        CHECK(host->print_tail_seconds(0, true) == 0.8);
        CHECK(made.left.size() == 24961 + 9600); // one pulse plus the usual 200 ms of quiet
        return 0;
    }
    if (mode == "ringtail") { // the real CLAP rack supplies the declared duration to the print host
        wait([&] { return host->print_tail_seconds(0, false) == 0.75; });
        CHECK(host->print_tail_seconds(0, true) == 0.75);
        return 0;
    }
    if (mono) { // a mono output through the rack: heard on both channels (dual mono), not the left alone
        CHECK(rack->instrument(entry) == 1);
        host->send({Command::Type::Play});
        int64_t peakL = 0, peakR = 0;
        for (int n = 0; n < 600; ++n) {
            tick();
            for (unsigned f = 0; f < EngineHost::block; ++f) {
                peakL = std::max(peakL, int64_t(std::llabs(int64_t(audio[2 * f]))));
                peakR = std::max(peakR, int64_t(std::llabs(int64_t(audio[2 * f + 1]))));
            }
        }
        CHECK(peakL > 1000000);                            // it sounded
        CHECK(peakR > peakL * 9 / 10 && peakL > peakR * 9 / 10); // as much right as left
        shell->set_plugins(nullptr);
        return 0;
    }
    if (fx) { // an effect's user presets: saved and loaded by the rack as an instrument's are
        CHECK(rack->instrument(entry) == 0);
        if (saving) {
            set_control("Gain", 250); // Gain 0.5 of 0..2
            wait([&] { return state()[2] == 0.5; });
            // Save a first preset from the selected effect, before PRESETS has any rows.
            CHECK(rack->programs(entry).list.empty());
            c.open(PageId::Master);
            chord();
            CHECK(ui.name.target == NameTarget::PluginPreset);
            tap(SurfaceButton::TopRight);
            wait([&] { return has_patch(entry); });
            // With a sampler track selected, the shortcut inside PRESETS must still name this effect.
            c.open_plugin_presets(entry);
            CHECK(ui.page == PageId::PluginPresets);
            chord();
            CHECK(ui.name.target == NameTarget::PluginPreset);
            tap(SurfaceButton::TopLeft);
        } else {
            CHECK(has_patch(entry));
            CHECK(state()[2] == 1.0);
            rack->load_user_preset(entry, "My Patch");
            wait([&] { return rack->status(entry) == PluginStatus::Ready && state()[2] == 0.5; });
        }
        shell->set_plugins(nullptr);
        return 0;
    }
    if (saving) {
        wait([&] { return rack->status(1) == PluginStatus::Ready && !rack->programs(1).finding; });
        set_control("Level", 750);
        set_control("Wave", 1000);
        wait([&] { return state()[0] == 0.75 && state()[1] == 2; });
        chord();
        CHECK(ui.name.target == NameTarget::PluginPreset);
        tap(SurfaceButton::TopLeft);
        CHECK(!has_patch(entry));
        chord();
        tap(SurfaceButton::TopRight);
        wait([&] { return has_patch(entry) && has_patch(1) && std::string(ref.preset) == "/user/My Patch"; });
        set_control("Level", 250);
        wait([&] { return state()[0] == 0.25; });
        chord();
        tap(SurfaceButton::TopRight);
        wait([&] { return std::string(ui.notice) == "Preset name already used"; });
    } else if (mode != "name-target" && mode != "samples-rows") { // these two: straight to the browser below
        CHECK(has_patch(entry));
        CHECK(state()[0] == 0.5);
        wait([&] { return ui.plugin_panel.entry == entry && ui.plugin_panel.programs; });
        CHECK(ui.page == PageId::Stage); // Edit opens the plug-in's controls on Stage
        button(SurfaceButton::Shift, true);
        tap(SurfaceButton::TopMiddle);
        button(SurfaceButton::Shift, false);
        CHECK(ui.page == PageId::PluginPresets);
        auto programs = rack->programs(entry);
        auto rows = preset_rows(programs.list, "", programs.current);
        auto row = std::find_if(rows.begin(), rows.end(), [](const PresetRow& r) { return r.folder && r.name == "User Presets"; });
        CHECK(row != rows.end());
        ui.presets_cursor = uint16_t(row - rows.begin());
        tap(SurfaceButton::WheelPush);
        CHECK(std::string(ui.presets_folder.data()) == "User Presets");
        tap(SurfaceButton::WheelPush);
        wait([&] { return rack->status(entry) == PluginStatus::Ready && state()[0] == 0.75 && state()[1] == 2; });
        CHECK(std::string(ref.preset) == "/user/My Patch");
        return 0;
    }

    // The exact same hardware events still reach the regular sample and bank naming sheets.
    auto samples = std::make_unique<SampleLibrary>(*host);
    shell->set_library(samples.get());
    load_sound(tr, EngineKind::Sampler, 0);
    tr.last_pad = 0;
    tr.pads[0].sample = 0;
    std::strcpy(project.samples.edit(0).path, "Kick.wav");
    std::strcpy(project.samples.edit(0).name, "Kick");
    c.open(PageId::Edit);
    fs::path root = fs::path(card) / "Melodee" / "Samples";
    fs::create_directories(root);
    setenv("MELODEE_SAMPLES", root.c_str(), 1);
    SampleData kick;
    adopt(kick, std::vector<float>(128, 0.25f), std::vector<float>(128, 0.5f), 44100);
    auto source = (root / "Kick.wav").string();
    CHECK(write_wav(source, kick).empty());
    std::snprintf(project.samples.edit(0).path, sizeof(SampleRef::path), "%s", source.c_str());
    HardwareMixer mixer;
    Platform platform;
    SystemServices services;
    ClockIo clock;
    CardShare share(services, card, card + "/mounts", card + "/gadget", card + "/saved");
    PowerButton power;
    JackDetect jacks;
    UsbAudioOutput usb;
    MidiPorts midi;
    Hardware hardware {mixer, platform, services, clock, share, power, jacks, usb, midi};
    samples->service(hardware);
    CHECK(samples->load(0, source, false));
    wait([&] { samples->service(hardware); return samples->loads_waiting() == 0; });
    pad_print_wavs(card, source, *samples);
    automated_limiter_wav(card, source, *samples);
    tr.pads[0].start = 32;
    tr.pads[0].end = 96;
    chord(); // Save Sample asks for a name (Melodee 1.0, issue 203; what it saves: src/melodee/tools.cpp)
    CHECK(ui.name.target == NameTarget::SampleAs);
    tap(SurfaceButton::TopLeft);
    CHECK(!ui.name.open());
    c.open(PageId::Samples);
    chord();
    CHECK(ui.name.target == NameTarget::Bank);
    ui.name.set("KIT");
    tap(SurfaceButton::TopRight);
    samples->service(hardware);
    CHECK(fs::file_size(root / "Banks" / "KIT.mldb") > 0);
    // The browser's rows: B1 out of a folder, then Push once the folder above is listed but before the browser has
    // taken it in (no tick between). Push acts on the row drawn under the cursor, never on the row of the folder above
    // that the cursor's place meant in the folder left.
    if (mode == "samples-rows") {
        fs::create_directories(root / "Sub");
        CHECK(write_wav((root / "Sub" / "Inner.wav").string(), kick).empty());
        auto settle = [&] { for (int k = 0; k < 40; ++k) { samples->service(hardware); c.browser_tick(); } };
        auto frame = std::make_unique<Snapshot>();
        c.select_track(0);
        c.open(PageId::Samples);
        samples->rescan();
        settle();
        shell->snapshot(*frame, ++now);
        CHECK(fs::path(frame->files_folder).filename() == "Samples");
        int sub = -1;
        for (size_t n = 0; n < frame->files.size(); ++n) if (fs::path(frame->files[n].path).filename() == "Sub") sub = int(n);
        CHECK(sub > 0); // not the first row
        ui.files_cursor = uint16_t(sub);
        tap(SurfaceButton::WheelPush);
        settle();
        shell->snapshot(*frame, ++now);
        CHECK(fs::path(frame->files_folder).filename() == "Sub" && frame->files.size() == 1 && ui.files_cursor == 0);
        CHECK(fs::path(frame->files[0].path).filename() == "Inner.wav");
        tap(SurfaceButton::TopLeft); // BACK: the folder above, listed on the service thread
        for (int k = 0; k < 40 && fs::path(samples->folder()).filename() != "Samples"; ++k) samples->service(hardware);
        CHECK(fs::path(samples->folder()).filename() == "Samples");
        shell->snapshot(*frame, ++now);
        CHECK(fs::path(frame->files_folder).filename() == "Sub"); // not taken in yet: Sub's rows still drawn
        tap(SurfaceButton::WheelPush); // on Inner.wav, the row drawn
        settle();
        CHECK(fs::path(project.samples[tr.pads[tr.last_pad % sampler_pads].sample].path).filename() == "Inner.wav");
        shell->snapshot(*frame, ++now); // and now the folder above, the cursor on the folder it came out of
        CHECK(fs::path(frame->files_folder).filename() == "Samples" && ui.files_cursor < frame->files.size());
        CHECK(fs::path(frame->files[ui.files_cursor].path).filename() == "Sub");
        // STARRED: a starred file's row drawn, B1, and Erase before the browser has taken the folder above in. Erase in a
        // list takes a file off it; here the list is no longer the library's, so it does nothing, and never asks to
        // delete the file from the card.
        CHECK(write_wav((root / "Sub" / "Other.wav").string(), kick).empty()); // in a folder of the card's, in no project
        samples->star((root / "Sub" / "Other.wav").string());
        settle();
        shell->snapshot(*frame, ++now);
        int starred = -1;
        for (size_t n = 0; n < frame->files.size(); ++n) if (frame->files[n].list && frame->files[n].name == "STARRED") starred = int(n);
        CHECK(starred >= 0);
        ui.files_cursor = uint16_t(starred);
        tap(SurfaceButton::WheelPush);
        settle();
        shell->snapshot(*frame, ++now);
        CHECK(frame->files.size() == 1 && fs::path(frame->files[0].path).filename() == "Other.wav" && ui.files_cursor == 0);
        tap(SurfaceButton::TopLeft);
        for (int k = 0; k < 40 && fs::path(samples->folder()).filename() != "Samples"; ++k) samples->service(hardware);
        CHECK(fs::path(samples->folder()).filename() == "Samples");
        ui.notice[0] = 0;
        tap(SurfaceButton::Erase);
        CHECK(ui.ask != UiState::Ask::DeleteFile && fs::exists(root / "Sub" / "Other.wav") && ui.notice[0] == 0);
    }
    // The Name sheet saves what it was opened for, though another track is in hand at Done (MIDI Remote picks one).
    if (mode == "name-target") {
        auto& other = project.tracks[1]; // a kit with the same sample, all of it
        load_sound(other, EngineKind::Sampler, 0);
        other.last_pad = 0;
        other.pads[0] = tr.pads[0];
        other.pads[0].start = 0;
        other.pads[0].end = 128;
        c.select_track(0);
        c.open(PageId::Edit);
        chord(); // Save Sample's sheet keeps the track and pad it was opened for (finish_name() saves those)
        CHECK(ui.name.target == NameTarget::SampleAs);
        c.select_track(1);
        CHECK(ui.name.track == 0 && ui.name.pad_at == 0);
        tap(SurfaceButton::TopLeft);
        CHECK(!ui.name.open());
        c.select_track(0);
        c.open(PageId::Samples);
        chord();
        CHECK(ui.name.target == NameTarget::Bank);
        ui.name.set("MINE");
        c.select_track(1);
        tap(SurfaceButton::TopRight);
        samples->service(hardware);
        std::ifstream in(root / "Banks" / "MINE.mldb", std::ios::binary);
        const std::vector<uint8_t> bank((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(bank == save_bank(bank_of(project, 0, tr.bank, "MINE")) && bank != save_bank(bank_of(project, 1, other.bank, "MINE")));
        // Two banks filled: SAVE BANK's sheet comes first, and its SAVE names and saves the kit it opened on,
        // though another track is in hand by then.
        const auto bank_c = tr.pads[2 * 16]; // empty, as the checks below want it again
        tr.pads[2 * 16] = tr.pads[0]; // bank C's first pad
        c.select_track(0);
        c.open(PageId::Samples);
        chord();
        CHECK(ui.sheet_open && ui.kit_sheet.save && ui.name.target != NameTarget::Bank);
        c.select_track(1);
        c.save_bank_name(true); // WHOLE KIT
        CHECK(ui.name.target == NameTarget::Bank && ui.name.track == 0 && ui.name.bank == tr.bank % sampler_banks);
        ui.name.set("BOTH");
        tap(SurfaceButton::TopRight);
        samples->service(hardware);
        std::ifstream both_in(root / "Banks" / "BOTH.mldb", std::ios::binary);
        const std::vector<uint8_t> both((std::istreambuf_iterator<char>(both_in)), std::istreambuf_iterator<char>());
        CHECK(!both.empty() && both == save_banks(banks_of(project, 0, uint8_t(1u | 1u << 2), "BOTH")));
        tr.pads[2 * 16] = bank_c;
        setenv("MELODEE_PROJECTS", (fs::path(card) / "Melodee" / "Projects").c_str(), 1);
        setenv("MELODEE_INTERNAL_PROJECTS", (fs::path(card) / "internal").c_str(), 1);
        auto store = std::make_unique<ProjectStore>(); // Save sound needs somewhere to keep the sound
        shell->set_store(store.get());
        for (unsigned t : {2u, 3u}) load_sound(project.tracks[t], EngineKind::Midi, 0);
        c.select_track(2);
        c.open(PageId::Edit);
        chord();
        CHECK(ui.name.target == NameTarget::Sound);
        ui.name.set("LEAD");
        c.select_track(3);
        tap(SurfaceButton::TopRight);
        CHECK(std::string(project.tracks[2].name) == "LEAD" && std::string(project.tracks[3].name) != "LEAD");
        // Its header and accent say what it was opened for, whichever track or sequence is in hand when it is drawn: the
        // band over the knobs is drawn the same with another in hand as with its own.
        auto band = [&] {
            shell->snapshot(*drawn, now);
            juce::Image image(juce::Image::ARGB, int(ui::zone::width), int(ui::zone::height), true);
            {
                juce::Graphics g(image);
                ui::Paint paint(g);
                g.fillAll(ui::colour::bg);
                draw_name_sheet(paint, *drawn);
            }
            std::vector<uint32_t> pixels;
            for (int y = 0; y < int(ui::zone::knobs_y); ++y)
                for (int x = 0; x < int(ui::zone::width); ++x) pixels.push_back(image.getPixelAt(x, y).getARGB());
            return pixels;
        };
        auto same = [&](auto open, auto elsewhere, auto back) { // opened and drawn; another in hand, drawn again; cancelled
            back();
            open();
            ui.name.set("NAME");
            const auto own = band();
            elsewhere();
            const auto other = band();
            CHECK(ui.name.open());
            tap(SurfaceButton::TopLeft); // CANCEL
            CHECK(!ui.name.open() && own == other);
        };
        project.tracks[1].bank = 1; // another bank letter in hand
        same([&] { c.open(PageId::Edit); chord(); CHECK(ui.name.target == NameTarget::Sound); }, [&] { c.select_track(3); }, [&] { c.select_track(2); });
        same([&] { c.open(PageId::Samples); chord(); CHECK(ui.name.target == NameTarget::Bank); }, [&] { c.select_track(1); },
             [&] { c.select_track(0); });
        same([&] { c.name_track(2); CHECK(ui.name.target == NameTarget::Track); }, [&] { c.select_track(0); }, [&] { c.select_track(2); });
        same([&] { c.name_scene(2); CHECK(ui.name.target == NameTarget::Scene); }, [&] { project.scene = 0; }, [&] { project.scene = 2; });
        project.scene = 0;
        shell->set_store(nullptr);
    }
    shell->set_library(nullptr);
    shell->set_plugins(nullptr);
}
