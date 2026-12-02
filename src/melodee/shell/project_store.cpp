// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#include "melodee/shell/project_store.h"
#include "melodee/shell/file_finder.h" // hdslaveOS: find moved files
#include "melodee/model/card_folders.h"
#include "drivers/platform.h"
#include "melodee/crash_log.h"
#include "melodee/engine/engine_info.h"
#include "melodee/model/project_file.h"
#include "melodee/shell/card_paths.h"
#include "melodee/shell/track_colours.h"
#include "melodee/shell/mpc_program.h"
#include "melodee/shell/mpc_project.h"
#include "melodee/shell/mpc_project_save.h"
#include "melodee/shell/app_profile.h"
#include "melodee/shell/xpj_document.h"
#include "melodee/engine/sample_data.h"
#include "melodee/shell/settings.h"
#include "melodee/shell/stock_settings.h"
#include "melodee/shell/live_export.h"
#include "melodee/shell/mpc3_export.h"
#include "melodee/ui/shades.h"
#include "runtime/app.h"
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>

namespace melodee {
namespace fs = std::filesystem;
namespace {
constexpr const char* extension = ".mldp";
// The row at the top folder that shows the stock app's own folder on the card. Nothing is ever written there.
constexpr const char* stock_folder = "MPC Sample";

std::string stock_projects(const std::string& root) { return (fs::path(root).parent_path().parent_path() / "MPC-Sample" / "Projects").string(); }
// The internal drive's folders: the stock app's projects ($MELODEE_INTERNAL_PROJECTS on a host), with its autosave and
// the factory projects as folders at the top.
struct InternalFolder { const char* name; const char* path; };
constexpr InternalFolder internal_extras[] {{"Autosave", "/data/TempProjects"}, {"Demos", "/content/Projects/Demos"}, {"Kits", "/content/Projects/Kits"}};
std::string internal_projects() {
    const char* forced = std::getenv("MELODEE_INTERNAL_PROJECTS");
    return forced ? forced : "/data/UserContent/Projects/User";
}
bool in_stock(const std::string& folder) { return folder == stock_folder || folder.rfind(std::string(stock_folder) + "/", 0) == 0; }
std::string card_of(const std::string& root) { return fs::path(root).parent_path().parent_path().string(); }
// Folders at the card's top that hold nothing to open: the system's own, and dot folders.
bool skip_on_card(const fs::path& dir) {
    auto name = dir.filename().string();
    return name.empty() || name[0] == '.' || name == "System Volume Information" || name == "LOST.DIR" || name == "$RECYCLE.BIN";
}
// The directory a folder in view lists: on the card, in the stock app's card folder, or on the internal drive.
std::string folder_dir(const std::string& root, const std::string& folder) {
    if (on_card_top(folder)) return root.empty() ? std::string() : card_of(root) + folder.substr(std::strlen(card_folder));
    if (on_internal(folder)) {
        std::string rest = folder.substr(std::strlen(internal_folder)); // "" or "/<folder>..."
        if (rest.empty()) return internal_projects();
        auto cut = rest.find('/', 1);
        std::string first = rest.substr(1, cut == std::string::npos ? std::string::npos : cut - 1), tail = cut == std::string::npos ? "" : rest.substr(cut);
        for (const auto& extra : internal_extras) if (first == extra.name) return extra.path + tail;
        return internal_projects() + rest;
    }
    if (root.empty()) return {};
    if (in_stock(folder)) return stock_projects(root) + folder.substr(std::strlen(stock_folder));
    return root + (folder.empty() ? "" : "/" + folder);
}
// The card's MPC-Sample/Projects, where the stock app saves projects on the card: Purist's (stock_projects) too.
std::string stock_dir(const std::string& root) { return root.empty() ? std::string() : card_of(root) + "/MPC-Sample/Projects"; }

// The stock app's temp project: what its background save writes and what it opens at start, and the file it stands
// for (its name, CRLF, its path, no line end after; none while the project has no file of its own).
constexpr const char* temp_file = "/data/TempProjects/Temp-Project.xpj";
constexpr const char* temp_data = "/data/TempProjects/Temp-Project_[ProjectData]";
constexpr const char* temp_link = "/data/TempProjects/original_project_data.txt";

std::string data_folder_of(const std::string& project) {
    const fs::path p(project);
    return (p.parent_path() / (p.stem().string() + "_[ProjectData]")).string();
}

std::string lower(std::string s) {
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// A sample file copied into a project's data folder as `name`, mode 0644 as the stock app's (the app's umask would
// make 0600). False when it could not be.
bool copy_sample(const fs::path& from, const fs::path& to) {
    std::error_code error;
    if (!fs::copy_file(from, to, fs::copy_options::overwrite_existing, error)) return false;
    fs::permissions(to, fs::perms(0644), error);
    return true;
}

// `name` in `folder`, as it is there or in another case ("x.WAV" for "x.wav"); "" when none.
fs::path file_in(const std::string& folder, const std::string& name) {
    std::error_code error;
    if (folder.empty()) return {};
    const fs::path exact = fs::path(folder) / name;
    if (fs::is_regular_file(exact, error)) return exact;
    for (const auto& item : fs::directory_iterator(folder, error))
        if (lower(item.path().filename().string()) == lower(name) && item.is_regular_file(error)) return item.path();
    return {};
}

// The stock app's start with no temp project (none yet, or New Project and a power cut before its first background
// save): its own (app_profile().factory_temp) copied into the temp project's place, each file with its mode, and no
// link: an untitled project. Folders made new get 0755 as the stock app's, not the app's umask. The project file goes
// in last, so a copy cut short is made again at the next start.
void copy_factory_temp() {
    const char* from = app_profile().factory_temp;
    std::error_code error;
    if (!from || !fs::is_regular_file(fs::path(from) / "Temp-Project.xpj", error)) return;
    for (const fs::path& dir : {fs::path(temp_data).parent_path(), fs::path(temp_data)})
        if (!fs::is_directory(dir, error) && fs::create_directory(dir, error)) fs::permissions(dir, fs::perms(0755), error);
    auto copy = [&](const fs::path& source, const fs::path& target) {
        const auto mode = fs::status(source, error).permissions();
        if (fs::copy_file(source, target, fs::copy_options::overwrite_existing, error)) fs::permissions(target, mode, error);
        error.clear();
    };
    for (const auto& item : fs::directory_iterator(fs::path(from) / "Temp-Project_[ProjectData]", error))
        if (item.is_regular_file(error)) copy(item.path(), fs::path(temp_data) / item.path().filename());
    const std::string part = std::string(temp_file) + ".new";
    copy(fs::path(from) / "Temp-Project.xpj", part);
    fs::rename(part, temp_file, error);
}

// Written beside, then put in place: a pulled card or a power cut never leaves half a file. It keeps the permissions
// of the file it replaces (the stock app's are 0644; the app's own umask would make 0600), a new one gets 0644.
bool write_whole(const std::string& path, const void* data, size_t size) {
    std::error_code error;
    const auto temporary = path + ".new";
    const auto was = fs::status(path, error);
    const auto mode = error || !fs::exists(was) ? fs::perms(0644) : was.permissions();
    error.clear();
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(static_cast<const char*>(data), std::streamsize(size));
        if (!file) { fs::remove(temporary, error); return false; }
    }
    fs::permissions(temporary, mode, error);
    error.clear();
    fs::rename(temporary, path, error);
    return !error;
}

std::vector<uint8_t> read_file(const std::string& path);

// The stock app's settings file's entries that Settings has (shell/stock_settings.h), as Settings' own text.
std::string stock_settings_text() {
    const auto bytes = read_file(stock_settings::file_path);
    Settings s;
    if (!bytes.empty()) stock_settings::read(std::string(bytes.begin(), bytes.end()), s);
    return s.text();
}

// Settings' text written into the stock app's settings file: the entries both have, in place; nothing added.
void write_stock_settings(const std::string& text) {
    const auto bytes = read_file(stock_settings::file_path);
    if (bytes.empty()) return;
    std::string xml(bytes.begin(), bytes.end());
    Settings s;
    s.read(text);
    if (stock_settings::write(xml, s)) write_whole(stock_settings::file_path, xml.data(), xml.size());
}

// The stock app's MIDI settings put into a project it is about to write, as it writes them into every project
// (stock_settings.h project_midi); left as they are without its settings file.
void stock_midi_into(xpj::Document& document) {
    const auto bytes = read_file(stock_settings::file_path);
    if (xpj::Value* data = document.root.find("data"); data && !bytes.empty())
        xpj::apply_stock_midi(*data, stock_settings::project_midi(std::string(bytes.begin(), bytes.end())));
}

// What the stock app's New Project takes from its settings file's Project Defaults, put into a blank project's `data`
// (stock_settings.h new_project_defaults); the factory's without the file. True when anything changed.
bool stock_defaults_into(xpj::Value& data) {
    const auto bytes = read_file(stock_settings::file_path);
    return xpj::apply_new_project_defaults(data, bytes.empty() ? xpj::NewProjectDefaults {}
                                                               : stock_settings::new_project_defaults(std::string(bytes.begin(), bytes.end())));
}

// The values of the project's empty pads (StockEmptyPads), their envelopes' Attack and Decay at the settings' Project
// Defaults, as the stock app sets them on a pad a sample is loaded onto (1.4.0.8: a WAV loaded onto an empty pad kept
// its instrument's volume, pan, filter, tune and the rest, its envelopes went to defaultEnvAttack and defaultEnvDecay).
std::shared_ptr<const StockEmptyPads> stock_empty_pads(const MpcProjectMap& map) {
    const auto bytes = read_file(stock_settings::file_path);
    const auto defaults = bytes.empty() ? xpj::NewProjectDefaults {} : stock_settings::new_project_defaults(std::string(bytes.begin(), bytes.end()));
    auto table = std::make_shared<StockEmptyPads>();
    for (unsigned t = 0; t < track_count; ++t)
        for (unsigned n = 0; n < std::min<unsigned>(MpcProjectMap::pads, sampler_pads); ++n) {
            const auto& pad = map.tracks[t].pad[n];
            if (!pad.has_empty) continue;
            PadSound sound = pad.empty;
            set_stock_step(sound, StockValue::Attack, int(std::lround(defaults.env_attack)));
            set_stock_step(sound, StockValue::Decay, int(std::lround(defaults.env_decay)));
            set_stock_step(sound, StockValue::FAttack, int(std::lround(defaults.env_attack)));
            set_stock_step(sound, StockValue::FDecay, int(std::lround(defaults.env_decay)));
            table->pad[t][n] = sound;
            table->known[t][n] = true;
        }
    return table;
}

// A WAV file's length in seconds (a new samples entry's loadImpl); 0 when it cannot be read.
double wav_seconds(const std::string& path) {
    WavReader reader;
    return reader.open(path, 6 * 3600).empty() && reader.rate() ? double(reader.frames()) / double(reader.rate()) : 0;
}

// Each samples entry's loadImpl as the stock app works it out from the WAV file when it loads a project: 1 for one
// longer than 2.0 s (streamed from the card), else 0 (all 127 samples of its own temp project). An entry whose file is
// not in `folder` keeps its own. True when any changed.
bool stock_load_impls(xpj::Value& data, const std::string& folder) {
    if (folder.empty()) return false;
    bool changed = false;
    auto in_list = [&](xpj::Value* list) {
        if (!list || !list->is_array()) return;
        for (auto& entry : list->items) {
            const xpj::Value* path = entry.find("path");
            xpj::Value* impl = entry.find("loadImpl");
            if (!path || !path->is_string() || path->text.empty() || !impl) continue;
            const double seconds = wav_seconds((fs::path(folder) / path->text).string());
            if (seconds <= 0) continue;
            const int64_t now = seconds > 2.0 ? 1 : 0;
            if (impl->integer() != now) { impl->set_integer(now); changed = true; }
        }
    };
    in_list(data.find("samples"));
    if (xpj::Value* tracks = data.find("tracks"); tracks && tracks->is_array())
        for (auto& track : tracks->items)
            if (xpj::Value* program = track.find("program")) in_list(program->find("samples"));
    return changed;
}

// A sequence not made yet as the stock app shows it (app_profile stock_sequencer): the settings' Project Defaults'
// length (defaultSequenceLengthBars), and in a project with no sequence at all their time signature (Melodee's model
// has one a project). The factory's (2 bars, 4/4) without the file.
void stock_sequence_defaults(Project& project, PatternBank& patterns, const MpcProjectMap& map) {
    Settings defaults;
    const auto bytes = read_file(stock_settings::file_path);
    if (!bytes.empty()) stock_settings::read(std::string(bytes.begin(), bytes.end()), defaults);
    bool made = false;
    for (unsigned n = 0; n < pattern_count; ++n) made = made || map.sequence[n] >= 0;
    if (!made)
        for (unsigned n = 0; n < time_signature_count; ++n)
            if (time_signatures[n].beats == defaults.stock_signature_beats && time_signatures[n].unit == defaults.stock_signature_unit) project.signature = uint8_t(n);
    const uint32_t length = std::min<uint32_t>(std::max<unsigned>(defaults.stock_sequence_bars, 1) * project.bar_ticks(), project.max_length());
    for (unsigned t = 0; t < track_count; ++t) {
        if (!project.tracks[t].used()) continue;
        for (unsigned n = 0; n < pattern_count; ++n) {
            auto& p = patterns.at[t][n];
            if (map.sequence[n] >= 0 || !p.empty()) continue;
            p.length = length;
            p.free = false;
        }
    }
}

// The tempo the stock app gives a sequence it makes, from its settings file (stock_settings.h); 0 without one.
double stock_new_sequence_bpm() {
    const auto bytes = read_file(stock_settings::file_path);
    return bytes.empty() ? 0 : stock_settings::new_sequence_bpm(std::string(bytes.begin(), bytes.end()));
}

// Where a project or folder made while `folder` is in view goes: nothing is written to the stock app's folders.
std::string write_dir(const std::string& root, const std::string& folder) {
    return folder.empty() || in_stock(folder) || on_internal(folder) || on_card_top(folder) ? root : root + "/" + folder;
}

std::vector<uint8_t> read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(file), {});
}
} // namespace

