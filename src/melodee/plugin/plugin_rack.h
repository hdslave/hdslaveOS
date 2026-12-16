// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Kerem Kilic (Ellic Studio)
#pragma once
#include "melodee/model/project.h"
#include "melodee/plugin/plugin_files.h"
#include "melodee/plugin/plugin_panel.h"
#include "melodee/plugin/plugin_screen.h"
#include "melodee/plugin/plugin_sleep.h"
#include "melodee/plugin/plugin_watch.h"
#include <array>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

// Melodee's plug-ins (docs/MELODEE.md, Plug-ins): VST3 bundles, CLAP and VST2
// libraries and Open MPC plug-ins from the card's Melodee/Plugins folder, as PLUGIN
// tracks and as effects in the track, bus and master chains.
//
// The rack follows the project. sync() compares Project::plugins and what uses
// each entry with what is loaded; its own thread then copies a plug-in into
// RAM (the card is mounted noexec), opens it at the device's rate and hands it
// to the engine host, which plays it from its next block. A plug-in nothing
// uses any more is let go the same way, and freed here once the audio thread
// hands it back. VST3 plug-ins are made on a JUCE message thread of the
// rack's; CLAP ones on the rack's own thread (plugin/clap_instance.h);
// 32-bit ARM ones run in a bridge process; the no-op GUI libraries some link
// (libGL, libX11...) and the bridge's runtime come out of the binary into
// /run the first time a plug-in loads. Plug-ins keep their presets
// and settings under $HOME, which is read only on the MPC: before one opens,
// $HOME points at Melodee/Plugin Data on the card.
namespace sample_host {
class CompanionHost;
} // namespace sample_host

namespace melodee {

// Where the rack copies plug-ins to run from (RAM, /run on the MPC; MELODEE_PLUGIN_STAGE's folder, made absolute, for a
// test run or the screen tool). Any thread.
std::string plugin_stage_folder();

class EngineHost;
class PluginHandle;
using sample_host::CompanionHost;
struct PluginSkin;

using PluginStates = std::array<std::vector<uint8_t>, max_plugins>;

// What a companion screen (plugin/companion_screen.h) asked of its plug-in, for the MIDI thread to make: a parameter
// (its index, `value` 0..1) or a program (its number in the plug-in). `generation`: the entry's when it was asked, so
// one asked of a plug-in since replaced is dropped.
struct ScreenRequest {
    uint8_t entry = no_plugin;
    uint32_t generation = 0;
    bool program = false;
    int index = 0;
    float value = 0;
};

// Heap freed back to the system (after a plug-in is freed; freeze plan F2d). Not on the audio thread.
void give_back_memory();
// JUCE's message thread for VST3 plug-ins started now (it lasts while any rack does), so a print host's rack does not
// start it among its own threads (shell/print_engine.cpp).
void start_plugin_messages();

class PluginRack {
public:
    // `stage`: put before its plug-ins' folder names under the stage root, so two racks (the live one and a print
    // host's, shell/print_engine.h) never copy into the same folder.
    explicit PluginRack(EngineHost& host, std::string stage = "", bool ring_print = false);
    ~PluginRack(); // after the audio has stopped: frees every plug-in
    PluginRack(const PluginRack&) = delete;
    PluginRack& operator=(const PluginRack&) = delete;

