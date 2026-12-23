// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/print_engine.h"
#include "melodee/shell/app_profile.h"
#include "melodee/engine/auto_probe.h"
#include "melodee/engine/effects.h"
#include "melodee/engine/external_notes.h"
#include "melodee/engine/engine_host.h"
#include "melodee/engine/print_player.h"
#include "melodee/engine/print_render.h"
#include "melodee/engine/release_fit.h"
#include "melodee/engine/loop_find.h"
#include "melodee/engine/pad_flatten.h"
#include "melodee/engine/stream_pager.h"
#include "melodee/engine/sample_data.h"
#include "melodee/model/project_file.h"
#include "melodee/model/scales.h"
#include "melodee/plugin/plugin_rack.h"
#include "melodee/shell/folder_entries.h"
#include "melodee/shell/mpc3_export.h"
#include "melodee/shell/sample_library.h"
#include "melodee/shell/sample_sound.h"
#include "melodee/shell/whole_file.h"
#include "melodee/shell/xpm_write.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fcntl.h>
#include <fstream>
#include <sched.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <set>
#include <unistd.h>

namespace melodee {
namespace fs = std::filesystem;

namespace {
// Freeze plan F2d: threads a print's plug-ins start (TONE3000's workers and model loaders) run at SCHED_IDLE like
// the print thread, not at the priority of the thread that opened them (the plug-ins' message thread): at normal
// priority they took turns with the live copy's own workers, which its audio waits for. The process's threads now,
// and those not in `before` put at SCHED_IDLE.
std::set<long> task_ids() {
    std::set<long> out;
    std::error_code e;
    for (const auto& entry : FolderEntries("/proc/self/task", e)) out.insert(std::atol(entry.path().filename().c_str()));
    if (e) out.clear(); // hdslaveOS: none is told new by a list short of some, the audio's among them
    return out;
}
void idle_new_threads(const std::set<long>& before, std::set<long>& done) {
#if defined(__linux__)
    if (before.empty()) return;
    sched_param none {};
    for (long tid : task_ids())
        if (!before.count(tid) && done.insert(tid).second) sched_setscheduler(pid_t(tid), SCHED_IDLE, &none);
#else
    (void)before; (void)done;
#endif
}
using Clock = std::chrono::steady_clock;
double since(Clock::time_point t0) { return std::chrono::duration<double>(Clock::now() - t0).count(); }

constexpr double plugin_wait_seconds = 60; // a plug-in not open by then fails the print
constexpr unsigned kept_lines = 8;
constexpr unsigned most_takes = 10000; // of one clip's prints
constexpr unsigned print_data_at = 4096; // freeze plan F2b: a print's frames start on a page (WavStream's data_at)

// A print file's frames: where they start and how many bytes, if it is `channels` (2, or more with a kit's pad sends
// beside it) of 32-bit float at `rate` with them on a page's boundary (as print_one() writes it); false otherwise (an
// older print: printed again).
bool print_layout(const std::string& path, unsigned rate, unsigned channels, uint64_t& offset, uint64_t& bytes) {
    std::ifstream in(path, std::ios::binary);
    unsigned char h[12];
    if (!in.read(reinterpret_cast<char*>(h), 12) || std::memcmp(h, "RIFF", 4) || std::memcmp(h + 8, "WAVE", 4)) return false;
    auto u32 = [](const unsigned char* b) { return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24; };
    bool format = false;
    uint64_t at = 12;
    while (in.read(reinterpret_cast<char*>(h), 8)) {
        uint32_t size = u32(h + 4);
        if (!std::memcmp(h, "fmt ", 4)) {
            unsigned char f[16];
            if (size < 16 || !in.read(reinterpret_cast<char*>(f), 16)) return false;
            format = (f[0] | f[1] << 8) == 3 && unsigned(f[2] | f[3] << 8) == channels && u32(f + 4) == rate && (f[14] | f[15] << 8) == 32;
            in.seekg(std::streamoff(at + 8 + size + (size & 1)));
        } else if (!std::memcmp(h, "data", 4)) {
            offset = at + 8; bytes = size;
            return format && offset % print_data_at == 0;
        } else {
            in.seekg(std::streamoff(at + 8 + size + (size & 1)));
        }
        at += 8 + uint64_t(size) + (size & 1);
    }
    return false;
}

// hdslaveOS: which print a file is (PrintRecord::made): the number in its mark, or, for one an older build wrote, a hash of
// its length and of 64 pieces of its frames. 0: it cannot be read.
uint64_t print_number(const std::string& path, uint64_t offset, uint64_t bytes) {
    if (const uint64_t marked = print_mark_number(wav_comment(path))) return marked;
    constexpr uint64_t piece = 4096, pieces = 64;
    std::ifstream in(path, std::ios::binary);
    std::array<char, piece> data;
    uint64_t h = 0xcbf29ce484222325ull;
    const auto add = [&](uint8_t b) { h ^= b; h *= 0x100000001b3ull; };
    for (unsigned k = 0; k < 8; ++k) add(uint8_t(bytes >> (8 * k)));
    for (uint64_t k = 0; k < pieces; ++k) {
        const uint64_t at = bytes > piece ? (bytes - piece) * k / (pieces - 1) / piece * piece : 0, n = std::min(piece, bytes - at);
        if (!in.seekg(std::streamoff(offset + at)) || !in.read(data.data(), std::streamsize(n))) return 0;
        for (uint64_t b = 0; b < n; ++b) add(uint8_t(data[b]));
    }
    return h ? h : 1;
}

// hdslaveOS: the record has its own file (model/print.h): there, whole, at whatever rate, and the one it was made as.
// `frames`: how many it holds, `made`: which it is.
bool print_its_own(const fs::path& folder, const PrintRecord& r, uint64_t& frames, uint64_t& made) {
    if (r.file.empty() || fs::path(r.file).filename() != r.file) return false; // a name, no path out of the folder
    const auto path = (folder / r.file).string();
    uint64_t offset = 0, bytes = 0;
    std::error_code e;
    if (!fs::is_regular_file(path, e) || !print_layout(path, r.rate, r.channels(), offset, bytes)) return false;
    const auto size = fs::file_size(path, e);
    frames = bytes / (r.channels() * sizeof(float));
    if (e || !frames || size < offset + bytes) return false;
    made = print_number(path, offset, bytes);
    return made && (!r.made || r.made == made);
}

// hdslaveOS: whether a print may be written as `path` (as a .part first): nothing is there under either name, but for the
// .part of one of ours cut short. What cannot be asked counts as there.
bool name_free(const fs::path& path) {
    const fs::path part = path.string() + ".part";
    return nothing_at(path) && (nothing_at(part) || print_mark_number(wav_comment(part.string())));
}

// hdslaveOS: a print whose end is not as this build makes it: a Ring print of an older build that stopped at its limit,
// ten seconds after the pass, where more of the sound may have followed (its last frames say nothing: an echo's next
// repeat may have been still to come), or one made over another's file, its record with the old length. Asked only for a
// clip the player freezes (PrintJob::again): everywhere else such a print plays as it is.
bool end_outdated(const PrintRecord& r, uint64_t frames) {
    if (frames != r.frames) return true;
    if (r.full_tail || r.tail != PrintTail::Ring || !r.rate) return false;
    const double after = double(frames) / r.rate - double(r.pass) / dsp::model_rate; // (the pass is counted in another rate's frames)
    return std::fabs(after - print_ring_limit_seconds) < 0.01;
}

// hdslaveOS: whether the clip may play one of its kit's sounds in reverse. An older build's print of a reversed one shot
// that is stretched (Warp, Follow, a pitch of its own) is silent where its first segment is, so it is made anew as one
// whose end is not as this build makes it, at the player's freeze alone. One not stretched comes out as it was.
bool plays_reversed(const Project& project, const PatternBank& bank, unsigned t, unsigned pattern) {
    const Track& track = project.tracks[t % track_count];
    if (track.engine != EngineKind::Sampler) return false;
    for (const auto& pad : track.pads) if (pad.used() && pad.reverse) return true;
    for (unsigned n = 0; n < sample_slots; ++n) if (project.chops[n].used() && project.chops[n].slices.any_reversed()) return true;
    for (const auto& e : bank.at[t % track_count][pattern % pattern_count].events)
        if (const auto play = step_play(e.flags); play == StepPlay::Reverse || play == StepPlay::Random) return true;
    return false;
}

// hdslaveOS: whether a print of the clip would be without a sample it plays, as that one is not loaded. `project` and
// `bank`: print_project()'s. Every pad counts where something else than the clip's notes can hit one (the MIDI FX, an
// arp, chords), else those its notes hit, and the pads they link to.
bool lacks_sample(const Project& project, const PatternBank& bank, unsigned t, unsigned pattern,
                  const std::array<const SampleData*, sample_slots>& samples) {
    const Track& track = project.tracks[t % track_count];
    const auto gone = [&](unsigned slot) { return slot < sample_slots && project.samples[slot].used() && !samples[slot]; };
    if (track.engine != EngineKind::Sampler) {
        for (unsigned n = 0; n < sample_slots; ++n) if (gone(n)) return true;
        return false;
    }
    bool every = track.arp || track.chord;
    for (const auto& slot : track.note_fx.slots) every |= slot.kind != NoteFxKind::None && !slot.bypass;
    std::array<bool, sampler_pads> hit {};
    if (every) hit.fill(true);
    for (const auto& e : bank.at[t % track_count][pattern % pattern_count].events) {
        const int pad = int(e.key) - int(sampler_first_note);
        if (e.sample && gone(e.sample - 1u)) return true; // step SOUND
        if (pad >= 0 && pad < int(sampler_pads)) hit[size_t(pad)] = true;
    }
    for (unsigned pad = 0; pad < sampler_pads; ++pad)
        for (unsigned at = pad, k = 0; hit[pad] && k < 16 && track.pads[at].link; ++k) hit[at = at / 16 * 16 + (track.pads[at].link - 1u) % 16] = true;
    for (unsigned n = 0; n < sample_slots; ++n) {
        if (!gone(n)) continue;
        for (unsigned pad = 0; pad < sampler_pads; ++pad) if (hit[pad] && track.pads[pad].used() && track.pads[pad].plays(uint16_t(n))) return true;
    }
    return false;
}

long rss_kb() {
    std::ifstream in("/proc/self/status");
    std::string line;
    while (std::getline(in, line)) if (line.rfind("VmRSS:", 0) == 0) return std::atol(line.c_str() + 6);
    return 0;
}

// The effects' delay blocks a print of track `t` can take: its chain's and its pads' chains', and two to spare.
unsigned delay_blocks_for(const Track& t) {
    unsigned n = 2;
    auto count = [&](const Chain& c, bool track_chain) {
        for (const auto& slot : c.slots) {
            auto kind = EffectKind(slot.kind);
            if (effect_needs_memory(kind) || (kind == EffectKind::Limiter && (track_chain || slot.params[2] > 0))) ++n;
        }
    };
    count(t.fx, true); // Motion and modulators can turn on any track Limiter's lookahead during the print
    for (const auto& c : t.pad_fx.at) count(c, false);
    if (t.engine == EngineKind::Plugin) n += 2; // its performance knobs' echo and reverb (engine/macros.h)
    return std::min(n, DelayPool::blocks);
}

// A print host (EngineHost::Lean) holding `project` (a print_project()), its samples offered and its plug-ins open
// in a rack of its own, staged apart from the live rack's, at `states`. `error` says why not.
struct PrintHost {
    std::unique_ptr<EngineHost> host;
    std::unique_ptr<PluginRack> rack;
    bool streams = false; // an instrument streamed from the card: its pager runs
    std::set<long> threads_before, threads_idle; // freeze plan F2d: the print's plug-ins' threads at SCHED_IDLE
    std::string error;
    PrintHost() = default;
    PrintHost(PrintHost&&) = default;
    PrintHost& operator=(PrintHost&&) = default;
    ~PrintHost() {
        if (streams && host) host->streams().stop();
        rack.reset(); // its plug-ins freed before the host
        host.reset();
    }
};

PrintHost open_print_host(const Project& project, const PatternBank& bank, const Track& track,
                          const std::array<const SampleData*, sample_slots>& samples,
                          const std::array<std::vector<uint8_t>, max_plugins>& states, const std::string& card_top,
                          const std::atomic<bool>& cancelled, bool ring = false) {
    PrintHost h;
    h.host = std::make_unique<EngineHost>(EngineHost::Lean {delay_blocks_for(track)});
    auto& host = h.host;
    if (stock_pad_sound()) host->use_stock_pads(); // the stock app's Resample Pad renders the pad as it plays it
    host->set_audio_format(dsp::sample_rate(), EngineHost::block);
    host->load(project, bank); // a fresh host: the first pad hit gets clean, ready delay lines
    // An instrument streamed from the card: its pager runs, and the print goes no faster than real time, as the
    // live pager's reads would (a print faster than that would outrun the card's reads; freeze plan F2b).
    for (unsigned n = 0; n < sample_slots; ++n) h.streams |= project.samples[n].used() && samples[n] && samples[n]->multi;
    if (h.streams) host->streams().start();
    std::vector<int32_t> out(EngineHost::block * 2);
    auto idle = [&] { host->render(out.data(), EngineHost::block, 1.0f); };
    for (unsigned n = 0; n < sample_slots; ++n) { // the slots it plays; the offers' queue taken a block at a time
        if (!project.samples[n].used() || !samples[n]) continue;
        while (!host->offer_sample(n, samples[n])) idle();
    }
    idle();
    bool plugins = false;
    for (const auto& ref : project.plugins) plugins |= ref.used();
    if (plugins) { // its own rack: the plug-ins opened again, staged apart from the live rack's
        start_plugin_messages(); // a thread of the live rack's, not one of the print's
        h.threads_before = task_ids();
        h.rack = std::make_unique<PluginRack>(*host, "print-", ring);
        h.rack->set_card(card_top);
        h.rack->set_states(states);
        h.rack->sync(project);
        auto w0 = Clock::now();
        while (h.error.empty()) {
            bool ready = true;
            for (unsigned entry = 0; entry < max_plugins; ++entry) {
                if (!project.plugins[entry].used()) continue;
                auto st = h.rack->status(entry);
                if (st == PluginStatus::Failed || st == PluginStatus::Crashed) h.error = "plug-in did not open: " + h.rack->summary();
                ready &= st == PluginStatus::Ready;
            }
            // Loading takes wall time. Start every print at the same effect and plug-in phase.
            if (host->attach_print_plugins(project) && ready) break;
            if (cancelled.load()) h.error = "stopped";
            else if (since(w0) > plugin_wait_seconds) h.error = "plug-in did not open in time";
            else std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        if (h.error.empty()) idle(); // one silent block for the fully attached rack
        idle_new_threads(h.threads_before, h.threads_idle);
    }
    return h;
}

std::string line_of(const PrintResult& r) {
    char text[320];
    if (!r.error.empty())
        std::snprintf(text, sizeof(text), "track=%u pattern=%s error=%s", r.record.track + 1u, print_pattern_name(r.record.pattern).c_str(),
                      r.error.c_str());
    else
        std::snprintf(text, sizeof(text), "track=%u pattern=%s %s rate=%u frames=%u pass=%u tap=%s tail=%s seconds=%.2f times_real=%.1f "
                      "host_mb=%.1f bytes=%llu file=%s",
                      r.record.track + 1u, print_pattern_name(r.record.pattern).c_str(), r.made ? "made" : "unchanged", r.record.rate, r.record.frames,
                      r.record.pass, tap_name(r.record.tap), tail_name(r.record.tail), r.seconds, r.times_real, r.host_mb,
                      (unsigned long long)r.bytes, r.record.file.c_str());
    if (!r.kept.empty()) return std::string(text) + " kept=" + r.kept;
    return text;
}
} // namespace

PrintEngine::PrintEngine(SampleLibrary* samples) : library(samples) {
    thread = std::thread([this] { run(); });
}

PrintEngine::~PrintEngine() {
    {
        std::lock_guard<std::mutex> held(lock);
        stopping = true;
    }
    cancelled.store(true);
    wake.notify_all();
    if (thread.joinable()) thread.join();
    for (auto& r : ready) trash.push_back(r.pack);
    ready.clear();
    empty_trash();
}

bool PrintEngine::take_ready(FreezeReady& out) {
    std::lock_guard<std::mutex> held(lock);
    if (ready.empty()) return false;
    out = std::move(ready.front());
    ready.pop_front();
    return true;
}

void PrintEngine::return_ready(FreezeReady result) {
    std::lock_guard<std::mutex> held(lock);
    ready.push_front(std::move(result));
}

bool PrintEngine::holding() const {
    std::lock_guard<std::mutex> held(lock);
    return running.load() || waiting || sweeping || in_sweep || packs > 0;
}

void PrintEngine::sweep(const std::string& project_path, std::vector<std::string> named, std::vector<std::string> saved) {
    std::lock_guard<std::mutex> held(lock);
    sweeping = std::make_unique<Sweep>(Sweep {project_path, std::move(named), std::move(saved)});
    wake.notify_all();
}

// Only what is surely ours and surely no one's any more (model/print.h: Removing). In any doubt it all stays.
void PrintEngine::sweep_now(const Sweep& s) {
    const fs::path project(s.project_path), folder(prints_folder(s.project_path));
    const auto has = [](const std::vector<std::string>& names, const std::string& name) { return std::find(names.begin(), names.end(), name) != names.end(); };
    std::error_code e;
    if (project.extension() != ".mldp" || !fs::is_directory(folder, e)) return; // (what an .xpj names is not read here)
    if (!nothing_at(fs::path(project).replace_extension(".xpj"))) return; // "Song.xpj" beside "Song.mldp": the same folder
    // What the project's file names, as it is on the card now: it may be another card's, with a project of the same name.
    std::vector<std::string> on_card;
    {
        std::ifstream in(project, std::ios::binary);
        const auto size = fs::file_size(project, e);
        if (e) return;
        std::vector<uint8_t> data(size);
        if (!in.read(reinterpret_cast<char*>(data.data()), std::streamsize(size)) || !print_files_in(data, on_card)) return;
    }
    for (const auto& name : s.saved) if (!has(on_card, name)) return; // not the one opened or saved
    std::vector<fs::path> gone;
    std::error_code failed;
    for (const auto& entry : FolderEntries(folder, failed)) {
        std::string name = entry.path().filename().string();
        const bool part = entry.path().extension() == ".part"; // none is being written: this thread writes them
        if (part) name = entry.path().stem().string();
        if (!print_file_named(name) || (!part && (has(s.named, name) || has(on_card, name)))) continue;
        if (entry.is_regular_file(e) && print_mark_number(wav_comment(entry.path().string()))) gone.push_back(entry.path());
    }
    if (failed) return;
    for (const auto& path : gone) fs::remove(path, e);
}

void PrintEngine::discard(FreezePack* pack) {
    if (!pack) return;
    std::lock_guard<std::mutex> held(lock);
    trash.push_back(pack);
    wake.notify_all();
}

void PrintEngine::empty_trash() {
    std::vector<FreezePack*> going;
    {
        std::lock_guard<std::mutex> held(lock);
        going.swap(trash);
    }
    if (going.empty()) return;
    if (pager) pager->flush(); // the pager has seen every close the audio thread sent: no pin of theirs is taken after
    for (auto* pack : going) delete pack; // their files' mappings go with them
    std::lock_guard<std::mutex> held(lock);
    packs -= int(going.size());
}

bool PrintEngine::start(PrintJob job) {
    std::lock_guard<std::mutex> held(lock);
    if (running.load() || waiting) return false;
    cancelled.store(false);
    left_project.store(false);
    running.store(true, std::memory_order_release);
    waiting = std::make_unique<PrintJob>(std::move(job));
    wake.notify_all();
    return true;
}

void PrintEngine::cancel() { cancelled.store(true); }

void PrintEngine::post(const Command& command, uint64_t at) {
    std::lock_guard<std::mutex> held(lock);
    auto place = outbox.end();
    while (place != outbox.begin() && std::prev(place)->first > at) --place; // by frame; equal frames in the order posted
    outbox.insert(place, {at, command});
}

void PrintEngine::forget() {
    std::lock_guard<std::mutex> held(lock);
    outbox.clear();
}

bool PrintEngine::due(uint64_t now, Command& out) {
    std::lock_guard<std::mutex> held(lock);
    if (outbox.empty() || outbox.front().first > now) return false;
    out = outbox.front().second;
    outbox.pop_front();
    return true;
}

bool PrintEngine::take_flattened(FlattenResult& out) {
    std::lock_guard<std::mutex> held(lock);
    if (flattened.empty()) return false;
    out = std::move(flattened.front());
    flattened.pop_front();
    return true;
}

bool PrintEngine::take_probed(AutoProbeResult& out) {
    std::lock_guard<std::mutex> held(lock);
    if (probed.empty()) return false;
    out = std::move(probed.front());
    probed.pop_front();
    return true;
}

bool PrintEngine::take_sampled(AutoSampleResult& out) {
    std::lock_guard<std::mutex> held(lock);
    if (sampled.empty()) return false;
    out = std::move(sampled.front());
    sampled.pop_front();
    return true;
}

bool PrintEngine::take(PrintResult& out) {
    std::lock_guard<std::mutex> held(lock);
    if (results.empty()) return false;
    out = std::move(results.front());
    results.pop_front();
    return true;
}

void PrintEngine::note(const std::string& line) {
    std::lock_guard<std::mutex> held(lock);
    lines.push_back(line);
    while (lines.size() > kept_lines) lines.pop_front();
}

std::string PrintEngine::status() const {
    std::lock_guard<std::mutex> held(lock);
    std::string s = running.load() ? "printing " + doing : "idle";
    for (const auto& l : lines) s += " | " + l; // one line: ctl answers a line
    return s;
}

PrintProgress PrintEngine::progress() const {
    std::lock_guard<std::mutex> held(lock);
    return shown;
}

void PrintEngine::run() {
#if defined(__linux__)
    sched_param none {};
    sched_setscheduler(0, SCHED_IDLE, &none); // only the time nothing else wants: the audio never waits for a print
#endif
    while (true) {
        std::unique_ptr<PrintJob> job;
        {
            std::unique_lock<std::mutex> held(lock);
            wake.wait(held, [&] { return stopping || waiting || sweeping || !trash.empty(); });
            if (stopping) return;
            if (sweeping) { // before the job: what it was asked with is older than any print the job makes
                const auto s = std::move(sweeping);
                in_sweep = true;
                held.unlock();
                sweep_now(*s);
                held.lock();
                in_sweep = false;
            }
            job = std::move(waiting);
        }
        empty_trash();
        if (!job) continue;
        sounds_read.clear();
        card_wait.reset();
        samples_in = !job->opening;
        PrintTable known = job->known; // with each print made or found unchanged, for a freeze's pack
        ClipSet printed {};
        std::string why; // the first of the freeze's own that could not be printed
        {
            std::lock_guard<std::mutex> held(lock);
            shown = PrintProgress {};
            shown.busy = true; shown.track = uint8_t(job->track); shown.freeze = job->freeze; shown.serial = job->serial;
            shown.count = uint16_t(job->patterns.size());
        }
        auto samples = library ? library->hold_samples() : std::array<const SampleData*, sample_slots> {};
        if (job->flatten || job->normalize) { // a kit pad baked into a sample of its own (or a Normalize's file), not patterns
            FlattenResult made = job->normalize ? normalize_one(*job) : flatten_one(*job, samples);
            if (library) library->release_samples();
            std::lock_guard<std::mutex> held(lock);
            char line[200];
            std::snprintf(line, sizeof(line), "%s track=%u pad=%u %s seconds=%.2f", made.extract ? "extract" : made.normalize ? "normalize" : "flatten", made.track + 1u, made.pad + 1u,
                          made.error.empty() ? ("frames=" + std::to_string(made.frames) + (made.loop ? " loop=" + std::to_string(made.loop_start) : std::string())).c_str()
                                             : ("error=" + made.error).c_str(),
                          made.seconds);
            lines.push_back(line);
            while (lines.size() > kept_lines) lines.pop_front();
            flattened.push_back(std::move(made));
            doing.clear();
            shown.busy = false; shown.pattern = -1;
            running.store(false, std::memory_order_release);
            continue;
        }
        if (job->probing) { // the auto sampler's check: a few notes heard, nothing kept
            AutoProbeResult heard = probe_track(*job, samples);
            if (library) library->release_samples();
            std::lock_guard<std::mutex> held(lock);
            const auto& f = heard.found;
            lines.push_back("autosample-check track=" + std::to_string(job->track + 1) + " " +
                            (heard.error.empty() ? "kind=" + std::string(f.kind == AutoKind::Mono ? "mono" : f.kind == AutoKind::Drums ? "drums" : "keys")
                                                       + " glide_ms=" + std::to_string(int(std::lround(f.glide * 1000))) + " legato=" + std::to_string(f.legato) + " tied=" + std::to_string(f.tied)
                                                       + " accent=" + std::to_string(f.accent) + " takes=" + std::to_string(f.takes)
                                                       + " sustains=" + std::to_string(f.sustains) + " moves=" + std::to_string(f.moves) + " hold_s=" + std::to_string(int(std::lround(f.hold * 10)) / 10) + "." + std::to_string(int(std::lround(f.hold * 10)) % 10) + " release_ms=" + std::to_string(int(std::lround(f.release * 1000)))
                                                       + " sounds=" + std::to_string(f.sounding()) + heard.heard
                                                 : "error=" + heard.error));
            while (lines.size() > kept_lines) lines.pop_front();
            probed.push_back(std::move(heard));
            doing.clear();
            shown.busy = false; shown.checking = false; shown.pattern = -1;
            running.store(false, std::memory_order_release);
            continue;
        }
        if (job->autosample) { // the auto sampler: notes, not patterns
            std::string check_failed; // its check found no sound, an input that clips, or was called off: nothing is sampled
            std::unique_ptr<NoteSource> checked; // an instrument outside: the check's notes, sampled with next
            int check_key = -1;
            if (job->probe_first) { // as the sheet does: the check first, its findings sampled with
                AutoProbeResult heard = probe_track(*job, samples, job->external ? &checked : nullptr);
                if (heard.error.empty()) job->sampling.found = heard.found;
                check_failed = heard.error;
                check_key = heard.key;
                std::lock_guard<std::mutex> held(lock);
                const auto& f = heard.found;
                lines.push_back("autosample-check track=" + std::to_string(job->track + 1) + " kind=" +
                                std::string(f.kind == AutoKind::Mono ? "mono" : f.kind == AutoKind::Drums ? "drums" : "keys") +
                                " glide_ms=" + std::to_string(int(std::lround(f.glide * 1000))) + " legato=" + std::to_string(f.legato) + " tied=" + std::to_string(f.tied) +
                                " accent=" + std::to_string(f.accent) + " takes=" + std::to_string(f.takes) + " sustains=" + std::to_string(f.sustains) + " moves=" + std::to_string(f.moves) + " hold_s=" + std::to_string(int(std::lround(f.hold * 10)) / 10) + "." + std::to_string(int(std::lround(f.hold * 10)) % 10) + " release_ms=" + std::to_string(int(std::lround(f.release * 1000))) +
                                " sounds=" + std::to_string(f.sounding()) + (heard.error.empty() ? std::string() : " error=" + heard.error) + heard.heard);
                while (lines.size() > kept_lines) lines.pop_front();
                shown.checking = false;
            }
            AutoSampleResult made;
            if (check_failed.empty()) made = sample_track(*job, samples, std::move(checked));
            else {
                made.project_path = job->project_path; made.track = job->track % track_count; made.name = job->sample_name;
                made.error = check_failed;
                made.key = check_key;
            }
            if (library) library->release_samples();
            std::lock_guard<std::mutex> held(lock);
            lines.push_back("autosample track=" + std::to_string(job->track + 1) + " " +
                            (made.error.empty() ? "made=" + made.program + " samples=" + std::to_string(made.samples)
                                                      + " loops=" + std::to_string(made.loops) + " release_ms=" + std::to_string(int(std::lround(made.release * 1000)))
                                                      + (made.release_slow > 0 ? "+" + std::to_string(int(std::lround(made.release_slow * 1000))) + "@"
                                                                                     + std::to_string(int(std::lround(20 * std::log10(made.release_share)))) + "dB"
                                                                               : std::string())
                                                      + " centred=" + std::to_string(made.centred) + " mono=" + std::to_string(made.mono) + " layers=" + std::to_string(made.layers) + " " + made.release_note
                                                : "error=" + made.error) +
                            " seconds=" + std::to_string(int(std::lround(made.seconds))));
            while (lines.size() > kept_lines) lines.pop_front();
            sampled.push_back(std::move(made));
            doing.clear();
            shown.busy = false; shown.pattern = -1;
            running.store(false, std::memory_order_release);
            continue;
        }
        std::vector<Written> made;
        for (uint8_t pattern : job->patterns) {
            if (cancelled.load()) break;
            empty_trash();
            {
                std::lock_guard<std::mutex> held(lock);
                doing = "track=" + std::to_string(job->track + 1) + " pattern=" + print_pattern_name(pattern);
                shown.pattern = int16_t(pattern); shown.fraction = 0;
            }
            made.push_back(print_one(*job, pattern, samples));
            if (!made.back().part.empty()) job->names.push_back(made.back().result.record.file);
            std::lock_guard<std::mutex> held(lock);
            auto& bits = made.back().result.error.empty() ? shown.done : shown.failed;
            bits[pattern / 64] |= uint64_t(1) << (pattern % 64);
            ++shown.through;
            shown.pattern = -1; shown.fraction = 0;
        }
        if (library) library->release_samples();
        settle(*job, made);
        for (auto& [r, part, stands] : made) {
            const uint8_t pattern = r.record.pattern;
            if (r.error.empty()) { known.put(r.record); printed[pattern / 64] |= uint64_t(1) << (pattern % 64); }
            else if (why.empty() && !has_clip(job->added, pattern)) why = r.error;
            std::lock_guard<std::mutex> held(lock);
            if (!r.error.empty()) { // told so already, unless it was not all of it brought onto the card
                shown.done[pattern / 64] &= ~(uint64_t(1) << (pattern % 64));
                shown.failed[pattern / 64] |= uint64_t(1) << (pattern % 64);
            }
            lines.push_back(line_of(r));
            while (lines.size() > kept_lines) lines.pop_front();
            results.push_back(std::move(r));
        }
        if (job->freeze) { // freeze plan F2b: the prints mapped for the audio thread, or why not
            FreezeReady f;
            const bool stopped = cancelled.load();
            ClipSet spare = job->added;
            if (job->restoring) for (size_t n = 0; n < spare.size(); ++n) spare[n] |= job->standing[n]; // nothing of it plays on meanwhile: what there is does
            for (uint8_t p : job->patterns) f.left_out += job->restoring && has_clip(job->standing, p) && !has_clip(printed, p);
            const unsigned left_out = f.left_out;
            const bool failed = stopped || !clips_in_pack(job->patterns, spare, printed) || job->patterns.empty();
            if (failed) {
                f.project_path = job->project_path; f.track = job->track; f.serial = job->serial;
                f.error = stopped ? "stopped" : why.empty() ? "a print failed" : why;
            } else {
                std::lock_guard<std::mutex> held(lock);
                doing = "track=" + std::to_string(job->track + 1) + " mapping";
            }
            if (!failed) f = freeze_pack(*job, known);
            f.added = job->added;
            f.left_out = left_out;
            if (f.pack) for (uint8_t p : job->patterns) f.in_pack[p / 64] |= uint64_t(1) << (p % 64);
            std::lock_guard<std::mutex> held(lock);
            lines.push_back("freeze track=" + std::to_string(job->track + 1) + (f.pack ? " ready" : " error=" + f.error));
            while (lines.size() > kept_lines) lines.pop_front();
            packs += f.pack != nullptr;
            ready.push_back(std::move(f));
        }
        std::lock_guard<std::mutex> held(lock);
        doing.clear();
        shown.busy = false; shown.pattern = -1;
        running.store(false, std::memory_order_release);
    }
}

// Freeze plan F2b: each print of the job's patterns mapped from the card, its first second and a chunk at each bar
// line pinned (StreamPager::hold) so the audio thread can start it at once there.
FreezeReady PrintEngine::freeze_pack(const PrintJob& job, const PrintTable& known) {
    FreezeReady f;
    f.project_path = job.project_path; f.track = job.track; f.serial = job.serial;
    auto pack = std::make_unique<FreezePack>();
    pack->track = uint8_t(job.track);
    pack->tap = job.tap;
    pack->deep = job.deep; // freeze plan F2d
    pack->serial = job.serial;
    pack->transport = hears_transport(*job.project, job.track); // its plug-in hears the song stopped under its prints
    { // freeze plan F2c: what its prints were made at (a print whose hash still matches was made at these too)
        Mix m = print_mix(job.project->tracks[job.track % track_count]);
        pack->level = m.level; pack->pan = m.pan;
    }
    const unsigned rate = unsigned(std::lround(dsp::sample_rate()));
    const std::string folder = prints_folder(job.project_path);
    const Track& track = job.project->tracks[job.track % track_count];
    const unsigned bar = std::max(1u, job.project->bar_ticks());
    for (auto it = mapped_prints.begin(); it != mapped_prints.end();) {
        if (it->second.source.expired()) it = mapped_prints.erase(it);
        else ++it;
    }
    for (uint8_t p : job.patterns) {
        const PrintRecord* rec = known.find(job.track, p);
        if (!rec) { f.error = "no print of " + print_pattern_name(p); return f; }
        const std::string path = (fs::path(folder) / rec->file).string();
        uint64_t offset = 0, bytes = 0;
        if (rec->rate != rate || !print_layout(path, rate, rec->channels(), offset, bytes)) { f.error = "print " + rec->file + " unreadable"; return f; }
        int fd = ::open(path.c_str(), O_RDONLY);
        struct stat st {};
        if (fd < 0 || fstat(fd, &st) != 0 || uint64_t(st.st_size) < offset + bytes) { if (fd >= 0) ::close(fd); f.error = "cannot open " + rec->file; return f; }
        const uint32_t ticks = std::max(1u, played_pattern(job.bank->at[job.track][p], track.speed).length);
        auto& cached = mapped_prints[path];
        std::shared_ptr<PrintSource> source;
        if (cached.record == *rec && cached.device == uint64_t(st.st_dev) && cached.inode == uint64_t(st.st_ino) &&
            cached.bytes == uint64_t(st.st_size) && cached.offset == offset && cached.bar == bar && cached.ticks == ticks &&
            cached.modified_seconds == st.st_mtim.tv_sec && cached.modified_nanos == st.st_mtim.tv_nsec)
            source = cached.source.lock();
        const bool reuse = bool(source);
        if (!reuse) {
            void* map = mmap(nullptr, size_t(st.st_size), PROT_READ, MAP_SHARED, fd, 0);
            if (map == MAP_FAILED) { ::close(fd); f.error = "cannot map " + rec->file; return f; }
            source = std::make_shared<PrintSource>();
            auto& part = source->part;
            part.mapping = map; part.mapping_bytes = size_t(st.st_size);
            part.left = part.right = reinterpret_cast<const float*>(static_cast<const char*>(map) + offset);
        }
        ::close(fd);

        auto clip = std::make_unique<PrintClip>(source);
        clip->set_sends(rec->sends); // a kit's pad sends ride along in pairs after the print's own two
        const unsigned s = clip->stride;
        auto& part = source->part;
        clip->frames = uint32_t(std::min<uint64_t>(bytes / (4 * s), rec->frames));
        clip->rate = rate;
        clip->tail = rec->tail;
        clip->pass = uint32_t(std::llround(double(rec->pass) * rate / dsp::model_rate));
        if (!reuse) {
            part.total = s * clip->frames;
            if (!part.total) { f.error = "empty print " + rec->file; return f; }
            if (job.bank->at[job.track % track_count][p].empty()) { // without notes: kept only if its plug-in played something
                constexpr float floor = 3.16e-5f; // -90 dB, as a frozen track's engine counts as quiet below
                bool heard = false;
                for (uint32_t n = 0; n < part.total && !heard; ++n) heard = std::fabs(part.left[n]) >= floor;
                if (!heard) { f.silent[p / 64] |= uint64_t(1) << (p % 64); continue; } // its source unmaps it
            }
            part.pins.assign((part.total - 1) / stream_chunk + 1, 0);
            part.frames.store(part.total);
            // Held: the first second, and two chunks from each bar line in the pass on.
            // A reused mapping already has these pins. Its old and new voices have separate pager windows.
            auto hold = [&](uint32_t from_float, uint32_t floats) {
                from_float -= from_float % stream_chunk;
                uint32_t to = uint32_t(std::min<uint64_t>(uint64_t(from_float) + floats, part.total));
                if (from_float >= to) return true;
                if (!pager || !pager->hold(part, from_float, to - from_float)) return false;
                uint32_t end = uint32_t(std::min<uint64_t>((uint64_t(to - 1) / stream_chunk + 1) * stream_chunk, part.total));
                source->held.push_back({from_float, end});
                return true;
            };
            bool held = hold(0, std::max<uint32_t>(s * rate, 2 * stream_chunk));
            for (uint32_t b = bar; held && b < ticks; b += bar) {
                uint64_t frame = uint64_t(clip->pass) * b / ticks;
                if (frame >= uint64_t(rate)) held = hold(uint32_t(std::min<uint64_t>(s * frame, part.total)), 2 * stream_chunk);
            }
            if (!held) { f.error = "cannot hold " + rec->file + " in memory"; return f; }
            cached = {*rec, uint64_t(st.st_dev), uint64_t(st.st_ino), uint64_t(st.st_size), offset,
                      st.st_mtim.tv_sec, st.st_mtim.tv_nsec, bar, ticks, source};
        }
        { // freeze plan F2c: its first pass in small for Stage, a few frames of each column read
            PrintPeaks peaks {};
            const uint32_t span = std::max<uint32_t>(1, std::min(clip->frames, clip->pass ? clip->pass : clip->frames));
            const float* data = part.left;
            for (unsigned col = 0; col < print_peak_columns; ++col) {
                uint32_t from = uint32_t(uint64_t(span) * col / print_peak_columns), to = uint32_t(uint64_t(span) * (col + 1) / print_peak_columns);
                uint32_t step = std::max<uint32_t>(1, (to - from) / 48);
                float most = 0;
                for (uint32_t f0 = from; f0 < to && f0 < clip->frames; f0 += step)
                    most = std::max({most, std::fabs(data[s * size_t(f0)]), std::fabs(data[s * size_t(f0) + 1])});
                peaks[col] = uint8_t(std::lround(std::clamp(most, 0.0f, 1.0f) * 255));
            }
            f.peaks.emplace_back(p, peaks);
        }
        pack->clips[p] = clip.get();
        pack->owned.push_back(std::move(clip));
    }
    // Set aside cursors before playback. Only sounding voices advance the pager through a tail.
    uint32_t shortest = UINT32_MAX;
    for (const auto& clip : pack->owned) if (clip->pass) shortest = std::min(shortest, clip->pass);
    for (const auto& clip : pack->owned) clip->prepare_playback(shortest, pager);
    f.pack = pack.release();
    return f;
}

// A hash of each sample's audio in `project` (shell/sample_sound.h), each file read once a job; 0 where there is none.
std::array<uint64_t, sample_slots> PrintEngine::sample_sounds(const Project& project) {
    std::array<uint64_t, sample_slots> out {};
    for (unsigned n = 0; n < sample_slots; ++n) {
        const auto& ref = project.samples[n];
        if (!ref.used() || ref.instrument()) continue;
        const auto [at, fresh] = sounds_read.try_emplace(ref.path, 0);
        if (fresh) at->second = sample_sound(at->first);
        out[n] = at->second;
    }
    return out;
}

// hdslaveOS: the prints of a job put in place together: first all they hold on the card itself, with one wait for it, then
// their names, and only then does anyone hear of them. So whenever the power goes, a project names whole prints, and what
// played before is there. Not all of it brought onto the card: none of them is a print, and what there was stays.
void PrintEngine::settle(const PrintJob& job, std::vector<Written>& written) {
    if (std::all_of(written.begin(), written.end(), [](const Written& w) { return w.part.empty(); })) return;
    const fs::path folder(prints_folder(job.project_path));
    bool leaving = false; // the app ends: no one takes them
    {
        std::lock_guard<std::mutex> held(lock);
        leaving = stopping;
    }
    const bool whole = !leaving && card_wait && card_wait->wait();
    card_wait.reset();
    bool named = whole;
    for (const auto& w : written) {
        std::error_code e;
        if (w.part.empty()) continue;
        if (named) fs::rename(w.part, folder / w.result.record.file, e);
        named &= !e;
    }
    named = named && reach_card(folder.string());
    for (auto& w : written) {
        std::error_code e;
        if (w.part.empty()) continue;
        auto& r = w.result;
        if (named) { r.made = true; r.bytes = uint64_t(fs::file_size(folder / r.record.file, e)); continue; }
        fs::remove(w.part, e);
        r.error = "could not write " + r.record.file;
        if (!w.stands) continue;
        r.record = *w.stands; // it stands as it is
        r.kept = std::move(r.error);
        r.error.clear();
    }
}

PrintEngine::Written PrintEngine::print_one(const PrintJob& job, unsigned pattern, std::array<const SampleData*, sample_slots>& samples) {
    Written w;
    PrintResult& r = w.result;
    r.project_path = job.project_path;
    r.record.track = uint8_t(job.track % track_count);
    r.record.pattern = uint8_t(pattern % pattern_count);
    r.record.tap = job.tap;
    r.record.tail = job.tail;
    r.record.full_tail = true;
    r.freeze = job.freeze;
    r.takes_over = job.takes_over;
    r.serial = job.serial;
    r.content = job.content;
    r.standing = has_clip(job.standing, pattern);
    r.record.sends = print_sends(job.project->tracks[job.track % track_count]); // a kit's pad sends ride along
    const unsigned t = r.record.track;
    auto t0 = Clock::now();
    auto project = std::make_unique<Project>(*job.project);
    auto bank = std::make_unique<PatternBank>(*job.bank);
    print_project(*project, *bank, t, pattern);
    const Track& track = project->tracks[t];
    if (!track.used() || track.engine == EngineKind::Midi) { r.error = "nothing to print on this track"; return w; }
    const float rate = dsp::sample_rate();
    r.record.rate = unsigned(std::lround(rate));
    r.record.hash = print_hash(*project, *bank, job.states, job.tap, job.tail, r.record.rate);
    const std::string folder = prints_folder(job.project_path);
    std::error_code e;
    const auto* known = job.known.find(t, pattern);
    // hdslaveOS: right, kept or neither, as model/print.h has it.
    uint64_t frames = 0, number = 0;
    const bool own = known && print_its_own(folder, *known, frames, number), again = has_clip(job.again, pattern);
    const bool plays = own && known->rate == r.record.rate && known->tap == job.tap; // (its tap is its freeze's, its tail its own)
    if (plays && r.standing) { // kept: it plays, and what its record says of it stays, whatever the clip is now
        r.record = *known;
        r.record.made = number;
        return w;
    }
    const bool same = known && known->hash == r.record.hash;
    if (known) r.record.file = known->file; // a new one's is found below
    // What its samples sound like is read from their files only where it is needed: the print there is was made with them
    // in another place (a save copied them into the project's folder), or a new one is made.
    auto sounds = [&] { return print_sound_hash(*project, *bank, job.states, job.tap, job.tail, r.record.rate, sample_sounds(*project)); };
    if (!same) r.record.sound = sounds();
    const bool stands = plays && print_stands(*known, r.record);
    const bool anew = stands && again && (end_outdated(*known, frames) || (!known->full_tail && plays_reversed(*project, *bank, t, pattern)));
    if (stands) {
        w.stands = std::make_unique<PrintRecord>(*known);
        w.stands->hash = r.record.hash; // proven just now
        w.stands->made = number;
    }
    // Made anew for what an older build left out alone, and it cannot be (its plug-in or a sample is gone, the card is full): it stands as it is.
    auto failed = [&] {
        r.seconds = since(t0);
        if (anew && !cancelled.load()) { r.record = *w.stands; r.kept = std::move(r.error); r.error.clear(); }
        return std::move(w);
    };
    if (stands && !anew) { r.record = *w.stands; return w; } // unchanged: never printed twice
    if (same) r.record.sound = known->sound ? known->sound : sounds(); // its file is gone

    if (!samples_in && library) { // its project was just opened: made now, the print could be without samples still to come
        while (project_loading.load() && !cancelled.load() && !left_project.load()) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        library->release_samples();
        samples = library->hold_samples();
        samples_in = !left_project.load(); // asked after: until then no slot holds another project's
        if (cancelled.load() || !samples_in) { r.error = "stopped"; return w; }
    }
    // Without one of its samples it would be made without that sound, and stay so once the sample is back.
    if (lacks_sample(*project, *bank, t, pattern, samples)) { r.error = "a sample is not loaded"; return failed(); }

    long rss0 = rss_kb();
    PrintHost opened = open_print_host(*project, *bank, track, samples, job.states, job.card_top, cancelled, job.tail == PrintTail::Ring);
    r.error = opened.error;
    auto& host = opened.host;
    auto& rack = opened.rack;
    const bool streams = opened.streams;
    auto& threads_before = opened.threads_before;
    auto& threads_idle = opened.threads_idle;
    r.host_mb = double(rss_kb() - rss0) / 1024.0;
    PrintAudio audio;
    double rendering = 0;
    if (r.error.empty()) {
        uint32_t ticks = played_pattern(bank->at[t][pattern], track.speed).length;
        auto r0 = Clock::now();
        uint64_t blocks = 0, total = 0;
        unsigned left = 0; // the job's patterns after this one
        {
            std::lock_guard<std::mutex> held(lock);
            left = shown.count > shown.through + 1u ? shown.count - shown.through - 1u : 0;
        }
        audio = render_print(*host, t, ticks, job.tap, job.tail, [&] {
            if (streams) {
                double ahead = double(blocks) * EngineHost::block / rate - since(r0);
                if (ahead > 0) std::this_thread::sleep_for(std::chrono::duration<double>(ahead));
            }
            if (blocks == 1) { // the first block placed the tempo: estimate Ring from the active plug-ins, or a second for a tail with no declaration
                uint64_t pass = host->tick_frame(std::max<uint32_t>(ticks, 1));
                total = pass * (job.tail == PrintTail::Loop ? 2 : 1);
                if (job.tail == PrintTail::Ring) {
                    const bool post = job.tap == PrintTap::PostFx;
                    const double most = print_ring_follows(host->print_tail_seconds(t, post, true)) ? print_ring_most_seconds : print_ring_limit_seconds;
                    double seconds = std::clamp(host->print_tail_seconds(t, post), 1.0, most);
                    total += uint64_t(std::ceil(seconds * rate));
                }
            }
            if (total && (blocks & 7) == 0) { // the sheet's progress, every eighth block
                double rendered = double(blocks) * EngineHost::block, wall = since(r0);
                double speed = wall > 0 ? rendered / rate / wall : 0;
                std::lock_guard<std::mutex> held(lock);
                shown.fraction = float(std::min(1.0, rendered / double(total)));
                shown.times_real = float(speed);
                shown.seconds_left = speed > 0 ? float((std::max(0.0, double(total) - rendered) + double(left) * double(total)) / rate / speed) : 0;
            }
            ++blocks;
            if (rack && (blocks & 63) == 1) idle_new_threads(threads_before, threads_idle); // workers started on the way
            return !cancelled.load();
        }, r.record.sends);
        rendering = since(r0);
        r.error = audio.error;
        if (r.error.empty() && host->streams().underruns()) r.error = "the card's reads came late";
    }
    if (streams) host->streams().stop();
    rack.reset(); // its plug-ins freed (the host renders no more)
    host.reset();
    if (!r.error.empty()) return failed();

    // At the device's rate, as it played (never converted); written beside, then put in place.
    const auto& left = audio.left;
    const auto& right = audio.right;
    r.record.frames = uint32_t(left.size());
    r.record.pass = model_frames_of(audio.pass, rate);
    std::filesystem::create_directories(folder, e);
    if (!card_wait) card_wait = std::make_unique<CardWait>(folder);
    // hdslaveOS: in a file of its own (model/print.h: Naming), as the project on the card plays the one it names until it is
    // saved with this one. In the same only for a frozen clip whose own is gone, or is there cut short.
    const auto cut_short = [&] { return known->made && !own && print_mark_number(wav_comment((fs::path(folder) / known->file).string())) == known->made; };
    if (!r.standing || !known || !print_file_named(known->file) || !(name_free(fs::path(folder) / known->file) || cut_short())) {
        unsigned take = 1;
        do r.record.file = print_file_name(t, pattern, take);
        while ((std::find(job.names.begin(), job.names.end(), r.record.file) != job.names.end() || !name_free(fs::path(folder) / r.record.file)) && ++take < most_takes);
        if (take >= most_takes) { r.error = "could not write " + r.record.file; return failed(); }
    }
    r.record.made = r.record.sound ? r.record.sound : r.record.hash;
    const std::string part = (fs::path(folder) / (r.record.file + ".part")).string();
    WavStream wav;
    wav.set_comment(print_mark(r.record.made));
    const unsigned channels = r.record.channels(); // the print's two, then a pair for each bus its pads send into
    bool written = wav.open(part, r.record.rate, 32, print_data_at, channels); // its frames on a page, for a freeze's mapping
    std::vector<float> interleaved(size_t(EngineHost::block) * channels);
    for (size_t at = 0; written && at < left.size(); at += EngineHost::block) {
        unsigned n = unsigned(std::min<size_t>(EngineHost::block, left.size() - at));
        for (unsigned f = 0; f < n; ++f) {
            float* frame = interleaved.data() + size_t(channels) * f;
            frame[0] = left[at + f]; frame[1] = right[at + f];
            unsigned pair = 2;
            for (unsigned b = 0; b < 4; ++b) {
                if (!((r.record.sends >> b) & 1)) continue;
                frame[pair] = audio.send_left[b][at + f]; frame[pair + 1] = audio.send_right[b][at + f];
                pair += 2;
            }
        }
        written = wav.add(interleaved.data(), n);
    }
    if (!wav.close() || !written) { fs::remove(part, e); r.error = "could not write " + r.record.file; return failed(); }
    w.part = part; // put in place with the job's others (settle())
    r.seconds = since(t0);
    r.times_real = rendering > 0 ? double(audio.rendered) / rate / rendering : 0;
    return w;
}

// ---- the auto sampler

// Where the auto sampler's notes are played and heard: a plug-in in a print host of its own, faster than real time,
// or an instrument outside over MIDI and an input, in real time (engine/external_notes.h).
struct NoteSource {
    using Heard = ExternalNotes::Heard;
    virtual ~NoteSource() = default;
    // Nothing playing, until what is left of the last note has died away (`quiet` seconds of silence, `most` at most).
    virtual void settle(float most, float quiet) = 0;
    virtual NoteAudio note(uint8_t key, uint8_t velocity, uint64_t hold, float most_tail, const Heard& heard) = 0;
    virtual std::vector<float> notes(std::vector<ProbeNote> notes, uint64_t frames) = 0;
    virtual std::string about() const { return {}; } // for `melodee-print status`
    virtual float silence() const { return 0.000316f; } // what counts as silent (-70 dB; an input's own noise and a little more)
    virtual std::string trouble() const { return {}; }  // what went wrong meanwhile, if anything
    virtual int trouble_key() const { return -1; }      // the key it is about (a clip), -1 none
};

namespace {
struct PluginNotes final : NoteSource {
    std::unique_ptr<Project> project;
    std::unique_ptr<PatternBank> bank;
    PrintHost opened;
    unsigned track = 0;
    PrintTap tap = PrintTap::PreFx;
    const std::atomic<bool>* cancelled = nullptr;
    std::vector<int32_t> out = std::vector<int32_t>(EngineHost::block * 2);
    void settle(float most, float quiet) override {
        auto& host = *opened.host;
        const float rate = dsp::sample_rate();
        unsigned still = 0;
        for (unsigned b = 0; b < unsigned(most * rate) / EngineHost::block && still < unsigned(quiet * rate); ++b) {
            host.render(out.data(), EngineHost::block, 1.0f);
            const ProjectPack* done = nullptr;
            while (host.take_done_pack(done)) delete done;
            const float* l = host.print_left();
            const float* r = host.print_right();
            bool loud = false;
            for (unsigned f = 0; f < EngineHost::block; ++f) loud |= std::fabs(l[f]) >= 0.000316f || std::fabs(r[f]) >= 0.000316f;
            still = loud ? 0 : still + EngineHost::block;
        }
    }
    NoteAudio note(uint8_t key, uint8_t velocity, uint64_t hold, float most_tail, const Heard& heard) override {
        auto& host = *opened.host;
        const float rate = dsp::sample_rate();
        unsigned blocks = 0;
        const auto r0 = Clock::now();
        return render_note(host, track, key, velocity, hold, tap, most_tail, [&] {
            bool go = !cancelled->load();
            if (blocks && heard) go = heard(host.print_left(), host.print_right(), EngineHost::block) && go; // the block rendered last
            if (opened.streams) { // an instrument streamed from the card: no faster than real time
                double ahead = double(blocks) * EngineHost::block / rate - since(r0);
                if (ahead > 0) std::this_thread::sleep_for(std::chrono::duration<double>(ahead));
            }
            ++blocks;
            if (opened.rack && (blocks & 63) == 1) idle_new_threads(opened.threads_before, opened.threads_idle);
            return go;
        });
    }
    std::vector<float> notes(std::vector<ProbeNote> notes, uint64_t frames) override {
        return render_notes(*opened.host, track, std::move(notes), frames, tap, [&] { return !cancelled->load(); });
    }
    std::string trouble() const override {
        return opened.streams && opened.host->streams().underruns() ? "the card's reads came late" : std::string();
    }
};

struct OutsideNotes final : NoteSource {
    struct Io final : ExternalIo {
        PrintEngine& engine;
        const RecallRing& ring;
        Io(PrintEngine& engine, const RecallRing& ring) : engine(engine), ring(ring) {}
        uint64_t now() override { return ring.written(); }
        void post(const Command& command, uint64_t at) override { engine.post(command, at); }
        void forget() override { engine.forget(); }
        bool copy(uint64_t from, uint32_t frames, float* left, float* right) override { return ring.copy(from, frames, left, right); }
        void wait(unsigned milliseconds) override { std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds)); }
    };
    Io io;
    ExternalNotes played;
    const std::atomic<bool>* cancelled;
    OutsideNotes(PrintEngine& engine, const RecallRing& ring, unsigned track, const std::atomic<bool>* cancelled)
        : io(engine, ring), played(io, track, dsp::sample_rate()), cancelled(cancelled) {}
    void settle(float, float) override { played.settle([&] { return !cancelled->load(); }); }
    NoteAudio note(uint8_t key, uint8_t velocity, uint64_t hold, float most_tail, const Heard& heard) override {
        return played.note(key, velocity, hold, most_tail, [&](const float* l, const float* r, unsigned n) {
            return (!heard || heard(l, r, n)) && !cancelled->load();
        });
    }
    std::vector<float> notes(std::vector<ProbeNote> notes, uint64_t frames) override {
        return played.notes(std::move(notes), frames, [&] { return !cancelled->load(); });
    }
    float silence() const override { return played.silence(); }
    std::string about() const override {
        char text[64];
        std::snprintf(text, sizeof(text), "silence=%.0fdB delay=%.1fms", 20.0 * std::log10(double(played.silence())),
                      1000.0 * played.latency() / double(dsp::sample_rate()));
        return text;
    }
    std::string trouble() const override {
        if (!played.clipped()) return {};
        const int key = played.clipped_key();
        return (key >= 0 ? note_name(key) : std::string("the input")) + " clips: turn the instrument down";
    }
    int trouble_key() const override { return played.clipped() ? played.clipped_key() : -1; }
};

// The job's notes: its plug-in track's plug-in opened in a print host, or (a MIDI track) the instrument outside,
// its input listened to and a note of `key` tried. `error` says why not.
std::unique_ptr<NoteSource> open_notes(PrintEngine& engine, const PrintJob& job, const std::array<const SampleData*, sample_slots>& samples,
                                       uint8_t key, const std::atomic<bool>& cancelled, std::string& error) {
    const unsigned t = job.track % track_count;
    if (job.external) {
        if (job.project->tracks[t].engine != EngineKind::Midi) { error = "not a MIDI track"; return nullptr; }
        if (!job.input) { error = "no input"; return nullptr; }
        auto made = std::make_unique<OutsideNotes>(engine, *job.input, t, &cancelled);
        error = made->played.open(key, [&] { return !cancelled.load(); });
        if (!error.empty()) return nullptr;
        return made;
    }
    auto made = std::make_unique<PluginNotes>();
    made->project = std::make_unique<Project>(*job.project);
    made->bank = std::make_unique<PatternBank>(*job.bank);
    print_project(*made->project, *made->bank, t, made->project->tracks[t].pattern % pattern_count);
    const Track& track = made->project->tracks[t];
    if (track.engine != EngineKind::Plugin) { error = "not a plug-in track"; return nullptr; }
    made->opened = open_print_host(*made->project, *made->bank, track, samples, job.states, job.card_top, cancelled);
    if (!made->opened.error.empty()) { error = made->opened.error; return nullptr; }
    made->track = t;
    made->tap = job.sampling.post_fx ? PrintTap::PostFx : PrintTap::PreFx;
    made->cancelled = &cancelled;
    made->opened.host->set_print_tap(t, made->tap == PrintTap::PostFx);
    return made;
}

// A sample's name for a key: flats, so no "#" (Melodee's paths keep "#" for a program's pad), C4 = MIDI 60 as Melodee names it.
std::string key_word(unsigned key) {
    static const char* names[] {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
    return std::string(names[key % 12]) + std::to_string(int(key / 12) - 1);
}
} // namespace

// The auto sampler's check (shell/auto_sample.h AutoFindings): a few notes on the track's plug-in, as it is set now,
// heard by engine/auto_probe.h. Its type from five keys (drums when their pitch does not follow them); a mono
// instrument from two keys pressed legato against the first alone, its glide from how the second's pitch moves, and
// from two keys apart whether it glides only legato; drums, the keys of the range that sound; the accent from one key
// at sixteen velocities; takes from three hits of it.
AutoProbeResult PrintEngine::probe_track(const PrintJob& job, const std::array<const SampleData*, sample_slots>& samples,
                                         std::unique_ptr<NoteSource>* keep) {
    AutoProbeResult r;
    r.project_path = job.project_path;
    r.track = job.track % track_count;
    const unsigned t = r.track;
    const auto& set = job.sampling;
    AutoFindings& found = r.found;
    auto show = [&](uint8_t step) {
        std::lock_guard<std::mutex> held(lock);
        shown.check_step = step;
        shown.found = found;
    };
    {
        std::lock_guard<std::mutex> held(lock);
        shown.autosample = true; shown.checking = true; shown.check_step = 0; shown.found = {};
        shown.opened = job.external; // an instrument outside has nothing to open
        doing = "track=" + std::to_string(t + 1) + " autosample-check";
    }
    const float rate = dsp::sample_rate();
    // Its test notes in the range, but never outside C2-C5, where a pitch reads clearly (a range at the top of the
    // keyboard is still a pitched instrument, not drums whose pitch could not be heard).
    const int low = set.low, high = std::max<int>(set.low, set.high);
    const uint8_t base = uint8_t(std::clamp(std::clamp(48, low, std::max(low, high - 12)), 36, 60));
    auto source = open_notes(*this, job, samples, base, cancelled, r.error);
    if (!source) return r;
    {
        std::lock_guard<std::mutex> held(lock);
        shown.opened = true;
    }
    // Before each go: silence, until what is left of the last has died away (a second at most).
    auto settle = [&] { source->settle(1.0f, 0.05f); };
    auto at = [&](double seconds) { return uint64_t(seconds * rate); };
    bool stopped = false;
    double played = 0, playing = 0; // seconds of notes and the time they took, for the sampling's time on the sheet
    auto play = [&](std::vector<ProbeNote> notes, double seconds) {
        if (stopped || cancelled.load()) { stopped = true; return std::vector<float> {}; }
        settle();
        const auto p0 = Clock::now();
        auto x = source->notes(std::move(notes), at(seconds));
        playing += since(p0);
        played += double(x.size()) / rate;
        if (x.empty()) stopped = true;
        return x;
    };
    auto hit = [&](uint8_t key, uint8_t velocity, double hold, double seconds) {
        return play({{0, true, key, velocity}, {at(hold), false, key, velocity}}, seconds);
    };
    auto stop = [&] { r.error = "stopped"; return r; };
    settle();

    // Type: five keys, their pitch read just past the attack.
    std::vector<uint8_t> keys;
    for (int k : {0, 1, 2, 5, 12}) keys.push_back(uint8_t(std::min(127, base + k)));
    std::vector<float> hz;
    for (uint8_t k : keys) {
        auto x = hit(k, 100, 0.3, 0.35);
        if (stopped) return stop();
        hz.push_back(probe_pitch(x, at(0.06), at(0.08), rate));
    }
    found.kind = probe_drums(keys, hz) ? AutoKind::Drums : AutoKind::Keys;
    show(1);
    uint8_t loud_key = base;
    if (found.kind == AutoKind::Drums) { // the keys of the range that sound, a short hit each
        found.scan_low = uint8_t(low); found.scan_high = uint8_t(high);
        found.hold = 2.0f; // a drum is cut where it falls silent, however long its key is held
        bool any = false;
        for (int k = low; k <= high; ++k) {
            auto x = hit(uint8_t(k), 100, 0.1, 0.15);
            if (stopped) return stop();
            float peak = 0;
            for (float v : x) peak = std::max(peak, std::fabs(v));
            if (peak < std::max(0.001f, 2.0f * source->silence())) continue;
            found.keys[unsigned(k) / 64] |= uint64_t(1) << (unsigned(k) % 64);
            if (!any || std::abs(k - int(base)) < std::abs(int(loud_key) - int(base))) loud_key = uint8_t(k);
            any = true;
        }
    } else {
        auto hz_of = [](int key) { return 440.0f * std::pow(2.0f, float(key - 69) / 12.0f); };
        auto fifth = [&](uint8_t a) { // `a` held, the fifth above pressed 0.4 s on, both let go at 1.2 s
            const uint8_t b = uint8_t(std::min(127, a + 7));
            return play({{0, true, a, 100}, {at(0.4), true, b, 100}, {at(1.2), false, a, 100}, {at(1.2), false, b, 100}}, 1.3);
        };
        // One sound, heard at key `a` (sounding `from_hz`) and the fifth above it: mono or poly, its glide, how it
        // holds and how it falls. `both_out`, `alone_out`: what it played, kept.
        auto check_zone = [&](uint8_t a, float from_hz, std::vector<float>* alone_out) {
            AutoZone z;
            const uint8_t b = uint8_t(std::min(127, a + 7));
            const float to_hz = from_hz * std::pow(2.0f, 7.0f / 12.0f);
            // Mono: the first key's pitch gone soon after a second is pressed legato, where alone it sounds on.
            auto both = fifth(a);
            // The first key alone, held 8 s: whether it sustains, whether it moves while held, how long it is heard.
            auto alone = play({{0, true, a, 100}, {at(8.0), false, a, 100}}, 8.1);
            if (stopped) return z;
            const ProbeGlide g = probe_glide(both, alone, at(0.4), from_hz, to_hz, rate);
            z.sustains = probe_sustains(alone, at(0.5), at(8.0), rate, 9.0f); // past its attack to the end of the 8 s: there still, or fading
            z.moves = z.sustains && sound_moves(alone, at(8.0), rate);
            // HOLD at Auto: a steady sound 2 s (a short loop is all it needs), one that moves 8 s (a long loop), one that
            // fades for as long as it is heard (so a key held long plays its whole fade).
            z.hold = z.moves ? 8.0f : z.sustains ? 2.0f : std::clamp(probe_fade_seconds(alone, rate) + 0.2f, 1.0f, 8.0f);
            { // How it falls let go early, while it is loud: the key held half a second, then up to 4 s of what follows.
                const double tail = std::clamp<double>(set.tail, 0.5, 4.0);
                auto let_go = play({{0, true, a, 100}, {at(0.5), false, a, 100}}, 0.5 + tail);
                if (stopped) return z;
                const size_t last = size_t(at(0.1));
                const float quiet = job.external ? 20.0f * std::log10(source->silence()) : -100.0f; // an input's own noise
                const bool cut = let_go.size() > last && probe_db(let_go, let_go.size() - last, last) > quiet + 15.0f; // still sounding at the end
                const ReleaseShape shape = release_shape(let_go, let_go, at(0.5), rate, cut, quiet);
                if (!shape.db.empty()) {
                    const ReleaseModel fall = fit_release({shape});
                    z.release = fall.fast;
                    z.release_slow = fall.two() ? fall.slow : 0;
                    z.release_share = fall.two() ? fall.share : 0;
                }
            }
            char held[64];
            std::snprintf(held, sizeof(held), " hold=%.1f/%.1f", probe_db(alone, at(0.25), at(0.225)), probe_db(alone, at(0.925), at(0.225)));
            r.heard += held;
            if (g.mono) {
                z.kind = AutoKind::Mono;
                z.glide = g.seconds;
                // Played legato, whether the second key starts the sound again or the first's note carries on: against
                // the second key alone.
                auto fresh = play({{0, true, b, 100}, {at(0.5), false, b, 100}}, 0.6);
                if (stopped) return z;
                const int again = probe_retriggers(both, alone, fresh, at(0.4), rate);
                z.tied = again != 1;
                r.heard += again < 0 ? " again=?" : again ? " again=1" : " again=0";
                if (g.seconds > 0) { // gliding also from a key let go: not legato
                    auto apart = play({{0, true, a, 100}, {at(0.3), false, a, 100}, {at(0.35), true, b, 100}, {at(0.8), false, b, 100}}, 0.9);
                    if (stopped) return z;
                    z.legato = !probe_slides_apart(apart, at(0.35), from_hz, to_hz, rate);
                }
            }
            if (alone_out) *alone_out = std::move(alone);
            return z;
        };
        std::vector<float> alone;
        const float base_hz = hz[0] > 0 ? hz[0] : hz_of(base);
        AutoZone lower = check_zone(base, base_hz, &alone), upper;
        if (stopped) return stop();

        // A split: two sounds side by side on the keyboard. The range's ends against the key just heard: an end that
        // is mono where that is poly (or the other way), or that sounds unlike it (probe_character()), is another
        // sound. Where it starts is found by halves, each key compared with the nearest key known on either side, and
        // holds only if the two keys it ends between are themselves unlike (one sound changing slowly along the
        // keyboard has no such step). One split is looked for.
        const ProbeCharacter here = probe_character(alone, base_hz, rate);
        const bool here_mono = lower.kind == AutoKind::Mono;
        struct End { int key = -1; ProbeCharacter sound; bool mono = false, other = false; float apart = 0; };
        auto end_at = [&](int key) {
            End e;
            e.key = key;
            auto two = fifth(uint8_t(key));
            auto one = hit(uint8_t(key), 100, 1.2, 1.25);
            if (stopped) return e;
            e.sound = probe_character(one, hz_of(key), rate);
            e.mono = probe_glide(two, one, at(0.4), hz_of(key), hz_of(key + 7), rate).mono;
            e.apart = probe_apart(e.sound, here);
            e.other = e.sound.level > -80.0f && (e.mono != here_mono || e.apart > 8.0f);
            return e;
        };
        End bottom, top;
        const int first = std::clamp(low, 24, 108), last = std::clamp(high, 24, 108);
        if (int(base) - first >= 8) bottom = end_at(first);
        if (stopped) return stop();
        if (last - 7 - int(base) >= 8) top = end_at(last - 7);
        if (stopped) return stop();
        const End* far = top.other && (!bottom.other || top.apart >= bottom.apart) ? &top : bottom.other ? &bottom : nullptr;
        uint8_t zone_key = 0; // where the other side was heard in full
        if (far) {
            const bool above = far == &top; // the other sound is above the key just heard
            int lo = above ? int(base) : far->key, hi = above ? far->key : int(base);
            ProbeCharacter under = above ? here : far->sound, over = above ? far->sound : here;
            const bool under_mono = above ? here_mono : far->mono, over_mono = above ? far->mono : here_mono;
            bool found_split = false;
            if (probe_apart(under, over) >= 6.0f) { // by their sound
                while (hi - lo > 1 && !stopped) {
                    const int mid = (lo + hi) / 2;
                    const ProbeCharacter c = probe_character(hit(uint8_t(mid), 100, 1.2, 1.25), hz_of(mid), rate);
                    if (probe_apart(c, under) <= probe_apart(c, over)) { lo = mid; under = c; } else { hi = mid; over = c; }
                }
                found_split = probe_apart(under, over) >= 6.0f;
            } else if (under_mono != over_mono) { // alike but for mono: a fifth cuts its lower key on the mono side only
                auto cuts = [&](int key) { // the fifth above `key` cuts it
                    auto two = fifth(uint8_t(key));
                    auto one = hit(uint8_t(key), 100, 1.2, 1.25);
                    return !stopped && probe_glide(two, one, at(0.4), hz_of(key), hz_of(key + 7), rate).mono;
                };
                if (under_mono) lo += 7; // the fifth above the lower key heard is still on its side
                while (hi - lo > 1 && !stopped) {
                    const int mid = (lo + hi) / 2;
                    // Mono below: `mid` is below when the fifth under it is cut by it. Mono above: above when its fifth cuts it.
                    const bool below = under_mono ? cuts(mid - 7) : !cuts(mid);
                    if (below) lo = mid; else hi = mid;
                }
                found_split = hi > lo;
            }
            if (stopped) return stop();
            if (found_split) {
                found.split = uint8_t(hi);
                // The other side in full, at a key of its own whose fifth is on its side too where there is room.
                if (above) zone_key = uint8_t(std::clamp(std::min((hi + last) / 2, 84), hi, std::max(hi, last - 7)));
                else zone_key = uint8_t(std::clamp(std::max((first + hi) / 2 - 4, 36), first, std::max(first, hi - 8)));
                r.heard += " | split=" + std::to_string(hi) + " other@" + std::to_string(zone_key);
                AutoZone other = check_zone(zone_key, hz_of(zone_key), nullptr);
                if (stopped) return stop();
                // How far its level follows velocity, from five velocities of that key.
                std::vector<uint8_t> its;
                std::vector<float> levels;
                for (int v : {16, 48, 80, 112, 127}) {
                    auto x = hit(zone_key, uint8_t(v), 0.25, 0.3);
                    if (stopped) return stop();
                    its.push_back(uint8_t(v));
                    levels.push_back(probe_db(x, at(0.01), at(0.15)));
                }
                other.velocity = probe_velocity(its, levels);
                if (above) upper = other; else { upper = lower; lower = other; }
            }
        }
        found.kind = lower.kind; found.glide = lower.glide; found.legato = lower.legato; found.tied = lower.tied;
        found.sustains = lower.sustains; found.moves = lower.moves; found.hold = lower.hold;
        found.release = lower.release; found.release_slow = lower.release_slow; found.release_share = lower.release_share;
        found.velocity = lower.velocity;
        found.upper = upper;
    }
    show(2);
    // Accent: one key at sixteen velocities, each one's level and brightness over its first 150 ms.
    std::vector<uint8_t> velocities;
    std::vector<float> db, bright;
    for (int v = 8; v <= 127; v = v == 120 ? 127 : v + 8) {
        auto x = hit(loud_key, uint8_t(v), 0.25, 0.3);
        if (stopped) return stop();
        velocities.push_back(uint8_t(v));
        db.push_back(probe_db(x, at(0.01), at(0.15)));
        bright.push_back(probe_brightness(x, at(0.01), at(0.15), rate));
    }
    found.accent = probe_accent(velocities, db, bright);
    // How far the level follows velocity, for the side of a split this key is on.
    if (found.kind != AutoKind::Drums) {
        std::vector<uint8_t> plain_v; // under an accent: the accent's jump is the top layer's, not the level following velocity
        std::vector<float> plain_db;
        for (size_t i = 0; i < velocities.size(); ++i)
            if (!found.accent || velocities[i] < found.accent) { plain_v.push_back(velocities[i]); plain_db.push_back(db[i]); }
        (found.split && loud_key >= found.split ? found.upper.velocity : found.velocity) = probe_velocity(plain_v, plain_db);
    }
    // A sound whose level does not follow velocity: these were sixteen hits of the same note, and tell as the five
    // below do whether it differs from hit to hit.
    bool sweep_varies = false;
    if (found.kind != AutoKind::Drums && !found.accent && (found.split && loud_key >= found.split ? found.upper.velocity : found.velocity) == 0 && !db.empty())
        sweep_varies = *std::max_element(db.begin(), db.end()) - *std::min_element(db.begin(), db.end()) > 1.5f;
    if (found.accent) { // narrowed down between the two velocities heard either side of it
        const size_t i = size_t(std::find(velocities.begin(), velocities.end(), found.accent) - velocities.begin());
        int below = velocities[i - 1], above = found.accent;
        const float low_db = db[i - 1], high_db = db[i], low_b = bright[i - 1], high_b = bright[i];
        while (above - below > 1) {
            const int mid = (below + above) / 2;
            auto x = hit(loud_key, uint8_t(mid), 0.25, 0.3);
            if (stopped) return stop();
            const float d = probe_db(x, at(0.01), at(0.15)), b = probe_brightness(x, at(0.01), at(0.15), rate);
            auto apart = [](float d1, float b1, float d2, float b2) {
                return std::fabs(d1 - d2) + (b1 > 0 && b2 > 0 ? 6.0f * std::fabs(std::log2(b1 / b2)) : 0.0f);
            };
            if (apart(d, b, high_db, high_b) < apart(d, b, low_db, low_b)) above = mid; else below = mid;
        }
        found.accent = uint8_t(above);
    }
    for (size_t i = 0; i < velocities.size(); ++i) {
        char one[48];
        std::snprintf(one, sizeof(one), "%s%d:%.1f/%.0f", i ? "," : " levels=", velocities[i], db[i], bright[i]);
        r.heard += one;
    }
    show(3);
    // Takes: five hits of the key, when one velocity layer is all there is to take.
    if (!found.accent) {
        std::vector<std::vector<float>> hits;
        for (int n = 0; n < 5; ++n) {
            hits.push_back(hit(loud_key, 80, 0.3, 0.35)); // under an accent, where one is (it may carry from hit to hit)
            if (stopped) return stop();
        }
        if (probe_varies(hits, rate) || sweep_varies) found.takes = 3;
        for (size_t h = 0; h < hits.size(); ++h) {
            char one[48];
            std::snprintf(one, sizeof(one), "%s%.1f/%.0f", h ? "," : " hits=", probe_db(hits[h], at(0.01), at(0.15)), probe_brightness(hits[h], 0, at(0.1), rate));
            r.heard += one;
        }
    }
    if (auto why = source->trouble(); !why.empty()) { r.error = why; r.key = source->trouble_key(); return r; } // an input that clips: nothing good can be sampled
    found.speed = playing > 0 ? float(played / playing) : 1.0f;
    // Velocity layers from the sixteen hits: where the tone changes (an accent starts a layer), for 1 to 8 layers,
    // and at Auto as many as the tone needs. One where the hits differ from hit to hit: takes then (an MPC plays a
    // keygroup's layers in turn or by velocity, not both). Drums: the accent's two, else one, as their Velocity is
    // not heard (engine/auto_probe.h probe_layers()).
    {
        const bool drum_kit = found.kind == AutoKind::Drums;
        const float amount = drum_kit ? 0.0f : found.split && loud_key >= found.split ? found.upper.velocity : found.velocity;
        found.sweep_count = uint8_t(std::min(velocities.size(), found.sweep_velocity.size()));
        for (size_t i = 0; i < found.sweep_count; ++i) { found.sweep_velocity[i] = velocities[i]; found.sweep_bright[i] = bright[i]; }
        for (unsigned k = 1; k <= found.layer_tops.size(); ++k) {
            const auto tops = probe_layers(velocities, db, bright, amount, found.accent, k);
            for (size_t l = 0; l < tops.size() && l < found.layer_tops[k - 1].size(); ++l) found.layer_tops[k - 1][l] = tops[l];
        }
        const size_t heard_layers = probe_layers(velocities, db, bright, amount, found.accent, 0).size();
        found.layers = uint8_t(found.takes > 1 ? 1 : drum_kit ? (found.accent ? 2 : 1) : std::clamp<size_t>(heard_layers, 1, 8));
    }
    {
        char text[200];
        std::snprintf(text, sizeof(text), " | velocity=%.2f speed=%.1f layers=%u", double(found.velocity), double(found.speed), unsigned(found.layers));
        r.heard += text;
        for (unsigned l = 0; l < found.layers; ++l) {
            std::snprintf(text, sizeof(text), "%s%u", l ? "," : " tops=", unsigned(found.layer_tops[found.layers - 1][l]));
            r.heard += text;
        }
        if (found.split) {
            const auto& u = found.upper;
            std::snprintf(text, sizeof(text), " from %s: kind=%s glide_ms=%d legato=%d tied=%d sustains=%d moves=%d hold_s=%.1f release_ms=%d velocity=%.2f",
                          key_word(found.split).c_str(), u.kind == AutoKind::Mono ? "mono" : "keys", int(std::lround(u.glide * 1000)), u.legato, u.tied,
                          u.sustains, u.moves, double(u.hold), int(std::lround(u.release * 1000)), double(u.velocity));
            r.heard += text;
        }
    }
    found.heard = true;
    show(4);
    if (keep) *keep = std::move(source);
    return r;
}

// ---- flatten

// Kit pad `job.pad` of `job.track` hit once in a print host of its own (engine/pad_flatten.h, render_pad()) and
// written to `job.flatten_path`: 24-bit, or 32-bit float where it goes past full scale (a pad louder than 0 dB, or its
// centring's 3 dB), at the device's rate. A pad streamed from the card plays no faster than real time, as a print's
// instrument does.
FlattenResult PrintEngine::flatten_one(const PrintJob& job, const std::array<const SampleData*, sample_slots>& samples) {
    FlattenResult r;
    r.project_path = job.project_path;
    r.track = uint8_t(job.track % track_count);
    r.pad = uint8_t(job.pad % sampler_pads);
    r.path = job.flatten_path;
    const auto t0 = Clock::now();
    const unsigned t = r.track, k = r.pad;
    {
        std::lock_guard<std::mutex> held(lock);
        doing = "track=" + std::to_string(t + 1) + " flatten pad=" + std::to_string(k + 1);
    }
    auto project = std::make_unique<Project>(*job.project);
    auto bank = std::make_unique<PatternBank>(*job.bank);
    const PadSound sound = project->tracks[t].pads[k];
    const auto& ref = project->samples[sound.sample % sample_slots];
    const bool stock = job.stock_tail >= 0; // the stock app's Resample Pad: its volume, pan and Knob FX in it, the tail asked
    flatten_project(*project, *bank, t, k, stock);
    PrintHost opened = open_print_host(*project, *bank, project->tracks[t], samples, job.states, job.card_top, cancelled);
    if (!opened.error.empty()) { r.error = opened.error; return r; }
    bool streamed = false; // a long sample read from the card: its pager runs too
    for (unsigned n = 0; n < pad_layers; ++n) {
        const PadLayer layer = sound.layer(n);
        if (layer.used() && samples[layer.sample % sample_slots] && samples[layer.sample % sample_slots]->stream) streamed = true;
    }
    if (streamed && !opened.streams) { opened.streams = true; opened.host->streams().start(); }
    const float rate = dsp::sample_rate();
    const uint64_t cloud_hold = uint64_t(double(region_frames(sound, ref.frames)) * rate / dsp::model_rate);
    const uint64_t most = uint64_t(double(flatten_most_frames) * rate / dsp::model_rate);
    unsigned blocks = 0;
    const auto r0 = Clock::now();
    PadAudio made = render_pad(*opened.host, t, k, project->tracks[t].pads[k], cloud_hold, most, flatten_most_tail, [&] {
        if (opened.streams) { // no faster than real time, so the pager's reads keep up
            const double ahead = double(blocks) * EngineHost::block / rate - since(r0);
            if (ahead > 0) std::this_thread::sleep_for(std::chrono::duration<double>(ahead));
        }
        ++blocks;
        if (opened.rack && (blocks & 63) == 1) idle_new_threads(opened.threads_before, opened.threads_idle);
        return !cancelled.load();
    }, stock ? 1.0f : flatten_gain, stock ? int64_t(std::llround(double(job.stock_tail) * rate)) : -1);
    if (!made.error.empty()) { r.error = made.error; return r; }
    if (opened.streams && opened.host->streams().underruns()) { r.error = "the card's reads came late"; return r; }
    // The stock app's: Knob FX over it, tail and all, while the pad plays through it (Knob FX on, the pad picked).
    const auto& knob = job.project->knob_fx;
    if (stock && knob.active() && knob.pad_on(t, k) && EffectKind(knob.kind) != EffectKind::None) {
        DelayPool pool(1);
        Effect fx;
        fx.set_kind(EffectKind(knob.kind), pool);
        fx.set_params(knob.params);
        fx.finish_clearing();
        for (size_t at = 0; at < made.left.size(); at += EngineHost::block) {
            const unsigned n = unsigned(std::min<size_t>(EngineHost::block, made.left.size() - at));
            fx.process(made.left.data() + at, made.right.data() + at, n);
        }
    }
    float peak = 0;
    for (size_t f = 0; f < made.left.size(); ++f) peak = std::max({peak, std::fabs(made.left[f]), std::fabs(made.right[f])});
    if (peak < 0.000316f) { r.error = "silent"; return r; }
    std::error_code e;
    std::filesystem::create_directories(fs::path(job.flatten_path).parent_path(), e);
    WavStream wav;
    bool written = wav.open(job.flatten_path, unsigned(std::lround(rate)), peak > 1.0f ? 32 : 24, 0, 2);
    std::vector<float> interleaved(2 * EngineHost::block);
    for (size_t at = 0; written && at < made.left.size(); at += EngineHost::block) {
        const unsigned n = unsigned(std::min<size_t>(EngineHost::block, made.left.size() - at));
        for (unsigned f = 0; f < n; ++f) { interleaved[2 * f] = made.left[at + f]; interleaved[2 * f + 1] = made.right[at + f]; }
        written = wav.add(interleaved.data(), n);
    }
    written = wav.close() && written;
    if (!written) { fs::remove(job.flatten_path, e); r.error = "cannot write " + fs::path(job.flatten_path).filename().string(); return r; }
    if (stock) fs::permissions(job.flatten_path, fs::perms(0644), e); // as the stock app leaves its samples
    r.loop = made.loop_at >= 0;
    r.loop_start = r.loop ? model_frames_of(uint64_t(made.loop_at), rate) : 0;
    r.frames = model_frames_of(made.left.size(), rate);
    r.seconds = since(t0);
    return r;
}

// The stock app's Normalize (shell/flatten_jobs.cpp): the file read whole, the region's loudest brought to 0 dB and
// the rest left as it was, written as 32-bit float with the file's channels and rate. Its Extract (PrintJob::extract):
// the region's frames alone, as they are, so.
FlattenResult PrintEngine::normalize_one(const PrintJob& job) {
    FlattenResult r;
    r.project_path = job.project_path;
    r.track = uint8_t(job.track % track_count);
    r.pad = uint8_t(job.pad % sampler_pads);
    r.path = job.flatten_path;
    r.normalize = true;
    r.extract = job.extract;
    const auto t0 = Clock::now();
    {
        std::lock_guard<std::mutex> held(lock);
        doing = "track=" + std::to_string(r.track + 1) + (job.extract ? " extract pad=" : " normalize pad=") + std::to_string(r.pad + 1);
    }
    WavReader reader;
    if (const std::string error = reader.open(job.normalize_from, 6 * 3600); !error.empty()) { r.error = error; return r; }
    const uint32_t frames = reader.frames();
    const unsigned channels = std::clamp(reader.layout().channels, 1u, 2u);
    std::vector<float> left(frames), right(frames);
    if (reader.read(left.data(), right.data(), frames) != frames) { r.error = "cannot read " + fs::path(job.normalize_from).filename().string(); return r; }
    const double scale = double(reader.rate()) / dsp::model_rate; // the region's 44.1 kHz frames in the file's
    const uint32_t from = std::min<uint32_t>(frames, uint32_t(std::llround(job.normalize_start * scale)));
    uint32_t to = job.normalize_end ? std::min<uint32_t>(frames, uint32_t(std::llround(job.normalize_end * scale)) + 1) : frames;
    to = std::max(to, from);
    if (!job.extract) { // Extract: the frames as they are
        float peak = 0;
        for (uint32_t f = from; f < to; ++f) peak = std::max({peak, std::fabs(left[f]), channels > 1 ? std::fabs(right[f]) : 0.0f});
        if (peak < 1e-5f) { r.error = "silent"; return r; }
        const float gain = 1.0f / peak;
        for (uint32_t f = from; f < to; ++f) { left[f] *= gain; right[f] *= gain; }
    }
    const uint32_t first = job.extract ? from : 0, last = job.extract ? to : frames;
    if (last <= first) { r.error = "empty"; return r; }
    std::error_code e;
    std::filesystem::create_directories(fs::path(job.flatten_path).parent_path(), e);
    WavStream wav;
    bool written = wav.open(job.flatten_path, reader.rate(), 32, 0, channels);
    std::vector<float> interleaved(2 * EngineHost::block);
    for (uint32_t at = first; written && at < last; at += EngineHost::block) {
        const unsigned n = std::min<unsigned>(EngineHost::block, last - at);
        for (unsigned f = 0; f < n; ++f) {
            if (channels > 1) { interleaved[2 * f] = left[at + f]; interleaved[2 * f + 1] = right[at + f]; }
            else interleaved[f] = left[at + f];
        }
        written = wav.add(interleaved.data(), n);
    }
    written = wav.close() && written;
    if (!written) { fs::remove(job.flatten_path, e); r.error = "cannot write " + fs::path(job.flatten_path).filename().string(); return r; }
    fs::permissions(job.flatten_path, fs::perms(0644), e); // as the stock app leaves its samples
    r.frames = uint32_t(std::llround((last - first) / scale));
    r.seconds = since(t0);
    return r;
}

AutoSampleResult PrintEngine::sample_track(const PrintJob& job, const std::array<const SampleData*, sample_slots>& samples,
                                           std::unique_ptr<NoteSource> heard_by) {
    AutoSampleResult r;
    r.project_path = job.project_path;
    r.track = job.track % track_count;
    r.name = job.sample_name;
    r.post_fx = job.sampling.post_fx;
    auto t0 = Clock::now();
    const unsigned t = r.track;
    const auto& set = job.sampling;
    const auto roots = set.roots();
    const unsigned layers = set.layer_count(), takes = set.take_count();
    const bool drums = set.found.kind == AutoKind::Drums;
    // Keygroups/<name>/: the program and its WAV files in "<name>_[TrackData]", where MPC 3 looks for the samples of
    // "<name>.xty", its track file written beside that folder (an .xpm finds its samples beside itself, so one copy
    // of the files serves both).
    const fs::path folder(job.sample_folder), parts = folder / ".parts", files = folder / (job.sample_name + "_[TrackData]");
    std::error_code e;
    auto fail = [&](std::string why) { // nothing half made is left on the card
        fs::remove_all(folder, e);
        fs::remove(folder.parent_path(), e); // Keygroups/ too, when it is left empty
        r.error = std::move(why);
        r.program.clear();
        r.seconds = since(t0);
        return r;
    };
    if (roots.empty() || roots.size() > 128) { r.error = "no keys to sample"; return r; }
    {
        std::lock_guard<std::mutex> held(lock);
        shown.count = uint16_t(roots.size() * layers * takes);
        shown.autosample = true;
        doing = "track=" + std::to_string(t + 1) + " autosample";
    }
    const float rate = dsp::sample_rate();
    const unsigned whole_rate = unsigned(std::lround(rate));
    { // the card: room for every note at its longest, as 24-bit WAVs and the 32-bit float parts they are made from
        const double most = double(roots.size()) * layers * takes * (std::max(0.05f, set.hold_most()) + set.tail + 0.01) * rate;
        const uint64_t need = uint64_t(most * (6 + 8)) + (8u << 20);
        fs::path probe = folder.parent_path();
        while (!probe.empty() && !fs::exists(probe, e)) probe = probe.parent_path();
        auto room = fs::space(probe.empty() ? fs::path("/") : probe, e);
        if (!e && room.available < need)
            return fail("card full: " + std::to_string(need >> 20) + " MB needed, " + std::to_string(room.available >> 20) + " MB free");
    }
    // An instrument outside goes on with the check's notes: their silence was heard before the check played anything.
    // Opened again here, it would be heard while the check's last notes still ring (a delay's repeats, a slow fade)
    // and called not quiet.
    std::string why_not;
    auto source = heard_by ? std::move(heard_by) : open_notes(*this, job, samples, roots[roots.size() / 2], cancelled, why_not);
    if (!source) return fail(why_not);
    fs::create_directories(parts, e);
    if (!e) fs::create_directories(files, e);
    if (e) return fail("cannot make " + folder.filename().string());

    const float silent = source->silence();
    // Between notes: silence until what is left of the last (a delay's repeats too, at Post FX) has died away, 4 s at most.
    auto settle = [&] { source->settle(4.0f, 0.1f); };
    settle();

    XpmProgram program;
    program.name = job.sample_name;
    program.volume_db = 20.0 * std::log10(std::sqrt(2.0)); // the pan law's 3 dB back: as loud as the plug-in (xpm_write.h)
    const uint8_t split = drums ? 0 : set.found.split; // the first key of a split's upper side, 0 none
    { // As the check heard it: one note at a time, sliding as the plug-in does; with a split, on its mono side's keys.
        const AutoZone under = set.found.zone(0), over = set.found.zone(split);
        const bool under_mono = !drums && under.kind == AutoKind::Mono, over_mono = split && over.kind == AutoKind::Mono;
        if (under_mono || over_mono) {
            const AutoZone& z = under_mono ? under : over;
            program.mono = true;
            program.legato = z.legato;
            program.tied = z.tied;
            program.glide = z.glide;
            if (split && !over_mono) program.mono_high = uint8_t(split - 1);
            if (split && !under_mono) program.mono_low = split;
        }
    }
    std::vector<ReleaseShape> falls; // each note's fall once its key was let go (engine/release_fit.h)
    std::vector<uint8_t> fall_keys;  // and the key it was
    float peak_all = 0;
    uint64_t rendered = 0;
    double rendering = 0;
    for (size_t k = 0; k < roots.size(); ++k) {
        XpmKeygroup group;
        const AutoZone zone = set.found.zone(roots[k]); // its side of a split
        // Held as long as its side needs, its level following velocity as its side's did.
        const uint64_t hold = uint64_t(std::max(0.05f, set.hold_seconds(roots[k])) * rate);
        if (set.found.heard && !drums) group.velocity = zone.velocity;
        group.cycle = takes > 1;
        group.one_shot = drums; // a drum plays out whole however short the tap
        for (unsigned v = 0; v < layers * takes; ++v) {
            const unsigned take = v % takes, layer_index = v / takes;
            const uint8_t velocity = set.velocity(layer_index);
            // The note's level for the screen: the hold on 60% of the bars at first, the release after it.
            constexpr unsigned bars = PrintProgress::wave_bars;
            std::vector<float> wave;
            wave.reserve(bars);
            uint64_t per = std::max<uint64_t>(1, (hold + bars * 6 / 10 - 1) / (bars * 6 / 10)), into = 0;
            float loudest = 0;
            auto show_wave = [&] {
                std::lock_guard<std::mutex> held(lock);
                for (size_t b = 0; b < wave.size(); ++b) {
                    const float db = wave[b] > 0 ? 20.0f * std::log10(wave[b]) : -36.0f;
                    shown.wave[b] = uint8_t(std::lround(std::clamp((db + 36.0f) / 36.0f, 0.0f, 1.0f) * 255));
                }
                shown.wave_count = uint8_t(wave.size());
                shown.wave_hold = uint8_t(std::min<uint64_t>(255, hold / per));
            };
            {
                std::lock_guard<std::mutex> held(lock);
                shown.pattern = int16_t(roots[k]);
                shown.fraction = 0;
                shown.velocity = velocity;
                shown.wave_count = 0;
            }
            auto r0 = Clock::now();
            uint64_t heard = 0, shown_at = 0;
            NoteAudio audio = source->note(roots[k], velocity, hold, set.tail, [&](const float* l, const float* rr, unsigned n) {
                for (unsigned f = 0; f < n; ++f) { // each stretch as it is played, into its bars
                    loudest = std::max({loudest, std::fabs(l[f]), std::fabs(rr[f])});
                    if (++into < per) continue;
                    wave.push_back(loudest); into = 0; loudest = 0;
                    if (wave.size() >= bars) { // a long release: each bar twice the time
                        for (size_t b = 0; b < bars / 2; ++b) wave[b] = std::max(wave[2 * b], wave[2 * b + 1]);
                        wave.resize(bars / 2);
                        per *= 2;
                    }
                }
                heard += n;
                if (heard - shown_at >= uint64_t(0.02f * rate)) { // the screen's, every 20 ms of it
                    shown_at = heard;
                    show_wave();
                    std::lock_guard<std::mutex> held(lock);
                    shown.fraction = std::min(0.95f, float(double(heard) / (double(hold) + 0.5 * rate)));
                }
                return !cancelled.load();
            });
            show_wave();
            rendering += since(r0);
            rendered += audio.left.size();
            if (!audio.error.empty()) return fail(audio.error == "stopped" ? "stopped" : audio.error);
            if (drums) trim_silence(audio, rate, silent); // a one shot: no silence kept for the time the key was held
            if (remove_dc(audio.left, audio.right, audio.held, rate)) ++r.centred;
            settle();
            if (auto why = source->trouble(); !why.empty()) { r.key = source->trouble_key(); return fail(why); }
            float peak = 0;
            for (size_t f = 0; f < audio.left.size(); ++f) peak = std::max({peak, std::fabs(audio.left[f]), std::fabs(audio.right[f])});
            {
                std::lock_guard<std::mutex> held(lock);
                ++shown.through;
                const double wall = since(t0);
                shown.times_real = rendering > 0 ? float(double(rendered) / rate / rendering) : 0;
                shown.seconds_left = float(wall / shown.through * (shown.count - shown.through));
                if (v + 1 == layers * takes) shown.done[roots[k] / 64 % shown.done.size()] |= uint64_t(1) << (roots[k] % 64);
            }
            if (peak < silent) continue; // silent here (a plug-in with a narrower range): the next keygroup's reaches
            // How it falls once its key is let go, against its level then: the program's release is fitted to these.
            if (!drums) {
                falls.push_back(release_shape(audio.left, audio.right, audio.held, rate,
                                              audio.release + uint64_t(0.02f * rate) >= uint64_t(std::max(0.0f, set.tail) * rate),
                                              job.external ? 20.0f * std::log10(silent) : -100.0f)); // an input's noise
                fall_keys.push_back(roots[k]);
            }
            XpmLayer layer;
            layer.sample = job.sample_name + "-" + key_word(roots[k]) + "-V" + std::to_string(velocity)
                         + (takes > 1 ? "-T" + std::to_string(take + 1) : std::string());
            layer.root = roots[k];
            layer.low_velocity = uint8_t(takes > 1 || layer_index == 0 ? 0 : set.velocity(layer_index - 1) + 1);
            layer.high_velocity = takes > 1 ? 127 : velocity;
            // A velocity layer is recorded at its loudest velocity: the keygroup's Velocity would take it down again
            // there, so it is raised by as much, and a softer press within the layer falls from that as the plug-in's.
            if (takes == 1 && group.velocity > 0)
                layer.gain = std::min(16.0, 1.0 / std::max(1e-3, 1.0 - group.velocity * (1.0 - velocity / 127.0)));
            if (set.looping(roots[k])) {
                LoopPoints loop = find_loop(audio.left, audio.right, audio.held, rate, true); // it sustains: a loop however unlike its ends
                if (loop.found()) {
                    layer.loop_start = loop.start; layer.loop_end = loop.end; ++r.loops;
                    // A looped note never plays past its loop (the keygroup's release fades the loop itself): what
                    // was recorded after it is left out of the file.
                    const size_t keep = std::min(audio.left.size(), size_t(loop.end) + 256);
                    audio.left.resize(keep); audio.right.resize(keep);
                }
            }
            // The program's gain is set by the loudest sample as written (after a loop's levelling).
            for (size_t f = 0; f < audio.left.size(); ++f) peak_all = std::max({peak_all, std::fabs(audio.left[f]), std::fabs(audio.right[f])});
            layer.frames = uint32_t(audio.left.size());
            // Kept as 32-bit float until the program's gain is known.
            std::ofstream part(parts / (layer.sample + ".f32"), std::ios::binary | std::ios::trunc);
            std::vector<float> interleaved(audio.left.size() * 2);
            for (size_t f = 0; f < audio.left.size(); ++f) { interleaved[2 * f] = audio.left[f]; interleaved[2 * f + 1] = audio.right[f]; }
            part.write(reinterpret_cast<const char*>(interleaved.data()), std::streamsize(interleaved.size() * sizeof(float)));
            if (!part) return fail("cannot write " + layer.sample);
            group.layers.push_back(layer);
            ++r.samples;
        }
        if (!group.layers.empty()) program.keygroups.push_back(std::move(group));
    }
    if (program.keygroups.empty()) return fail("the plug-in made no sound");
    // The keygroups that are left cover every key: each reaches halfway to the next (drums: its own key only, a sound
    // not stretched over its neighbours). A silent layer leaves its velocities to the layer above (the loudest reaches
    // 127); takes each reach every velocity.
    for (size_t k = 0; k < program.keygroups.size(); ++k) {
        auto& g = program.keygroups[k];
        const int root = g.layers.front().root;
        if (drums) g.low = g.high = uint8_t(root);
        else {
            g.low = uint8_t(k == 0 ? 0 : (program.keygroups[k - 1].layers.front().root + root) / 2 + 1);
            g.high = uint8_t(k + 1 == program.keygroups.size() ? 127 : (root + program.keygroups[k + 1].layers.front().root) / 2);
            // A split's sides keep to their own keys: the last below it reaches up to it, the first above down to it.
            if (split && root < split) g.high = uint8_t(std::min<int>(g.high, split - 1));
            if (split && root >= split) g.low = uint8_t(std::max<int>(g.low, split));
            if (split && root < split && (k + 1 == program.keygroups.size() || program.keygroups[k + 1].layers.front().root >= split)) g.high = uint8_t(split - 1);
            if (split && root >= split && (k == 0 || program.keygroups[k - 1].layers.front().root < split)) g.low = split;
        }
        if (g.cycle) continue;
        for (size_t l = 0; l < g.layers.size(); ++l) g.layers[l].low_velocity = uint8_t(l == 0 ? 0 : g.layers[l - 1].high_velocity + 1);
        g.layers.back().high_velocity = 127;
    }
    // Let go, a key falls as the plug-in's did (engine/release_fit.h): the keygroups' release, fitted to how the notes
    // fell against their level as their keys were let go. Two stages (a fast drop, then echoes or a reverb ringing
    // on): each keygroup twice over the same keys and layers, one with the fast release and most of the level, one
    // with the slow release and the rest, while there is room for both (128 keygroups). Notes that faded while held
    // and fall no faster let go (a pluck that rings on whatever the key does) play out whole, as one shots.
    const size_t played = program.keygroups.size();
    for (unsigned side = 0; !drums && side < (split ? 2u : 1u); ++side) { // a split: each side falls its own way
        const AutoZone zone = set.found.zone(side ? split : 0);
        auto on_side = [&](unsigned key) { return !split || (key >= split) == (side == 1); };
        std::vector<ReleaseShape> its;
        for (size_t n = 0; n < falls.size(); ++n) if (on_side(fall_keys[n])) its.push_back(falls[n]);
        size_t keygroups = 0;
        for (size_t k = 0; k < played; ++k) keygroups += on_side(program.keygroups[k].layers.front().root);
        if (!keygroups) continue;
        std::string note;
        ReleaseModel fall = fit_release(its, &note);
        size_t told = 0, fading = 0;
        for (const auto& f : its) { told += !f.db.empty(); fading += f.fading; }
        if (!told && zone.release > 0) { // held until they had died away: as the check heard it let go early
            fall.fast = zone.release; fall.slow = zone.release_slow; fall.share = zone.release_share;
        }
        const bool looping = set.looping(side ? split : 0);
        const bool whole = !looping && fading * 2 > its.size() && fall.db(1.0f) > -3.0f; // played out whole, as one shots
        const bool twice = !whole && fall.two() && program.keygroups.size() + keygroups <= 128;
        if (!whole && fall.two() && !twice) { // no room for two: one stage, the slow one's time when it holds most of the level
            fall.fast = fall.share >= 0.5f ? fall.slow : fall.fast;
            fall.slow = fall.share = 0;
        }
        for (size_t k = 0; k < played; ++k) {
            if (!on_side(program.keygroups[k].layers.front().root)) continue;
            if (whole) { program.keygroups[k].one_shot = true; continue; }
            if (side) program.keygroups[k].release = fall.fast; // the lower side's (or the only one's) is the program's
            if (!twice) continue;
            XpmKeygroup ringing = program.keygroups[k];
            ringing.gain = fall.share;
            ringing.release = fall.slow;
            program.keygroups[k].gain = 1.0 - fall.share;
            program.keygroups.push_back(std::move(ringing));
        }
        if (!side) {
            r.release_note = note;
            if (job.external) r.release_note += " " + source->about(); // the input's silence and the instrument's delay
            program.release = fall.fast;
            r.release = fall.fast; r.release_slow = fall.two() ? fall.slow : 0; r.release_share = fall.two() ? fall.share : 0;
        } else {
            char text[96];
            std::snprintf(text, sizeof(text), " | from %s: release_ms=%d", key_word(split).c_str(), int(std::lround(fall.fast * 1000)));
            r.release_note += text;
            if (fall.two()) {
                std::snprintf(text, sizeof(text), "+%d@%.0fdB", int(std::lround(fall.slow * 1000)), 20.0 * std::log10(double(fall.share)));
                r.release_note += text;
            }
            r.release_note += " " + note;
        }
    }
    // One gain for every sample: the loudest at -1 dB (24 dB more at most), so the layers keep the balance played.
    const float gain = set.normalize && peak_all > 0 ? std::min(0.891251f / peak_all, 15.8489f) : 1.0f;
    r.gain_db = 20 * std::log10(gain);
    for (size_t k = 0; k < played; ++k) // the second stage's keygroups play the same files
        for (const auto& l : program.keygroups[k].layers) {
            if (cancelled.load()) return fail("stopped");
            std::ifstream part(parts / (l.sample + ".f32"), std::ios::binary);
            std::vector<float> interleaved(size_t(l.frames) * 2);
            part.read(reinterpret_cast<char*>(interleaved.data()), std::streamsize(interleaved.size() * sizeof(float)));
            if (!part) return fail("cannot read " + l.sample);
            for (auto& x : interleaved) x *= gain;
            // Both sides the same (a mono plug-in or input): one channel, half the card and memory, the same sound.
            const unsigned channels = sides_alike(interleaved.data(), l.frames) ? 1 : 2;
            if (channels == 1) {
                for (size_t f = 0; f < l.frames; ++f) interleaved[f] = interleaved[2 * f];
                ++r.mono;
            }
            const fs::path path = files / (l.sample + ".wav");
            WavStream wav;
            bool written = wav.open(path.string(), whole_rate, 24, 0, channels);
            for (size_t at = 0; written && at < l.frames; at += EngineHost::block) {
                unsigned n = unsigned(std::min<size_t>(EngineHost::block, l.frames - at));
                written = wav.add(interleaved.data() + channels * at, n);
            }
            written = wav.close() && written;
            if (!written) return fail("cannot write " + path.filename().string());
        }
    fs::remove_all(parts, e);
    const fs::path xpm = files / (job.sample_name + ".xpm"), xty = folder / (job.sample_name + ".xty");
    size_t most = 0;
    for (const auto& k : program.keygroups) most = std::max(most, k.layers.size());
    // MPC 3's track file: it has what an .xpm has no tag for (Mono Retrig) and up to eight layers a keygroup, made
    // from a copy of the program with all of them (removed after). The .xpm keeps four, as MPC 2 and MPC Beats read
    // it (xpm_layers()). The program stands without the track file, so a failure is only told.
    std::string xty_failed;
    if (most > 4) {
        const fs::path whole = files / (job.sample_name + ".all.xpm");
        xty_failed = write_xpm(whole.string(), program, 8);
        if (xty_failed.empty()) xty_failed = write_mpc3_track(whole.string(), xty.string());
        fs::remove(whole, e);
    }
    if (auto why = write_xpm(xpm.string(), program); !why.empty()) return fail(why);
    if (most <= 4) xty_failed = write_mpc3_track(xpm.string(), xty.string());
    if (!xty_failed.empty()) r.release_note += " xty=" + xty_failed;
    // The keygroup track plays every layer: from the track file where the .xpm holds fewer.
    r.program = most > 4 && xty_failed.empty() ? xty.string() : xpm.string();
    r.layers = unsigned(most);
    r.seconds = since(t0);
    return r;
}
} // namespace melodee