std::string card_folder_of(const std::string& card, const std::string& root, const std::string& dir) {
    auto under = [&](const std::string& top) { return dir == top || dir.rfind(top + "/", 0) == 0; };
    if (!root.empty() && under(root)) return dir.size() > root.size() ? dir.substr(root.size() + 1) : std::string();
    const std::string stock = (fs::path(card) / "MPC-Sample" / "Projects").string();
    if (under(stock)) return stock_folder + dir.substr(stock.size());
    if (!card.empty() && under(card)) return card_folder + dir.substr(card.size());
    return {};
}

struct ProjectStore::StockOpen {
    std::string path;
    std::string source_data; // the data folder its samples were read from (its own, or the stock app's temp project's)
    xpj::Document document;
    MpcProjectMap map;
    std::vector<uint8_t> baseline; // the project as last read or saved (save_project's bytes)
    uint32_t serial = 0;           // LoadedProject::serial
    std::map<std::string, std::string> names; // a WAV file put on a pad: the name it was given in the project
};

ProjectStore::ProjectStore() = default;
ProjectStore::~ProjectStore() {
    if (exporter.joinable()) exporter.join();
    std::string* n;
    while (notes.pop(n)) delete n;
    Request* r;
    while (requests.pop(r)) delete r;
    LoadedProject* l;
    while (loaded.pop(l)) delete l;
}