    // MIDI thread: load what the project uses and is not loaded, let go of what
    // it no longer uses; at a new device rate, everything again (keeping its
    // state). Cheap when nothing changed. Freeze plan F2d: `asleep`, a bit a
    // deep-frozen track: an entry used by those tracks alone is not loaded, or
    // is let go with its state kept as it was (saved with the project
    // untouched), and loads with that state once its track wakes.
    void sync(const Project& project, uint32_t asleep = 0);
    bool asleep(unsigned entry) const;
    // A project's file was read: the states it carried, each used the next
    // time its entry loads (sync() right after).
    void set_states(PluginStates states);
    // Saving: each entry's state as it is now (a plug-in still loading: what
    // it will load with; one that gives none now, a dead bridge's: the last
    // it gave). Any thread but audio.
    PluginStates states();
    // A copy of `entry` onto `copy` (a track copy): the same plug-in and state.
    void clone(unsigned entry, unsigned copy);
    // The same plug-in opened again at the next sync() (picked again after it failed or stopped working), with the
    // state it last had. The live rack also does it by itself for a plug-in whose file on the card changed
    // (plugin/plugin_watch.h), and for a CLAP plug-in that asked with request_restart(); reload_notice() then gives
    // its name, once ("" none).
    void reload(unsigned entry);
    std::string reload_notice();
    // One entry's state as it is now, as states() gives it.
    std::vector<uint8_t> state(unsigned entry);
    // Whether sync() named a plug-in for `entry` (loaded, loading, failed or asleep): what an edit that no longer uses it
    // lets go of at the next sync() (Context::keep_let_go).
    bool holds(unsigned entry) const;
    // Undo or redo of a plug-in replaced (shell/plugin_jobs.cpp): the entry opened again at the next sync() with
    // `state`, whichever plug-in the project names for it then.
    void restore(unsigned entry, std::vector<uint8_t> state);

    // MIDI thread: the panel for `entry` with row `row` of its parameters on
    // K1-K3; a parameter by its place among the shown ones, 0..plugin_param_max.
    void panel(unsigned entry, unsigned row, PluginPanel& out) const;
    void set_param(unsigned entry, unsigned shown, int value);
    // A plug-in's own screen (plugin/plugin_screen.h). MIDI thread: screen_view() each tick, the page in view (entry
    // no_plugin: none); screen_input() an input on that page, handed to the plug-in by the screen thread;
    // set_screen_param() a value for the parameter its screen puts on K`k`. screen_picture(): the newest picture of
    // the screen in view, null none (any thread). panel() gives `screen` once the plug-in has drawn and named K1-K3.
    void screen_view(const ScreenView& view);
    void screen_input(unsigned entry, const ScreenInput& input);
    // The printed buttons the page of `entry`'s screen takes now (screen_key_mute, screen_key_erase), and whether it
    // takes Back and the knobs (screen_key_back, screen_key_knobs); 0 none. Any thread.
    uint8_t screen_keys(unsigned entry) const;
    bool set_screen_param(const PluginPanel& panel, unsigned k, int value, bool relative); // false when its card went stale
    // An instrument bypassed (the Move's Mute + push on its module, as Schwung's bypass): it still takes its notes and
    // plays, so a tail rings on and nothing jumps when it comes back, but none of it is heard. Not kept with the
    // project. Any thread but audio.
    void set_unheard(unsigned entry, bool on);
    bool unheard(unsigned entry) const;
    // The entries (a bit each) whose page Back reached at its top since the last call (ScreenKey::Back unused): the
    // shell leaves that page if it is still in view.
    uint32_t take_screens_left();
    // What the pages asked of the host since the last call (ScreenAction: a Schwung module's Swap, Remove, Auto
    // Sample), each with its entry, oldest first; for the shell to do (MIDI thread).
    void take_screen_actions(std::vector<std::pair<unsigned, ScreenAction>>& out);
    // Issue 99: the pad colours `entry` set (pad 1 first, 0xRRGGBB, 0 dark); false while it leaves the pads to
    // Melodee, or it is not open. Any thread.
    bool screen_pads(unsigned entry, std::array<uint32_t, 16>& out) const;
    ScreenPicturePtr screen_picture() const;
    // Companion screens (plugin/companion_screen.h, sdk/sample-plugin-sdk/include/sample_companion.h). MIDI thread:
    // take_screen_requests() what the screens asked for since, to make as a pot turn does; set_param_index() one
    // parameter by its index in the plug-in (a companion's edit, 0..plugin_param_max) while the entry is still on
    // `generation`; screen_notice() the name of a companion whose screen stopped, once ("" none; why: in the log).
    // screens() for `status`: entry:folder:state each, comma separated.
    void take_screen_requests(std::vector<ScreenRequest>& out);
    void set_param_index(unsigned entry, uint32_t generation, int index, int value);
    uint32_t live_generation(unsigned entry) const; // the generation the entry's plug-in was loaded on, 0 none
    // Every parameter's value 0..1 now (false: not open), and one's value as the plug-in shows it ("" none). Any
    // thread but audio.
    bool param_values(unsigned entry, std::vector<float>& out) const;
    std::string param_text(unsigned entry, int index) const;
    std::string screen_notice();
    std::string screens() const;
    // Its skin (plugin/plugin_skin.h), null none; loaded with it and never changed after. Any thread.
    std::shared_ptr<const PluginSkin> skin(unsigned entry) const;
    // PRESETS: the plug-in's named programs, and one of them picked (by its
    // number in the plug-in), switched to on the rack's thread. Picking the
    // one it is on loads it again (edits since are dropped). A CLAP plug-in's
    // presets are files: listed once the rack has looked for them (`finding`).
    PluginPrograms programs(unsigned entry) const;
    void select_program(unsigned entry, int program);
    // The name sheet binds the instrument generation so a project change cannot target another synth.
    uint32_t preset_generation(unsigned entry) const;
    void save_user_preset(unsigned entry, uint32_t generation, const std::string& name);
    void load_user_preset(unsigned entry, const std::string& name);
    struct PresetResult {
        unsigned entry;
        uint32_t generation, selection;
        bool saving;
        std::string name, error;
        std::vector<uint8_t> state; // a completed read, restored on the MIDI thread like project state
    };
    bool take_preset_result(PresetResult& result);
    // hdslaveOS: find moved files (shell/file_finder.h). A plug-in not at the path its project names, found elsewhere
    // on the card (`to`: the project's path follows it, the plug-in opened with its saved state) or not (`to` empty:
    // "Not on the card", and a notice). MIDI thread.
    struct FileNote { unsigned entry = 0; std::string from, to; };
    bool take_file_note(FileNote& note);
    PluginStatus status(unsigned entry) const;
    bool idling(unsigned entry) const; // last render skipped as silent (plugin/idle_gate.h)
    int instrument(unsigned entry) const; // 1, 0, or -1 while not known
    // A drum plug-in's voices (plugin/drum_map.h) on `entry`; none for any other.
    void drum_voices(unsigned entry, DrumVoices& out) const;