void ProjectStore::push(Request* request) { if (!requests.push(request)) delete request; }
void ProjectStore::list(const std::string& f) { push(new Request {Request::Kind::List, f, {}}); }
void ProjectStore::save(const std::string& path, std::vector<uint8_t> bytes, const std::string& from) {
    push(new Request {Request::Kind::Save, path, std::move(bytes), from});
}
void ProjectStore::load(const std::string& path) {
    load_count.fetch_add(1, std::memory_order_release); // before the request: the app sees it no later than service() does
    push(new Request {Request::Kind::Load, path, {}});
}
void ProjectStore::export_mpc3(const std::string& path, std::vector<uint8_t> bytes, const std::string& name) {
    push(new Request {Request::Kind::ExportMpc3, name, std::move(bytes), path});
}
void ProjectStore::export_live(const std::string& path, std::vector<uint8_t> bytes, const std::string& name) {
    push(new Request {Request::Kind::ExportLive, name, std::move(bytes), path});
}
std::unique_ptr<std::string> ProjectStore::take_note() {
    std::string* n = nullptr;
    return std::unique_ptr<std::string>(notes.pop(n) ? n : nullptr);
}

// The export on a thread of its own, the request's bytes moved to it: read back as the project, written beside the
// projects as Melodee/MPC 3/<name>.xpj and its data folder, or Melodee/Ableton/<name> Project/. One at a time.
void ProjectStore::start_export(Request& r) {
    const bool live = r.kind == Request::Kind::ExportLive;
    const std::string said = live ? "Live Set: " : "MPC 3: ";
    auto note = [this](std::string text) { auto* n = new std::string(std::move(text)); if (!notes.push(n)) delete n; };
    if (export_busy.load(std::memory_order_acquire)) { note(said + "an export runs"); return; }
    if (root.empty()) { note(said + "no card"); return; }
    if (exporter.joinable()) exporter.join();
    std::string clean;
    for (char ch : r.path) clean += std::string("/\\:\"*?<>|").find(ch) != std::string::npos ? '-' : ch;
    if (clean.empty()) clean = "Project";
    const fs::path folder = fs::path(root).parent_path() / (live ? "Ableton" : "MPC 3");
    std::error_code error;
    std::string name = clean;
    auto taken = [&](const std::string& n) { return fs::exists(folder / (live ? n + " Project" : n + ".xpj"), error); };
    for (unsigned n = 2; n < 1000 && taken(name); ++n) name = clean + " " + std::to_string(n);
    export_busy.store(true, std::memory_order_release);
    exporter = std::thread([this, bytes = std::move(r.bytes), from = r.from, folder, name, note, live, said] {
        auto project = std::make_unique<Project>();
        auto bank = std::make_unique<PatternBank>();
        auto prints = std::make_unique<PrintTable>();
        std::string why = load_project(bytes, *project, *bank, nullptr, nullptr, prints.get());
        if (!why.empty()) {
            note(said + why);
        } else if (live) {
            LiveExport report;
            const LiveColours colours = live_track_colours(*project); // each track in its colour on the MPC (issue 69: picked or its place's)
            why = export_live_set(*project, *bank, folder.string(), name, report, prints.get(), prints_folder(from), audio_folder(from), &colours);
            if (!why.empty()) note(said + why);
            else {
                std::string text = "Ableton/" + name + " Project, " + std::to_string(report.tracks) + (report.tracks == 1 ? " track" : " tracks");
                if (report.missing) text += ", " + std::to_string(report.missing) + " files missing";
                if (report.skipped) text += ", " + std::to_string(report.skipped) + " sounds left out";
                if (report.mixer) text += ", mixer settings left out"; // strips, submixes, bus mutes
                note(text);
            }
        } else {
            Mpc3Export report;
            why = export_mpc3_project(*project, *bank, folder.string(), name, report, prints.get(), prints_folder(from), audio_folder(from));
            if (!why.empty()) note(said + why);
            else {
                std::string text = "MPC 3/" + name;
                const unsigned left = report.skipped_tracks + (report.missing ? 1 : 0);
                if (report.skipped_tracks) text += ", " + std::to_string(report.skipped_tracks) + (report.skipped_tracks == 1 ? " track left out" : " tracks left out");
                if (report.missing) text += ", " + std::to_string(report.missing) + " files missing";
                if (!left && report.skipped_pads) text += ", " + std::to_string(report.skipped_pads) + " sounds left out";
                if (report.mixer) text += ", mixer settings left out"; // strips, submixes, bus mutes
                note(text);
            }
        }
        export_busy.store(false, std::memory_order_release);
    });
}
void ProjectStore::duplicate(const std::string& path) { push(new Request {Request::Kind::Duplicate, path, {}}); }
void ProjectStore::remove(const std::string& path) { push(new Request {Request::Kind::Remove, path, {}}); }
void ProjectStore::new_folder() { push(new Request {Request::Kind::NewFolder, {}, {}}); }
void ProjectStore::open_at_start(const std::string& path) { push(new Request {Request::Kind::OpenAtStart, path, {}}); }
void ProjectStore::opened(const std::string& path) { if (!path.empty()) push(new Request {Request::Kind::Opened, path, {}}); }
void ProjectStore::save_settings(const std::string& text) { push(new Request {Request::Kind::Settings, text, {}}); }
void ProjectStore::rename(const std::string& path, const std::string& name) {
    push(new Request {Request::Kind::Rename, path, std::vector<uint8_t>(name.begin(), name.end())});
}
void ProjectStore::move(const std::string& path, const std::string& folder) {
    push(new Request {Request::Kind::Move, path, std::vector<uint8_t>(folder.begin(), folder.end())});
}
void ProjectStore::save_sound(const std::string& name, std::vector<uint8_t> bytes) { push(new Request {Request::Kind::SaveSound, name, std::move(bytes)}); }
void ProjectStore::append_usage(const std::string& file, const std::string& text) {
    push(new Request {Request::Kind::Usage, file, std::vector<uint8_t>(text.begin(), text.end())});
}

std::string ProjectStore::named_path(const std::string& name) const {
    std::string dir;
    { std::lock_guard<std::mutex> guard(lock); dir = known.root.empty() ? std::string() : write_dir(known.root, known.folder); }
    const bool stock = app_profile().stock_projects; // the MPC's own folder and file (shell/app_profile.h)
    if (stock) { std::lock_guard<std::mutex> guard(lock); dir = stock_dir(known.root); }
    if (dir.empty() || name.empty()) return {};
    std::error_code error;
    for (unsigned n = 1; n < 1000; ++n) {
        const auto base = dir + "/" + name + (n == 1 ? std::string() : " " + std::to_string(n));
        if (!fs::exists(base + (stock ? ".xpj" : extension), error) && !(stock && fs::exists(base + "_[ProjectData]", error)))
            return base + (stock ? ".xpj" : extension);
    }
    return {};
}

std::string ProjectStore::stock_path(const std::string& name, bool internal) const {
    if (name.empty()) return {};
    if (internal) return internal_projects() + "/" + name + ".xpj";
    std::lock_guard<std::mutex> guard(lock);
    const std::string dir = stock_dir(known.root);
    return dir.empty() ? std::string() : dir + "/" + name + ".xpj";
}

bool ProjectStore::internal_path(const std::string& path) { return fs::path(path).parent_path() == fs::path(internal_projects()); }

void ProjectStore::settle_missing(bool resolve) {
    auto* request = new Request {Request::Kind::Settle, {}, {}};
    request->serial = resolve;
    push(request);
}

// Sounds of one's own, read whole: they are a few hundred bytes each.
void ProjectStore::scan_sounds() {
    std::vector<UserSound> sounds;
    std::error_code error;
    if (!root.empty())
        for (const auto& item : fs::directory_iterator(fs::path(root).parent_path() / "Sounds", error)) {
            if (item.path().extension() != ".mlds") continue;
            UserSound s;
            unsigned version = 0;
            if (!load_sound_file(read_file(item.path().string()), s, &version)) continue;
            upgrade_params(s.engine, version, s.params); // older sounds: pad expression at its defaults
            sounds.push_back(s);
        }
    std::sort(sounds.begin(), sounds.end(), [](const UserSound& a, const UserSound& b) { return std::strcmp(a.name, b.name) < 0; });
    std::lock_guard<std::mutex> guard(lock);
    known.sounds = std::move(sounds);
    changes.fetch_add(1, std::memory_order_release);
}

std::unique_ptr<LoadedProject> ProjectStore::take_loaded() {
    LoadedProject* l = nullptr;
    return loaded.pop(l) ? std::unique_ptr<LoadedProject>(l) : nullptr;
}

void ProjectStore::view(View& out) const { std::lock_guard<std::mutex> guard(lock); out = known; }

std::string ProjectStore::free_path(const std::string& base) const {
    std::string dir;
    { std::lock_guard<std::mutex> guard(lock); dir = known.root.empty() ? std::string() : write_dir(known.root, known.folder); }
    const bool stock = app_profile().stock_projects;
    if (stock) { std::lock_guard<std::mutex> guard(lock); dir = stock_dir(known.root); }
    if (dir.empty()) return {};
    std::error_code error;
    for (unsigned n = 1; n < 1000; ++n) {
        std::string name = base.empty() ? "Project " + std::to_string(n) : (n == 1 ? base + " copy" : base + " copy " + std::to_string(n));
        auto path = dir + "/" + name + (stock ? ".xpj" : extension);
        if (!fs::exists(path, error) && !(stock && fs::exists(dir + "/" + name + "_[ProjectData]", error))) return path;
    }
    return {};
}

void ProjectStore::new_stock() { push(new Request {Request::Kind::NewStock, {}, {}}); }

void ProjectStore::publish_message(const std::string& message) {
    std::lock_guard<std::mutex> guard(lock);
    known.message = message;
    changes.fetch_add(1, std::memory_order_release);
}

namespace {
// The first card among the mounts, or null.
const StorageSpace* first_card(const std::vector<StorageSpace>& storage) {
    for (const auto& space : storage)
        if (space.path.rfind("/media/", 0) == 0) return &space;
    return nullptr;
}
} // namespace

std::string ProjectStore::projects_root(const std::vector<StorageSpace>& storage) {
    if (const char* forced = std::getenv("MELODEE_PROJECTS")) return forced;
    const StorageSpace* card = first_card(storage);
    return card ? card->path + "/Melodee/Projects" : std::string();
}

std::string ProjectStore::own_root(const std::vector<StorageSpace>& storage) {
    if (const char* forced = std::getenv("MELODEE_PROJECTS")) return fs::path(forced).parent_path().string();
    const StorageSpace* card = first_card(storage);
    return card ? card->path + "/" + app_profile().card_folder : std::string();
}

ProjectStore::SettingsFile ProjectStore::read_settings_file(const std::string& root) {
    SettingsFile out;
    if (root.empty()) return out;
    std::ifstream file(fs::path(root).parent_path() / "settings");
    std::string line;
    while (std::getline(file, line)) {
        if (line.rfind("start=", 0) == 0) out.start = line.substr(6);
        else if (line.rfind("last=", 0) == 0) out.last = line.substr(5);
        else if (!line.empty()) out.settings += line + '\n';
    }
    return out;
}

void ProjectStore::service(Hardware& hardware) {
    // The root: $MELODEE_PROJECTS, else Melodee/Projects on the first card, looked for every few seconds.
    if (++ticks % 600 == 1) {
        auto storage = hardware.platform.storage();
        std::string found = projects_root(storage);
        const StorageSpace* card = first_card(storage);
        uint64_t free_bytes = card ? card->free_bytes : 0;
        if (found != root) {
            root = found;
            own = own_root(storage);
            crash_log::set_folder(own.empty() ? own : own + "/Crashes"); // melodee/crash_log.h
            folder.clear();
            std::error_code error;
            // Nothing is created on the card until something is saved there.
            // What to open at start lives next to the projects: the one set to, else the last one open.
            auto file = read_settings_file(root);
            start = on_card_now(file.start, card_of(root)); // a settings file copied from another card: this card's
            last = on_card_now(file.last, card_of(root));
            settings = std::move(file.settings);
            if (app_profile().stock_projects) { // the stock app's settings file, not Melodee's (shell/stock_settings.h)
                start.clear();
                last.clear();
                settings = stock_settings_text();
            }
            {
                std::lock_guard<std::mutex> guard(lock);
                known.settings = settings; known.settings_read = !root.empty();
            }
            scan_sounds();
            scan();
            const auto& resume = !start.empty() && fs::exists(start, error) ? start : last;
            if (!started && app_profile().stock_projects && !fs::exists(temp_file, error)) copy_factory_temp(); // none: the stock app's own
            if (!started && app_profile().stock_projects && fs::exists(temp_file, error)) { // the stock app's temp project, as it opens it
                std::string link;
                std::ifstream in(temp_link);
                std::getline(in, link);
                std::getline(in, link);
                if (!link.empty() && link.back() == '\r') link.pop_back();
                if (!in || !fs::exists(link, error)) link.clear(); // no file of its own (yet, or any more)
                auto* l = new LoadedProject {link, {}, read_file(temp_file), false, {}, {}, card_of(root)};
                if (!l->bytes.empty()) load_stock(*l, temp_file);
                if (l->bytes.empty() || !loaded.push(l)) delete l;
            } else if (!started && !resume.empty() && fs::exists(resume, error)) {
                auto* l = new LoadedProject {resume, {}, read_file(resume), false, {}, {}, card_of(root)};
                if (!l->bytes.empty() && stock_project_path(resume)) load_stock(*l); // an .xpj as itself (app_profile.h)
                if (l->bytes.empty() || !loaded.push(l)) delete l;
            } else if (!started && app_profile().stock_projects && app_profile().blank_project) { // nothing to reopen: the MPC's blank
                auto* l = new LoadedProject {{}, {}, app_profile().blank_project(), false, {}, {}, card_of(root)};
                if (!l->bytes.empty()) load_stock(*l, {}, true);
                if (l->bytes.empty() || !loaded.push(l)) delete l;
            }
            started = true;
        }
        std::lock_guard<std::mutex> guard(lock);
        if (known.free_bytes != free_bytes) { known.free_bytes = free_bytes; changes.fetch_add(1, std::memory_order_release); }
    }
    Request* request = nullptr;
    if (requests.pop(request)) {
        std::unique_ptr<Request> owned(request);
        if (!root.empty()) run(*owned);
        else publish_message("No card for projects");
    }
}