    // The picker. set_card(): the card's top folder ("" none), from the sample
    // library; the picker starts in its Plugins folder and goes up as far as
    // the card's top, so a plug-in anywhere on the card can be picked.
    void set_card(const std::string& top);
    // "" the Plugins folder itself. With `row` (a listed plug-in's path, and its id in a bundle of several, or the
    // folder a listing goes up from), the listing's came_from is where that row is now. A folder no longer there
    // lists the Plugins folder. Returns the request's number, which the listing made for it carries (View::request),
    // so a listing made before it is told apart. relist(): the folder asked for last, listed again (the card
    // changed under it), whether or not that listing is in yet.
    uint32_t browse(const std::string& folder, const std::string& row = {}, int32_t row_id = 0);
    uint32_t relist(const std::string& row = {}, int32_t row_id = 0);
    // Whether the picker is open (the shell, each tick): only then do listed plug-ins whose kind a listing left for
    // later get opened once the rack is idle.
    void set_browsing(bool open) { browsing.store(open, std::memory_order_relaxed); }
    using View = PluginListing; // plugin/plugin_files.h
    View view() const;
    unsigned changes() const { return change_count.load(std::memory_order_acquire); } // the view or a status moved
    // The web page installed, replaced or deleted something on the card (any thread). What opening a plug-in found is
    // forgotten for one gone or changed since, and card_changes() counts up: an open picker lists again.
    void card_changed();
    unsigned card_changes() const { return card_count.load(std::memory_order_acquire); }
    // For `status`: each entry in use as entry:state:name:format:load (tenths of a percent), comma separated,
    // with :dropped-N after the load when events for it had nowhere to go.
    std::string summary() const;
    // About (round 2): how many plug-ins are loaded and running, and their share of the audio time together.
    struct Usage { unsigned loaded = 0; float load = 0; };
    Usage usage() const;

private:
    struct Entry : PluginPlan {           // its bookkeeping (plugin/plugin_sleep.h), and:
        PluginHandle* live = nullptr;     // offered to the host (owned in `handles`)
        // `live` is this entry's own plug-in, its state the entry's: false once set_states() (another project) or
        // restore() (an undo) has given the entry a state, until the plug-in loaded with it is in place (load()).
        bool live_own = false;
        bool transport = true;            // the project's TRANSPORT for it (PluginRef::transport), for the next one too
        bool unheard = false;             // an instrument bypassed (set_unheard()), for the next one too
        std::string preset;               // the preset picked last (PluginRef::preset), named again when it reopens
        uint32_t selection = 0;           // invalidates a pending user preset read when a later program is picked
        std::string error;
        PluginFile file;
        // Let go because nothing uses it now (its track cleared or copied over, its effect taken out): which plug-in
        // it was and its state then, given back if that plug-in comes back here with no state of its own (an undo).
        // Never saved with the project (states()); another plug-in here, a restore() or a new project drops it.
        std::string parked_path;
        int32_t parked_id = 0;
        std::vector<uint8_t> parked;
        // hdslaveOS: find moved files: the project's path for it while `path` is where it was found instead, until
        // the project names that (sync() takes the one for the other, so nothing loads again); and the path last said
        // to be missing (a notice once, not at each load of it).
        std::string moved_from, missing_said;
        FileWatch watch;                  // its file on the card, as it was opened (plugin/plugin_watch.h)
        uint32_t ready_at = 0;            // when it last opened (rack_ms()), for restart_allowed()
    };
    struct PatchWrite;
    struct Job {
        enum class Kind : uint8_t { Load, Unload, Browse, Probe, Program, Sleep, Presets, SavePatch, LoadPatch } kind = Kind::Browse;
        unsigned entry = 0;
        uint32_t generation = 0;
        std::string path;
        double rate = 0;
        int32_t id = 0;
        std::string row {}; // Browse: the row to find again (browse())
        uint32_t selection = 0;
        std::shared_ptr<const PatchWrite> patch {};
    };
    void run();                                     // the rack's thread
    void load(const Job& job);
    void unload(unsigned entry, uint32_t generation);
    void sleep(unsigned entry, uint32_t generation); // freeze plan F2d: its state taken, then let go as unload() does
    void switch_program(unsigned entry, uint32_t generation, int program);
    void user_preset(const Job& job);
    void find_presets(unsigned entry, uint32_t generation); // a CLAP plug-in's, once it plays
    std::string use_plugin_home();                  // before a plug-in opens: $HOME on the card; it ("" no card)
    void list(const std::string& folder, const std::string& row, int32_t row_id, uint32_t request); // `row` as in browse()
    void probe_listed();                            // instrument or effect, for listed plug-ins not known yet
    void free_retired();                            // plug-ins the audio thread has handed back
    void watch_files();                             // plug-ins whose file changed: opened again (live rack only)
    void restart(PluginHandle* handle);             // a CLAP plug-in's request_restart(): opened again
    void idle_plugins();                            // CLAP plug-ins' main-thread requests
    void write_page_problems(const std::string& top); // the page files' problems on the card (plugin/page_file.h)
    void write_screen_problems(const std::string& top); // the companion screens' (plugin/companion_package.h)
    void find_companion(PluginHandle& handle, const PluginFile& file, const std::string& top, const std::string& stage);
    void destroy(PluginHandle* handle);
    std::vector<uint8_t> kept_state(Entry& e); // under `lock`: each good read kept as the entry's state
    void screen_run();                              // the screen thread: draws the screen in view
    bool offer(unsigned entry, PluginHandle* handle);
    void push(Job job);
    void changed() { change_count.fetch_add(1, std::memory_order_acq_rel); }
    bool referenced(const Project& project, unsigned entry) const;