// A project's loops (docs/LOOPER.md) sit beside it in "<name> Loops", its prints (freeze plan F2a, model/print.h)
// in "<name> Prints" and its audio tracks' takes (freeze plan F3, model/audio_track.h) in "<name> Audio"; those
// folders belong to the project, are not listed, and go wherever the project goes.
namespace {
constexpr const char* project_folders[] {" Loops", " Prints", " Audio"};
fs::path folder_of(const fs::path& project, const char* tail) { return project.parent_path() / (project.stem().string() + tail); }
bool is_loops_folder(const fs::path& dir, const char* extension) {
    auto name = dir.filename().string();
    std::error_code error;
    for (std::string tail : project_folders)
        if (name.size() > tail.size() && !name.compare(name.size() - tail.size(), tail.size(), tail) &&
            fs::exists(dir.parent_path() / (name.substr(0, name.size() - tail.size()) + extension), error))
            return true;
    return false;
}
// A dot file or folder (.Trashes, a Mac's ._ copies): never listed.
bool dot_name(const fs::path& path) { auto name = path.filename().string(); return name.empty() || name[0] == '.'; }
// An MPC project's samples, beside its .xpj: not a folder of projects.
bool is_hidden_folder(const fs::path& dir, const char* extension) {
    const std::string tail = "_[ProjectData]", name = dir.filename().string();
    return is_loops_folder(dir, extension) || (name.size() > tail.size() && !name.compare(name.size() - tail.size(), tail.size(), tail));
}
unsigned projects_in(const fs::path& dir, const char* extension) {
    unsigned count = 0;
    std::error_code error;
    for (const auto& inner : fs::directory_iterator(dir, error))
        count += !dot_name(inner.path()) && (inner.path().extension() == extension || is_mpc_project(inner.path().string()));
    return count;
}
// Freeze plan F3: the hidden folders an import's takes wait in until its project is first saved, all of them gone
// before the next import fills its own.
constexpr const char* import_prefix = ".Import ";
void clear_import_takes(const fs::path& root) {
    std::error_code error;
    std::vector<fs::path> going;
    for (const auto& entry : fs::directory_iterator(root, error)) {
        const auto name = entry.path().filename().string();
        if (!name.rfind(import_prefix, 0) && entry.is_directory(error)) going.push_back(entry.path());
    }
    for (const auto& path : going) { std::error_code e; fs::remove_all(path, e); }
}

} // namespace

// hdslaveOS: find moved files (shell/project_store.h).
std::string import_note(const std::string& stem, unsigned missing, unsigned pads_gone, unsigned samples_gone, bool left_out) {
    const unsigned takes = missing - std::min(missing, pads_gone); // what the import counted missing that no pad plays
    if (takes) {
        const std::string what = std::to_string(takes) + (takes == 1 ? " take missing" : " takes missing");
        return samples_gone ? std::to_string(samples_gone) + (samples_gone == 1 ? " sample, " : " samples, ") + what : what;
    }
    return "Opened a copy of " + stem + (left_out ? ", some left out" : "");
}

namespace {

// An MPC project read and turned into a Melodee project's bytes (on the service thread: it takes a moment).
void import_mpc(LoadedProject& l, const std::string& root) {
    auto project = std::make_unique<Project>();
    auto patterns = std::make_unique<PatternBank>();
    MpcImport report;
    const bool program = is_mpc_program(l.path); // a drum program (.xpm, .xty): a kit
    l.error = program ? import_mpc_program(l.bytes, l.path, *project, report) : import_mpc_project(l.bytes, l.path, *project, *patterns, report);
    l.bytes.clear();
    if (!l.error.empty()) { l.note = l.error; return; }
    layers_from_programs(*project); // roadmap P3: pads of two to four layers take them as their own where slots allow
    if (!root.empty()) clear_import_takes(root);
    if (!report.takes.empty() && !root.empty()) { // its Audio tracks' files, as takes, where the project will find them
        const std::string stem = std::string(import_prefix) + fs::path(l.path).stem().string();
        const fs::path from = fs::path(root) / (stem + ".mldp");
        const fs::path folder = audio_folder(from.string());
        std::error_code error;
        fs::create_directories(folder, error);
        for (const auto& [take, file] : report.takes) {
            std::error_code e;
            if (!fs::copy_file(file, folder / audio_take_name(take), fs::copy_options::overwrite_existing, e)) ++report.missing;
        }
        l.audio_from = from.string();
    }
    l.bytes = save_project(*project, *patterns);
    l.imported = true;
    l.note = "Opened a copy of " + fs::path(l.path).stem().string();
    // hdslaveOS: find moved files: a pad's sample not in its data folder is looked for once it opens (shell/find_moved.h).
    unsigned samples_gone = 0, pads_gone = 0;
    if (report.missing) {
        std::vector<bool> gone(sample_slots);
        for (unsigned n = 0, span = unsigned(project->samples.span()); n < span; ++n) {
            const auto& ref = project->samples[n];
            std::error_code e;
            if (ref.used() && ref.path[0] == '/' && !fs::exists(split_saved(ref.path).file, e)) { gone[n] = true; ++samples_gone; }
        }
        for (const auto& t : project->tracks) for (const auto& pad : t.pads) pads_gone += pad.used() && gone[pad.sample % sample_slots];
    }
    l.note = import_note(fs::path(l.path).stem().string(), report.missing, pads_gone, samples_gone,
                         report.over_limit || report.regions_left_out || report.steps_left_out || report.songs_left_out);
}
void carry_loops(const fs::path& from, const fs::path& to, bool copy) {
    for (const char* tail : project_folders) {
        std::error_code error;
        auto source = folder_of(from, tail);
        if (!fs::is_directory(source, error)) continue;
        auto target = folder_of(to, tail);
        fs::remove_all(target, error);
        if (copy) fs::copy(source, target, fs::copy_options::recursive, error);
        else fs::rename(source, target, error);
    }
}
// Freeze plan F2d: Save As takes the prints along, so a frozen track plays them under the new name without printing
// again, and (F3) the audio tracks' takes, which cannot be made again (a file still being written, a .part, stays behind).
void copy_prints(const fs::path& from, const fs::path& to) {
    for (const char* tail : {" Prints", " Audio"}) {
        std::error_code error;
        auto source = folder_of(from, tail);
        if (!fs::is_directory(source, error)) continue;
        auto target = folder_of(to, tail);
        fs::create_directories(target, error);
        for (const auto& entry : fs::directory_iterator(source, error)) {
            std::error_code e;
            if (!entry.is_regular_file(e) || entry.path().extension() == ".part") continue;
            fs::copy_file(entry.path(), target / entry.path().filename(), fs::copy_options::overwrite_existing, e);
        }
    }
}
} // namespace

// The stock app's project layout (app_profile.h upgrade_schema), read on first use; null without one.
const xpj::UpgradeSchema* ProjectStore::stock_layout() {
    if (!upgrade_schema_read) {
        upgrade_schema_read = true;
        if (app_profile().upgrade_schema) {
            auto layout = std::make_unique<xpj::UpgradeSchema>();
            const auto error = xpj::read_schema(mpc_file_text(app_profile().upgrade_schema()), *layout);
            if (error.empty()) upgrade_schema = std::move(layout);
            else std::fprintf(stderr, "melodee: upgrade schema: %s\n", error.c_str());
        }
    }
    return upgrade_schema.get();
}

// The MPC's own project as itself: read with where each part came from, its text kept for SAVE.
void ProjectStore::load_stock(LoadedProject& l, const std::string& read_from, bool blank) {
    auto open = std::make_unique<StockOpen>();
    open->path = l.path;
    const std::string source = read_from.empty() ? l.path : read_from; // the stock app's temp project stands for l.path
    open->source_data = source.empty() ? std::string() : data_folder_of(source);
    const std::string error = xpj::parse(mpc_file_text(l.bytes), open->document);
    if (!error.empty()) { l.error = l.note = "Not an MPC project: " + error; l.bytes.clear(); return; }
    const auto* layout = stock_layout();
    const bool upgraded = layout && xpj::upgrade(open->document, *layout); // an older project, as the stock app opens one
    // Any project as the stock app loads it: its sequences named by their place and in its order. Written with the
    // next change, as the stock app writes it.
    xpj::Value* data = open->document.root.find("data");
    const bool impls = data && stock_load_impls(*data, open->source_data); // read again from the WAV files, as the stock app does
    const bool loaded = data && xpj::stock_load(*data);
    const bool defaults = blank && data && stock_defaults_into(*data); // a new project: the settings' Project Defaults
    if (upgraded || loaded || defaults || impls) l.bytes = mpc_file_bytes(xpj::write(open->document));
    auto project = std::make_unique<Project>();
    auto patterns = std::make_unique<PatternBank>();
    MpcImport report;
    l.error = import_mpc_project(l.bytes, source, *project, *patterns, report, &open->map, stock_steps());
    l.bytes.clear();
    if (!l.error.empty()) { l.note = l.error; return; }
    if (stock_sequencer()) stock_sequence_defaults(*project, *patterns, open->map); // a sequence not made yet, as the stock app shows it
    if (source != l.path) // read from the temp project: named after the project it stands for, untitled when none
        std::snprintf(project->name, sizeof(project->name), "%s", fs::path(l.path).stem().string().c_str());
    l.bytes = save_project(*project, *patterns);
    open->baseline = l.bytes;
    l.empty_pads = stock_empty_pads(open->map);
    l.stock = true;
    l.serial = open->serial = ++stock_serial;
    if (report.missing) l.note = std::to_string(report.missing) + " samples missing";
    stock_open = std::move(open);
}

// The name a WAV file put on a pad takes in the open MPC project, as the stock app names one it loads onto a pad (core
// mpc_sample_name; reference/session-1/FINDINGS.md in sample-purist): its own name, numbered when the temp project's
// data folder, where the stock app copies it, has a file of that name. Kept for the file while the project is open, so
// each background save and SAVE name it alike. A file of the project's own (in its data folder or the temp project's)
// keeps its name.
std::string ProjectStore::stock_sample_name(const std::string& path) {
    const fs::path file(path);
    const std::string stem = file.stem().string(), folder = file.parent_path().string();
    if (!stock_open) return stem;
    if (folder == temp_data || folder == stock_open->source_data) return stem;
    if (auto found = stock_open->names.find(path); found != stock_open->names.end()) return found->second;
    std::vector<std::string> taken; // lower case, without ".wav": files there, and names given since
    std::error_code error;
    for (const std::string& dir : {std::string(temp_data), stock_open->source_data})
        if (!dir.empty())
            for (const auto& item : fs::directory_iterator(dir, error))
                if (lower(item.path().extension().string()) == ".wav") taken.push_back(lower(item.path().stem().string()));
    for (const auto& [from, name] : stock_open->names) taken.push_back(lower(name));
    std::string name = mpc_sample_name(stem, [&](const std::string& n) { return std::find(taken.begin(), taken.end(), lower(n)) != taken.end(); });
    if (name.empty()) name = stem;
    stock_open->names[path] = name;
    return name;
}

// SAVE on the MPC project open as itself: what changed since it was read (or last saved) written into its text,
// beside it, then put in place, and its data folder as the stock app leaves it after a Save: exactly the samples the
// project lists, each as "<name>.wav" (a file no sample is listed for goes). False (and a message) when it could not be.
bool ProjectStore::save_stock(const Request& r) {
    if (!stock_open) { publish_message("Could not save: no MPC project open"); return false; }
    std::error_code error;
    const fs::path to(r.path), data = to.parent_path() / (to.stem().string() + "_[ProjectData]");
    // Another project of that name: the stock app writes over it (its name red on the Save sheet); not until
    // Purist's sheet shows that.
    if (stock_open->path != r.path && fs::exists(to, error)) { publish_message("A project has that name"); return false; }
    auto before = std::make_unique<Project>();
    auto before_patterns = std::make_unique<PatternBank>();
    auto after = std::make_unique<Project>();
    auto after_patterns = std::make_unique<PatternBank>();
    if (!load_project(stock_open->baseline, *before, *before_patterns).empty() || !load_project(r.bytes, *after, *after_patterns).empty()) {
        publish_message("Could not save");
        return false;
    }
    xpj::Document document = stock_open->document;
    MpcProjectMap map = stock_open->map;
    MpcSave report;
    auto frames = [](const std::string& path) {
        WavReader reader;
        return reader.open(path, 6 * 3600).empty() ? reader.frames() : 0u;
    };
    save_into_mpc_project(document, map, *before, *before_patterns, *after, *after_patterns, report, frames,
                          [this](const std::string& path) { return stock_sample_name(path); }, stock_new_sequence_bpm(), wav_seconds);
    if (!fs::is_directory(data, error) && fs::create_directories(data, error)) fs::permissions(data, fs::perms(0755), error);
    error.clear();
    // Every sample the project lists, in its data folder under the name the list gives it: a WAV file put on a pad
    // from where it was, else the project's own copy (its data folder before, or the temp project's).
    std::vector<std::string> listed;
    if (const auto* list = document.root.find("data") ? document.root.find("data")->find("samples") : nullptr)
        for (const auto& entry : list->items)
            if (const auto* name = entry.find("path"); name && name->is_string() && !name->text.empty()) listed.push_back(name->text);
    for (const auto& name : listed) {
        if (fs::is_regular_file(data / name, error)) continue;
        fs::path source;
        for (const auto& c : report.copy) if (lower(c.name) == lower(name) && fs::is_regular_file(c.from, error)) source = c.from;
        if (source.empty()) source = file_in(stock_open->source_data, name);
        if (source.empty()) source = file_in(temp_data, name);
        if (source.empty()) continue; // not found anywhere: listed, as it was
        if (!copy_sample(source, data / name)) publish_message("Could not copy " + name);
    }
    stock_midi_into(document);
    const auto bytes = mpc_file_bytes(xpj::write(document));
    if (!write_whole(r.path, bytes.data(), bytes.size())) { publish_message("Could not save"); return false; }
    // What the project no longer lists leaves its folder, as the stock app's Save leaves it: files only, and never one
    // a layer names, nor any when the file has no samples list.
    stock_open->document = std::move(document);
    std::vector<std::string> keep = mpc_layer_files(stock_open->document);
    keep.insert(keep.end(), listed.begin(), listed.end());
    for (auto& name : keep) name = lower(fs::path(name).filename().string());
    std::vector<fs::path> going;
    const auto* data_value = stock_open->document.root.find("data");
    if (data_value && data_value->find("samples") && data_value->find("samples")->is_array())
        for (const auto& item : fs::directory_iterator(data, error)) {
            const std::string name = lower(item.path().filename().string());
            if (item.is_regular_file(error) && std::find(keep.begin(), keep.end(), name) == keep.end()) going.push_back(item.path());
        }
    for (const auto& path : going) fs::remove(path, error);
    error.clear();
    stock_open->map = std::move(map);
    stock_open->baseline = r.bytes;
    stock_open->path = r.path;
    stock_open->source_data = data.string();
    // The temp project is the project as saved, standing for its file, with each of its samples.
    std::vector<MpcSave::Copy> into_temp;
    for (const auto& name : listed)
        if (fs::is_regular_file(data / name, error)) into_temp.push_back({(data / name).string(), name});
    write_temp(stock_open->document, {}, into_temp);
    if (report.left_out) publish_message("Saved; " + std::to_string(report.left_out) + " changes have no place in an MPC project yet");
    return true;
}

// An .xpj loaded: opened as itself and the temp project made from it, as the stock app's Load (its data folder copied
// in); held instead, under stock_projects, while samples its layers name are not in its data folder, until the app
// answers as the stock app asks ("Sample not found", ABORT or RESOLVE: settle_missing()).
void ProjectStore::open_stock(LoadedProject* l, bool ask) {
    if (app_profile().stock_projects && ask) {
        xpj::Document document;
        if (xpj::parse(mpc_file_text(l->bytes), document).empty()) {
            std::error_code error;
            const std::string folder = data_folder_of(l->path);
            for (const auto& file : mpc_layer_files(document))
                if (!fs::is_regular_file(fs::path(folder) / fs::path(file).filename(), error)) l->missing.push_back(file);
        }
        if (!l->missing.empty()) {
            held = {l->path, std::move(l->bytes), l->missing};
            l->bytes.clear();
            l->stock = true;
            if (!loaded.push(l)) { delete l; held = {}; }
            return;
        }
    }
    load_stock(*l);
    if (l->stock && stock_open) write_temp(stock_open->document, data_folder_of(l->path), {}); // as the stock app does on Load
    if (!loaded.push(l)) delete l;
}