    EngineHost& host;
    mutable std::mutex lock;                        // everything below but the thread
    std::array<Entry, max_plugins> entries {};
    std::vector<std::unique_ptr<PluginHandle>> handles; // live ones and those the audio thread still holds
    std::vector<PluginHandle*> retiring;            // offered away: freed once the host gives them back
    std::vector<std::pair<unsigned, PluginHandle*>> unoffered; // offers the host's queue had no room for yet
    std::deque<Job> jobs;
    std::deque<PresetResult> preset_results;
    std::deque<FileNote> file_notes; // hdslaveOS: find moved files, under `lock`
    std::condition_variable wake;
    bool stopping = false;
    std::string card_top, root, folder;
    View shown;
    std::string asked_folder;   // the folder browse() asked for last
    uint32_t browse_count = 0;  // browse() and relist() requests made
    // What opening a plug-in once found: its own name, instrument or effect, and every plug-in a bundle holds.
    struct Class { int32_t id = 0; std::string name; int8_t instrument = 0; };
    // `time`: the file's or the folder's own when it was opened (card_changed() forgets it once that moves).
    struct Known { std::string path, name; int8_t instrument = 0; std::vector<Class> classes; std::filesystem::file_time_type time {}; };
    std::vector<Known> known;
    Known probe(const PluginFile& file);            // opens it just long enough to ask
    // Page files that could not be used, by file, and what was last written of them (rack's thread only).
    std::map<std::string, std::vector<std::string>> page_problems;
    std::string page_problems_written;
    std::string stage_tag;
    const bool ring_print;
    uint32_t stage_count = 0;
    std::atomic<unsigned> change_count {0}, card_count {0};
    std::atomic<bool> browsing {false}; // set_browsing()
    std::thread thread;
    // The screen thread's: what the MIDI thread told it and the newest picture (under `screen_lock`, never held while
    // `lock` is taken); `screen_calls` held while it calls into a plug-in, so destroy() frees none meanwhile.
    mutable std::mutex screen_lock;
    std::condition_variable screen_wake;
    bool screen_stop = false, screen_poked = false;
    ScreenView screen_now;
    std::atomic<uint64_t> screen_revision {0}; // inputs and page changes the controls must have caught up with
    std::array<uint64_t, max_plugins> screen_given {}; // inputs handed to each entry's screen so far
    // A pot turned on a screen's page just come into view again, before the screen thread asked the screen its three:
    // the entry and generation, where it was turned to (0..plugin_param_max), the card's value it was turned from, and
    // whether as a relative turn. Under `lock`; given by give_held_pots().
    // And the page it was turned on (screen_pages when it was held): given only while that page is the one in view.
    struct HeldPot { int entry = -1; uint32_t generation = 0; int value = 0, card = 0; bool relative = false; uint64_t page = 0; };
    std::array<HeldPot, 3> held_pots {};
    uint64_t screen_pages = 0; // under `screen_lock`: one more for each page in view another (its entry or area)
    void give_held_pots(PluginHandle& h, unsigned entry, uint64_t page, const std::array<int, 3>& controls);
    std::deque<std::pair<unsigned, ScreenInput>> screen_inputs;
    uint32_t screen_left = 0; // a bit an entry: Back unused at its page's top (take_screens_left())
    std::vector<std::pair<unsigned, ScreenAction>> screen_actions; // asked by the pages (take_screen_actions())
    ScreenPicturePtr screen_latest;
    std::mutex screen_calls;
    // The companion screens' process (plugin/companion_host.h), used under `screen_calls` only; a session number for
    // each screen made (rack's thread); folders whose screen stopped this run, not tried again, and why screens
    // stopped, for the shell's notice (under `lock`); problems by folder, as written (rack's thread).
    std::unique_ptr<CompanionHost> companions;
    uint32_t companion_sessions = 0;
    std::set<std::string> companion_stopped;
    std::vector<std::string> screen_notices;
    std::vector<std::string> reload_notices;        // plug-ins opened again as their file changed (under `lock`)
    uint32_t watch_last = 0;                        // when watch_files() last looked (rack's thread)
    std::map<std::string, std::vector<std::string>> screen_problems;
    std::string screen_problems_written;
    std::thread screen_thread;
};

} // namespace melodee