void ProjectStore::run(Request& r) {
    std::error_code error;
    switch (r.kind) {
    case Request::Kind::List:
        folder = r.path;
        break;
    case Request::Kind::Save: {
        if (stock_project_path(r.path)) {
            if (!save_stock(r)) return;
            scanned.erase(r.path);
            remember(r.path);
            saved.fetch_add(1, std::memory_order_release);
            break;
        }
        // Write beside it, then put it in place, so a pulled card never leaves half a project.
        fs::create_directories(fs::path(r.path).parent_path(), error);
        auto temporary = r.path + ".new";
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            file.write(reinterpret_cast<const char*>(r.bytes.data()), std::streamsize(r.bytes.size()));
            if (!file) { publish_message("Could not save"); fs::remove(temporary, error); return; }
        }
        fs::rename(temporary, r.path, error);
        if (error) { publish_message("Could not save"); return; }
        scanned.erase(r.path); // read again whatever its time says: a card's clock steps two seconds at a time
        if (!r.from.empty() && r.from != r.path) copy_prints(r.from, r.path); // Save As (freeze plan F2d)
        remember(r.path); // only the open project is saved, and before the count moves, so a leave after it keeps it
        saved.fetch_add(1, std::memory_order_release);
        break;
    }
    case Request::Kind::NewStock: {
        auto* l = new LoadedProject {{}, {}, app_profile().blank_project ? app_profile().blank_project() : std::vector<uint8_t> {}, false, {}, {}, card_of(root)};
        if (l->bytes.empty()) l->error = l->note = "No blank project";
        else load_stock(*l, {}, true); // with the stock settings' Project Defaults, as its New Project
        if (l->stock && stock_open) write_temp(stock_open->document, {}, {}, true); // as the stock app's New Project: no file
        if (!loaded.push(l)) delete l;
        return;
    }
    case Request::Kind::SaveTemp: {
        [&] {
            if (!stock_open || r.serial != stock_open->serial) return; // made from another project than the one open
            auto before = std::make_unique<Project>();
            auto before_patterns = std::make_unique<PatternBank>();
            auto after = std::make_unique<Project>();
            auto after_patterns = std::make_unique<PatternBank>();
            if (!load_project(stock_open->baseline, *before, *before_patterns).empty() || !load_project(r.bytes, *after, *after_patterns).empty())
                return;
            xpj::Document document = stock_open->document; // the project's own text and map stay for SAVE
            MpcProjectMap map = stock_open->map;
            MpcSave report;
            save_into_mpc_project(document, map, *before, *before_patterns, *after, *after_patterns, report, [](const std::string& path) {
                WavReader reader;
                return reader.open(path, 6 * 3600).empty() ? reader.frames() : 0u;
            }, [this](const std::string& path) { return stock_sample_name(path); }, stock_new_sequence_bpm(), wav_seconds);
            write_temp(document, {}, report.copy);
        }();
        saved.fetch_add(1, std::memory_order_release); // written or not: an exit or an update waiting on it goes on
        return;
    }
    case Request::Kind::ExportMpc3: case Request::Kind::ExportLive:
        start_export(r);
        return;
    case Request::Kind::Load: {
        auto* l = new LoadedProject {r.path, {}, read_file(r.path), false, {}, {}, card_of(root)};
        held = {}; // a Load still waiting on its missing samples is dropped: this one asks instead
        if (l->bytes.empty()) l->error = "Could not read";
        else if (stock_project_path(r.path)) { open_stock(l); return; }
        else if (is_mpc_project(r.path) || is_drum_program(r.path)) import_mpc(*l, root);
        if (!loaded.push(l)) delete l;
        return;
    }
    case Request::Kind::Settle: { // the answer to "Sample not found": RESOLVE opens it without them, ABORT drops it
        HeldLoad load = std::move(held);
        held = {};
        if (load.path.empty() || !r.serial) return;
        xpj::Document document;
        if (!xpj::parse(mpc_file_text(load.bytes), document).empty()) return;
        drop_mpc_samples(document, load.missing);
        auto* l = new LoadedProject {load.path, {}, mpc_file_bytes(xpj::write(document)), false, {}, {}, card_of(root)};
        open_stock(l, false); // answered: opened as it is now
        return;
    }
    case Request::Kind::Duplicate: {
        auto base = fs::path(r.path).stem().string();
        auto target = free_path(base);
        if (!target.empty()) { fs::copy_file(r.path, target, error); carry_loops(r.path, target, true); }
        break;
    }
    case Request::Kind::Remove:
        fs::remove(r.path, error);
        for (const char* tail : project_folders) fs::remove_all(folder_of(r.path, tail), error);
        break;
    case Request::Kind::NewFolder: {
        auto dir = write_dir(root, folder);
        fs::create_directories(dir, error);
        for (unsigned n = 1; n < 1000; ++n)
            if (!fs::exists(dir + "/Folder " + std::to_string(n), error)) { fs::create_directory(dir + "/Folder " + std::to_string(n), error); break; }
        break;
    }
    case Request::Kind::OpenAtStart:
        start = start == r.path ? std::string() : r.path; // again on the same project: no longer
        write_settings(error);
        break;
    case Request::Kind::Opened:
        remember(r.path);
        break;
    case Request::Kind::Settings:
        settings = r.path;
        write_settings(error);
        break;
    case Request::Kind::Rename: {
        std::string name(r.bytes.begin(), r.bytes.end());
        auto target = fs::path(r.path).parent_path() / (name + extension);
        if (fs::exists(target, error)) { publish_message("A project has that name"); return; }
        fs::rename(r.path, target, error);
        if (error) { publish_message("Could not rename"); return; }
        carry_loops(r.path, target, false);
        if (start == r.path) { start = target.string(); write_settings(error); }
        if (last == r.path) remember(target.string());
        break;
    }
    case Request::Kind::Move: {
        auto dir = fs::path(root) / std::string(r.bytes.begin(), r.bytes.end());
        auto stem = fs::path(r.path).stem().string();
        if (fs::path(r.path).parent_path() == dir) break; // already there
        fs::path target;
        for (unsigned n = 1; n < 1000; ++n) {
            target = dir / (stem + (n == 1 ? std::string() : " " + std::to_string(n)) + extension);
            if (!fs::exists(target, error)) break;
        }
        fs::rename(r.path, target, error);
        if (error) { publish_message("Could not move"); return; }
        carry_loops(r.path, target, false);
        if (start == r.path) { start = target.string(); write_settings(error); }
        if (last == r.path) remember(target.string());
        std::lock_guard<std::mutex> guard(lock);
        known.moved_from = r.path; known.moved_to = target.string();
        break;
    }
    case Request::Kind::Usage: { // the usage log's lines, added to its file (no card: they go)
        if (own.empty()) break;
        auto dir = fs::path(own) / "Usage";
        fs::create_directories(dir, error);
        std::ofstream file(dir / r.path, std::ios::binary | std::ios::app);
        file.write(reinterpret_cast<const char*>(r.bytes.data()), std::streamsize(r.bytes.size()));
        break;
    }
    case Request::Kind::SaveSound: {
        auto dir = fs::path(root).parent_path() / "Sounds";
        fs::create_directories(dir, error);
        auto path = (dir / (r.path + ".mlds")).string(), temporary = path + ".new";
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            file.write(reinterpret_cast<const char*>(r.bytes.data()), std::streamsize(r.bytes.size()));
            if (!file) { publish_message("Could not save the sound"); fs::remove(temporary, error); return; }
        }
        fs::rename(temporary, path, error);
        if (error) { publish_message("Could not save the sound"); return; }
        scan_sounds();
        break;
    }
    }
    if (error) publish_message(error.message());
    scan();
}

void ProjectStore::remember(const std::string& path) {
    if (path == last) return;
    last = path;
    std::error_code error;
    write_settings(error);
}

// The stock app's temp project (stock_projects): `document` as its text, the file it stands for (the open project's
// own, none while it has no file), and its samples: every file of `copy_all_from` (a project just loaded), or an empty
// folder (`start_again`: NEW), else the samples already there and those in `copy` (put on pads since).
void ProjectStore::write_temp(xpj::Document& document, const std::string& copy_all_from, const std::vector<MpcSave::Copy>& copy,
                              bool start_again) {
    std::error_code error;
    fs::create_directories(temp_data, error);
    error.clear();
    const bool fresh = !stock_open || stock_open->path.empty();
    if (!copy_all_from.empty() || start_again) { // another project, or a new one: the folder starts again
        for (const auto& item : fs::directory_iterator(temp_data, error)) fs::remove_all(item.path(), error);
        error.clear();
    }
    if (!copy_all_from.empty()) // as the stock app's Load copies them: 0644
        for (const auto& item : fs::directory_iterator(copy_all_from, error)) {
            if (item.is_regular_file(error)) copy_sample(item.path(), fs::path(temp_data) / item.path().filename());
            error.clear();
        }
    for (const auto& c : copy) { // as the stock app copies a sample loaded onto a pad: under its name there, 0644
        const fs::path target = fs::path(temp_data) / c.name;
        if (!fs::exists(target, error) && fs::path(c.from) != target) copy_sample(c.from, target);
        error.clear();
    }
    // Written only when its text changed: a setting, a page or an undo back to where it was leaves the files alone.
    stock_midi_into(document);
    const std::string text = xpj::write(document);
    if (mpc_file_text(read_file(temp_file)) != text) {
        const auto bytes = mpc_file_bytes(text);
        write_whole(temp_file, bytes.data(), bytes.size());
    }
    if (start_again) fs::permissions(temp_file, fs::perms(0755), error); // the stock app's New Project writes a new one, 0755
    error.clear();
    if (!fresh) {
        const std::string link = fs::path(stock_open->path).stem().string() + "\r\n" + stock_open->path; // as the stock app writes it
        const auto was = read_file(temp_link);
        if (std::string(was.begin(), was.end()) != link) write_whole(temp_link, link.data(), link.size());
    } else {
        fs::remove(temp_link, error); // the stock app's New Project leaves none
    }
}

void ProjectStore::save_temp(std::vector<uint8_t> bytes, uint32_t serial) {
    auto* request = new Request {Request::Kind::SaveTemp, {}, std::move(bytes)};
    request->serial = serial;
    push(request);
}

void ProjectStore::write_settings(std::error_code& error) {
    if (app_profile().stock_projects) { // the stock app's settings file, its own entries only (shell/stock_settings.h)
        write_stock_settings(settings);
        std::lock_guard<std::mutex> guard(lock);
        known.settings = settings;
        return;
    }
    fs::create_directories(fs::path(root).parent_path(), error);
    std::ofstream file(fs::path(root).parent_path() / "settings", std::ios::trunc);
    if (!start.empty()) file << "start=" << start << '\n';
    if (!last.empty()) file << "last=" << last << '\n';
    file << settings;
    std::lock_guard<std::mutex> guard(lock);
    known.settings = settings;
}

// The folder in view: its folders first, then its projects, newest first.
void ProjectStore::scan() {
    std::vector<ProjectEntry> entries;
    std::error_code error;
    auto dir = folder_dir(root, folder);
    if (!dir.empty() && fs::is_directory(dir, error)) {
        for (const auto& item : fs::directory_iterator(dir, error)) {
            if (dot_name(item.path())) continue;
            ProjectEntry e;
            e.path = item.path().string();
            e.name = item.path().stem().string();
            if (item.is_directory(error)) {
                if (is_hidden_folder(item.path(), extension)) continue; // a project's loops or samples
                if (on_card_top(folder) && skip_on_card(item.path())) continue;
                if (melodee_own_folder(item.path(), app_profile().card_folder)) continue; // Melodee/Cache, Melodee/Crashes
                e.kind = ProjectEntry::Kind::Folder;
                e.projects = projects_in(item.path(), extension);
            } else if (item.path().extension() == extension) {
                e.modified = int64_t(fs::last_write_time(item.path(), error).time_since_epoch().count());
                // Its size in tracks and its tempo, read from the file itself: once while its time and size stand,
                // not again for every save, setting or usage line written beside it.
                const uint64_t bytes = uint64_t(item.file_size(error));
                auto& known_file = scanned[e.path];
                if (!known_file.ok || known_file.modified != e.modified || known_file.bytes != bytes) {
                    known_file = {e.modified, bytes, 0, 0, false};
                    auto project = std::make_unique<Project>();
                    auto patterns = std::make_unique<PatternBank>();
                    if (load_project(read_file(e.path), *project, *patterns).empty()) {
                        known_file.tracks = project->used_tracks(); known_file.tempo = project->tempo; known_file.ok = true;
                    }
                }
                if (known_file.ok) { e.tracks = known_file.tracks; e.tempo = known_file.tempo; }
            } else if (is_mpc_project(e.path)) {
                e.modified = int64_t(fs::last_write_time(item.path(), error).time_since_epoch().count()); // read only when opened: 10 MB of JSON
            } else {
                continue;
            }
            entries.push_back(std::move(e));
        }
        if (folder == internal_folder)
            for (const auto& extra : internal_extras) {
                if (!fs::is_directory(extra.path, error)) continue;
                ProjectEntry e;
                e.kind = ProjectEntry::Kind::Folder;
                e.name = extra.name;
                e.path = extra.path;
                e.projects = projects_in(e.path, extension);
                entries.push_back(std::move(e));
            }
        if (folder.empty() && fs::is_directory(stock_projects(root), error)) { // its projects may all be in folders
            ProjectEntry e;
            e.kind = ProjectEntry::Kind::Folder;
            e.name = stock_folder;
            e.path = stock_projects(root);
            e.projects = projects_in(e.path, extension);
            entries.push_back(std::move(e));
        }
        std::sort(entries.begin(), entries.end(), [](const ProjectEntry& a, const ProjectEntry& b) {
            if (a.kind != b.kind) return a.kind == ProjectEntry::Kind::Folder;
            return a.kind == ProjectEntry::Kind::Folder ? a.name < b.name : a.modified > b.modified;
        });
    }
    // Every folder under the root, for Move to folder (four deep at most).
    std::vector<std::string> folders;
    if (!root.empty()) {
        std::function<void(const fs::path&, const std::string&, unsigned)> walk = [&](const fs::path& at, const std::string& rel, unsigned depth) {
            for (const auto& item : fs::directory_iterator(at, error)) {
                if (dot_name(item.path()) || !item.is_directory(error) || folders.size() >= 128 || is_hidden_folder(item.path(), extension)) continue;
                auto name = rel.empty() ? item.path().filename().string() : rel + "/" + item.path().filename().string();
                folders.push_back(name);
                if (depth < 4) walk(item.path(), name, depth + 1);
            }
        };
        walk(root, "", 1);
        std::sort(folders.begin(), folders.end());
    }
    std::lock_guard<std::mutex> guard(lock);
    known.root = root; known.folder = folder; known.start = start;
    known.entries = std::move(entries);
    known.folders = std::move(folders);
    known.saves = saved.load();
    changes.fetch_add(1, std::memory_order_release);
}

const char* stock_temp_data() { return temp_data; }
std::string mpc_data_folder(const std::string& project) { return data_folder_of(project); }

} // namespace melodee
