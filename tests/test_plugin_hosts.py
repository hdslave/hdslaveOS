# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Kerem Kilic (Ellic Studio)
"""Melodee's plug-in hosts against fixture plug-ins, linked with the objects
make built: the CLAP host (tests/clap_host.cpp), the VST2 host
(tests/vst2_host.cpp), JUCE's LV2 host as the rack uses it
(tests/lv2_host.cpp) and the rack with a plug-in in a MIDI FX slot
and a Schwung module from the card (tests/plugin_rack.cpp). Runs where
those objects are: aarch64 Linux (./build.sh)."""
import itertools
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from sources import ARCHIVE  # noqa: E402
OBJ = ROOT / "build/obj"
OBJECTS = ["melodee/plugin/plugin_files.o", "juce_core.o", "juce_core_CompilationTime.o", "juce_core_zlib.o",
           "juce_events.o", "juce_audio_basics.o", "juce_audio_processors_headless.o",
           "juce_audio_processors_headless_lv2_libs.o"]
LV2_SDK = "build/deps/JUCE/modules/juce_audio_processors_headless/format_types/LV2_SDK"
INCLUDES = ["src", "core/src", "base/src", "build/deps/JUCE/modules", "build/deps/clap/include", "sdk/melodee-screen",
            "sdk/sample-plugin-sdk/include", "sdk/sample-plugin-sdk/host/include"]
DEFINES = ["-DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1", "-DJUCE_STANDALONE_APPLICATION=1", "-DJUCE_USE_CURL=0",
           "-DJUCE_WEB_BROWSER=0", "-DNDEBUG", "-DJUCE_PLUGINHOST_VST3=1", "-DJUCE_PLUGINHOST_LV2=1"]
FLAGS = ["-std=c++17", "-O2", "-pthread", "-Wall", "-Wextra", "-Werror", *["-I" + str(ROOT / i) for i in INCLUDES],
         "-isystem", str(ROOT / LV2_SDK / "lv2"), *DEFINES]  # the LV2 headers as JUCE ships them: their warnings are not ours


def build_clap(path):
    subprocess.run([os.environ.get("CXX", "g++"), *FLAGS, "-shared", "-fPIC",
                    str(ROOT / "tests/clap_fixture.cpp"), "-o", str(path)], check=True)


def build_lv2(bundle):
    bundle.mkdir()
    for name in ("manifest.ttl", "tone.ttl", "presets.ttl"):
        shutil.copy(ROOT / "tests/lv2_fixture" / name, bundle / name)
    # The LV2 atom macros, expanded in the fixture's own code, trigger -Wparentheses.
    subprocess.run([os.environ.get("CXX", "g++"), *FLAGS, "-Wno-parentheses", "-shared", "-fPIC",
                    str(ROOT / "tests/lv2_fixture/tone.cpp"), "-o", str(bundle / "tone.so")], check=True)


def compile_and_run(test, temp, plugin, host_source, expected, libraries=()):
    cxx = os.environ.get("CXX", "g++")
    host = Path(temp) / "host"
    subprocess.run([cxx, *FLAGS, str(ROOT / host_source), str(ARCHIVE),
                    *libraries, "-ldl", "-pthread", "-lrt", "-o", str(host)], check=True)
    result = subprocess.run([str(host), *map(str, plugin if isinstance(plugin, list) else [plugin])], capture_output=True, text=True, timeout=600,
                            env={**os.environ, "HOME": temp})
    test.assertEqual(result.returncode, 0, result.stderr)
    test.assertIn(expected, result.stdout)


class IdleGateTests(unittest.TestCase):
    def test_idle_gate(self):
        with tempfile.TemporaryDirectory() as temp:
            exe = Path(temp) / "idle_gate"
            subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                            "-I" + str(ROOT / "src"), str(ROOT / "tests/idle_gate.cpp"), "-o", str(exe)], check=True)
            result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("idle ok", result.stdout)


@unittest.skipUnless(platform.system() == "Linux" and platform.machine() == "aarch64"
                     and ARCHIVE.is_file(),
                     "needs make's aarch64 objects")
class PluginHostTests(unittest.TestCase):
    def test_idle_gate(self):
        with tempfile.TemporaryDirectory() as temp:
            host = Path(temp) / "idle_gate"
            subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
                            "-I" + str(ROOT / "src"), str(ROOT / "tests/idle_gate.cpp"), "-o", str(host)], check=True)
            result = subprocess.run([str(host)], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("idle ok", result.stdout)

    def test_clap_host_against_fixture(self):
        with tempfile.TemporaryDirectory() as temp:
            plugin = Path(temp) / "Test.clap"
            build_clap(plugin)
            compile_and_run(self, temp, plugin, "tests/clap_host.cpp", "clap ok")

    def test_user_preset_across_projects_and_sampler_shortcuts(self):
        subprocess.run(["make", "-s", "build/test-user-presets"], cwd=ROOT, check=True)
        with tempfile.TemporaryDirectory() as temp:
            card = Path(temp) / "card"
            plugin = card / "Melodee/Plugins/Test.clap"
            plugin.parent.mkdir(parents=True)
            build_clap(plugin)
            for mode in ("save", "load", "fxsave", "fxload"):
                subprocess.run([str(ROOT / "build/test-user-presets"), str(card), str(plugin), mode],
                               check=True, timeout=300, env={**os.environ, "MELODEE_PLUGIN_STAGE": str(Path(temp) / "stage")})

    def test_rack_level_behaviours(self):
        subprocess.run(["make", "-s", "build/test-user-presets"], cwd=ROOT, check=True)
        with tempfile.TemporaryDirectory() as temp:
            card = Path(temp) / "card"
            plugins = card / "Melodee/Plugins"
            plugins.mkdir(parents=True)
            clap, lv2 = plugins / "Test.clap", plugins / "Tone.lv2"
            build_clap(clap)
            build_lv2(lv2)
            for plugin, mode in ((clap, "failsave"), (clap, "dead-state"), (clap, "mono"), (clap, "ringtail"), (clap, "dynamic-ring"),
                                 (clap, "native-ring"), (lv2, "lv2wake")):
                with self.subTest(mode=mode):
                    subprocess.run([str(ROOT / "build/test-user-presets"), str(card), str(plugin), mode],
                                   check=True, timeout=300, env={**os.environ, "MELODEE_PLUGIN_STAGE": str(Path(temp) / "stage")})

    def test_freeze_playback_matches_wavs_or_reports_insufficient_memory(self):
        subprocess.run(["make", "-s", "build/test-user-presets"], cwd=ROOT, check=True)
        with tempfile.TemporaryDirectory() as temp:
            card = Path(temp) / "card"
            plugin = card / "Melodee/Plugins/Test.clap"
            plugin.parent.mkdir(parents=True)
            build_clap(plugin)
            env = {**os.environ, "MELODEE_PLUGIN_STAGE": str(Path(temp) / "stage")}
            for rate, count, mib in itertools.product((44100, 48000, 96000), (1, 4, 8, 12, 16), (4, 8, 64)):
                with self.subTest(rate=rate, patterns=count, locked_mib=mib):
                    subprocess.run([str(ROOT / "build/test-user-presets"), str(card), str(plugin), "ring-freeze",
                                    str(count), str(rate), str(mib)], check=True, timeout=300, env=env)

    def run_rack_fixture(self, mode):
        subprocess.run(["make", "-s", "build/test-user-presets"], cwd=ROOT, check=True)
        with tempfile.TemporaryDirectory() as temp:
            card = Path(temp) / "card"
            plugin = card / "Melodee/Plugins/Test.clap"
            plugin.parent.mkdir(parents=True)
            build_clap(plugin)
            subprocess.run([str(ROOT / "build/test-user-presets"), str(card), str(plugin), mode],
                           check=True, timeout=300, env={**os.environ, "MELODEE_PLUGIN_STAGE": str(Path(temp) / "stage")})

    def test_knob_takeover_on_plugin_screen_changes(self):
        for mode in ("knob-scaled", "knob-pickup", "knob-instant"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_minus_plus_walk_a_plugins_presets_on_stage(self):
        for mode in ("preset-keys", "face-keys", "broken-keys"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_picker_loads_over_a_used_track_only_after_asking(self):
        self.run_rack_fixture("picker-track")

    def test_picker_acts_on_the_row_it_draws(self):
        self.run_rack_fixture("picker-rows")

    def test_the_picker_closed_stops_asking_plugins_their_kind(self):
        self.run_rack_fixture("probe-closed")

    def test_undo_brings_a_dropped_plugin_back_with_its_state(self):
        self.run_rack_fixture("undo-state")

    def test_minus_plus_and_the_wheel_on_panel_never_load_a_preset(self):
        self.run_rack_fixture("panel-lag")

    def test_a_pot_turned_as_a_page_returns_turns_what_its_screen_names_now(self):
        for mode in ("screen-mode", "screen-held", "screen-late"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_presets_list_follows_a_copied_tracks_own_plugin(self):
        self.run_rack_fixture("copy-presets")

    def test_presets_list_follows_a_copy_given_its_entry_later(self):
        self.run_rack_fixture("copy-presets-late")

    def test_a_sleeping_plugin_is_run_after_a_preset_load(self):
        self.run_rack_fixture("load-wake")

    def test_a_plugin_effect_picked_into_an_empty_slot_is_one_undo_step(self):
        self.run_rack_fixture("effect-undo")

    def test_a_value_set_while_its_slot_is_bypassed_is_saved(self):
        self.run_rack_fixture("bypassed-turn")

    def test_a_value_set_as_the_plugin_opens_again_is_kept(self):
        self.run_rack_fixture("reopen-turn")

    def test_an_effects_full_page_goes_with_its_track_or_its_effect(self):
        self.run_rack_fixture("effect-page")

    def test_a_user_preset_picked_is_one_undo_step(self):
        self.run_rack_fixture("undo-user-preset")

    def test_a_companion_screens_program_pick_asks_on_a_frozen_track(self):
        self.run_rack_fixture("companion-frozen")

    def test_presets_list_asks_before_changing_a_frozen_tracks_sound(self):
        self.run_rack_fixture("presets-frozen")

    def test_a_preset_turned_on_stage_lands_before_an_effects_list_opens(self):
        self.run_rack_fixture("turn-effect")

    def test_a_plugin_let_go_or_woken_before_its_freeze_sleep_keeps_its_state(self):
        self.run_rack_fixture("freeze-race")

    def test_a_transport_off_plugin_wakes_only_when_its_transport_is_switched(self):
        self.run_rack_fixture("transport-off")

    def test_a_sleeping_plugin_sleeps_on_while_the_song_plays_unchanged(self):
        self.run_rack_fixture("transport-steady")

    def test_sleeping_plugins_hear_play_stop_and_a_jump(self):
        self.run_rack_fixture("transport-wake")

    def test_samples_browser_acts_on_the_rows_it_draws(self):
        self.run_rack_fixture("samples-rows")

    def test_name_sheet_saves_what_it_was_opened_for(self):
        self.run_rack_fixture("name-target")

    def test_a_copy_with_every_entry_in_use_keeps_the_undo_history(self):
        self.run_rack_fixture("copy-full")

    def test_a_shared_plugin_asks_for_a_frozen_track_it_plays_on(self):
        self.run_rack_fixture("shared-frozen")

    def test_a_plugin_no_frozen_print_holds_never_asks(self):
        self.run_rack_fixture("frozen-elsewhere")

    def test_rack_fixtures_run_side_by_side(self):
        """Modes at once, each run with a plug-in stage of its own: none removes or rewrites the plug-in support
        libraries another has loaded (they shared one folder, and runs side by side died or could not open plug-ins)."""
        subprocess.run(["make", "-s", "build/test-user-presets"], cwd=ROOT, check=True)
        modes = ("shared-frozen", "frozen-elsewhere", "panel-lag", "transport-wake", "presets-frozen", "copy-presets")
        with tempfile.TemporaryDirectory() as temp:
            built = Path(temp) / "Test.clap"
            build_clap(built)
            runs = []
            for n, mode in enumerate(modes):
                card = Path(temp) / str(n) / "card"
                plugin = card / "Melodee/Plugins/Test.clap"
                plugin.parent.mkdir(parents=True)
                shutil.copy(built, plugin)
                runs.append((mode, subprocess.Popen([str(ROOT / "build/test-user-presets"), str(card), str(plugin), mode],
                                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                                    env={**os.environ, "MELODEE_PLUGIN_STAGE": str(Path(temp) / str(n) / "stage")})))
            for mode, run in runs:
                out, _ = run.communicate(timeout=300)
                with self.subTest(mode=mode):
                    self.assertEqual(run.returncode, 0, out.decode(errors="replace")[-2000:])

    def test_a_plugin_opens_over_copies_an_earlier_process_left_in_the_stage(self):
        """An MPC plug-in folder with a folder of skins: an earlier process that ended without removing its copies (killed,
        or gone with _Exit) left them under the names this one uses, the skins linked. The plug-in opens all the same
        (it failed with "Could not copy: File exists")."""
        subprocess.run(["make", "-s", "build/test-user-presets"], cwd=ROOT, check=True)
        with tempfile.TemporaryDirectory() as temp:
            card = Path(temp) / "card"
            folder = card / "Melodee/Plugins/Test VST"
            (folder / "Skins").mkdir(parents=True)
            (folder / "Skins/knob.png").write_bytes(b"png")
            (folder / "plugin-meta.xml").write_text('<PLUGIN name="Test VST" file="Test.so" isInstrument="1"/>\n')
            subprocess.run([os.environ.get("CXX", "g++"), *FLAGS, "-shared", "-fPIC",
                            str(ROOT / "tests/vst2_fixture.cpp"), "-o", str(folder / "Test.so")], check=True)
            result = subprocess.run([str(ROOT / "build/test-user-presets"), str(card), str(folder), "stale-stage"],
                                    capture_output=True, text=True, timeout=300,
                                    env={**os.environ, "MELODEE_PLUGIN_STAGE": str(Path(temp) / "stage")})
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("stale-stage ok", result.stdout)

    def test_midi_start_while_playing_plays_from_the_top(self):
        self.run_rack_fixture("midi-start")

    def test_an_armed_audio_take_starts_on_a_bar_an_outside_transport_plays_from_its_top(self):
        self.run_rack_fixture("song-take-start")

    def test_a_plugin_reopened_by_itself_and_let_go_before_the_next_sync_comes_back_on_undo(self):
        self.run_rack_fixture("reopen-park")

    def test_a_relative_plugin_stage_unpacks_support_at_an_absolute_path(self):
        for mode in ("relative-stage", "stage-error"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_the_screen_tool_removes_its_stage(self):
        """--melodee-plugin-screen with a rack (a png: step) stages the plug-in in /tmp/melodee-plugin-screen-PID and
        unpacks the plug-in support beside it: it removes both when it is done."""
        melodee = ROOT / "build/melodee"
        # The make that built the objects this class needs (it is skipped without them) builds build/melodee too.
        self.assertTrue(melodee.is_file(), "build/melodee is missing, though make built the plug-in host's objects")
        left = lambda: sorted(p.name for p in Path("/tmp").glob("melodee-plugin-screen-*"))
        with tempfile.TemporaryDirectory() as temp:
            plugin = Path(temp) / "Test.clap"
            build_clap(plugin)
            before = left()
            env = {k: v for k, v in os.environ.items() if k != "MELODEE_PLUGIN_STAGE"}
            result = subprocess.run([str(melodee), "--melodee-plugin-screen", str(plugin), str(Path(temp) / "out"), "png:a"],
                                    capture_output=True, text=True, timeout=120, env={**env, "HOME": temp})
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("MELODEE_PLUGIN_SCREEN a", result.stdout)
            self.assertEqual(left(), before)

    def test_the_picker_shows_a_plugins_artwork(self):
        self.run_rack_fixture("picker-art")

    def test_a_plugin_effects_sidechain_and_stop(self):
        self.run_rack_fixture("sidechain")

    def test_steady_time_counts_the_frames_a_plugin_slept(self):
        for mode in ("steady-sleep", "freeze-steady"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_a_looping_song_tells_plugins_its_loop(self):
        self.run_rack_fixture("song-loop")

    def test_plugin_entries_an_undo_names_are_kept_for_it(self):
        self.run_rack_fixture("undo-entries")

    def test_undo_of_several_steps_at_once_keeps_a_plugins_state(self):
        self.run_rack_fixture("undo-steps")

    def test_stage_presets_shown_in_place_of_panel_has_its_presets(self):
        self.run_rack_fixture("stage-presets")

    def test_presets_list_follows_the_selected_track(self):
        self.run_rack_fixture("presets-track")

    def test_deep_freeze_waits_for_its_pack_to_take_over(self):
        for mode in ("deep-freeze-live", "deep-freeze-replace"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_deep_freeze_keeps_playback_when_tempo_changes_before_the_bar(self):
        for mode in ("deep-freeze-tempo", "deep-freeze-tempo-replace"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_deep_freeze_keeps_playback_when_tempo_changes_during_unload_grace(self):
        self.run_rack_fixture("deep-freeze-unload-grace")

    def test_deep_freeze_keeps_playback_when_tempo_changes_after_unload(self):
        for mode in ("deep-freeze-active-tempo", "deep-freeze-active-lead", "deep-freeze-active-reload-fails"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_deep_freeze_keeps_playback_when_tempo_returns_during_thaw(self):
        self.run_rack_fixture("deep-freeze-active-clock-reverts")

    def test_deep_freeze_remains_audible_when_returning_from_an_empty_pattern(self):
        for mode in ("deep-freeze-empty-new-tempo", "deep-freeze-empty-steady", "deep-freeze-empty-pattern-tempo"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_deep_freeze_remains_audible_when_another_track_leads_the_handoff(self):
        for mode in ("deep-freeze-lead-playing-stale", "deep-freeze-lead-off-stale",
                     "deep-freeze-lead-playing-clock-mismatch", "deep-freeze-lead-off-compatible"):
            with self.subTest(mode=mode):
                self.run_rack_fixture(mode)

    def test_recording_cannot_change_a_pending_freeze_snapshot(self):
        self.run_rack_fixture("freeze-recording")

    def test_a_track_frozen_during_a_take_keeps_what_was_played(self):
        self.run_rack_fixture("freeze-take")

    def test_a_new_sample_rate_keeps_frozen_and_audio_tracks_playing(self):
        self.run_rack_fixture("freeze-rate")

    def test_freeze_replacement_reuses_pins_and_preserves_selection_on_failure(self):
        self.run_rack_fixture("freeze-replace")

    def test_an_older_builds_cut_off_print_is_made_anew_only_when_it_is_frozen_again(self):
        """hdslaveOS: opening a project never touches a print that is there; a freeze that cannot make it keeps it."""
        self.run_rack_fixture("print-again")

    def test_a_print_is_replaced_silenced_or_dropped_by_the_player_alone(self):
        """hdslaveOS: a sample or plug-in gone, a freeze not saved, an export, another rate, a track moved or copied over."""
        for part in ("sample", "unmarked", "plugin", "deep", "partial", "takes", "held", "export", "rate", "tracks",
                     "moved", "older", "carried", "folder", "flush", "own", "named", "race", "late", "saveas"):
            with self.subTest(part=part):
                self.run_rack_fixture("prints-" + part)

    def test_a_card_that_fails_is_told_and_loses_nothing(self):
        """hdslaveOS: a Save As that is not whole or cut off, a take's dates and name, a project left as one is on its way
        (and what is refused then: no longer than that), the Set Overview's pads, a sample's copy."""
        for part in ("short", "cut", "dates", "leaving", "waiting", "pads", "copies", "names", "threads", "stock"):
            with self.subTest(part=part):
                self.run_rack_fixture("prints-" + part)

    def test_prints_at_random_against_a_plain_model(self):
        """hdslaveOS: what each frozen clip plays and which files are there, through long random runs (tests/print_model.h)."""
        for run in ("5-80", "6-80", "7-80"):
            with self.subTest(run=run):
                self.run_rack_fixture("prints-model-" + run)

    def test_recordings_and_projects_at_random_against_a_plain_model(self):
        """hdslaveOS: which recording each clip plays and which files are there, on a card that fills up, fails and is slow
        (tests/audio_model.h). Each of these runs lost or silenced one, but for the last two: 17 left its message behind, and
        12 records under a number that is taken where a save on its way goes, unless that folder is looked into."""
        for run in ("20-60", "126-60", "14-60", "4-60", "17-60", "12-60"):
            with self.subTest(run=run):
                self.run_rack_fixture("prints-audio-" + run)

    def test_freeze_and_unfreeze_retry_when_the_audio_queue_is_full(self):
        self.run_rack_fixture("freeze-queue")

    def test_transport_freeze(self):
        """Freeze with a plug-in that plays by itself: a pattern without notes frozen, heard once, and unfrozen."""
        subprocess.run(["make", "-s", "build/test-transport-freeze"], cwd=ROOT, check=True)
        with tempfile.TemporaryDirectory() as temp:
            card = Path(temp) / "card"
            sequencer, plain = card / "Melodee/Plugins/Sequencer.clap", card / "Melodee/Plugins/Plain.clap"
            sequencer.parent.mkdir(parents=True)
            for plugin, defines in ((sequencer, ["-DMELODEE_TEST_SEQUENCER"]), (plain, [])):
                subprocess.run([os.environ.get("CXX", "g++"), *FLAGS, *defines, "-shared", "-fPIC",
                                str(ROOT / "tests/clap_fixture.cpp"), "-o", str(plugin)], check=True)
            env = {**os.environ, "MELODEE_PLUGIN_STAGE": str(Path(temp) / "stage")}
            modes = ("freeze", "transport-off", "plain", "deep-stage", "deep-command", "gate", "launch")
            # Where a frozen pattern without notes is not taken for an empty one: the pages and jobs, at one rate.
            pages = ("scene", "song", "song-own", "song-column", "vary", "capture", "deep-sheet", "seq-copy", "gate-pending")
            for rate in (44100, 48000):
                for mode in modes + (pages if rate == 44100 else ()):
                    plugin = plain if mode == "plain" else sequencer
                    with self.subTest(rate=rate, mode=mode):
                        run = subprocess.run([str(ROOT / "build/test-transport-freeze"), str(card), str(plugin), mode, str(rate)],
                                             capture_output=True, text=True, timeout=120, env=env)
                        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                        self.assertIn("transport freeze " + mode + " ok", run.stdout)

    @unittest.skipUnless(shutil.which("zig"), "needs zig")
    def test_clap_host_exits_after_a_static_runtime_plugin(self):
        """A CLAP with zig's static libc++ crashed the host at exit once dlclose unmapped it."""
        with tempfile.TemporaryDirectory() as temp:
            plugin = Path(temp) / "Test.clap"
            subprocess.run(["zig", "c++", "-target", "aarch64-linux-gnu.2.28", "-Wno-nullability-completeness",
                            "-std=c++20", "-O2", "-fPIC", "-DNDEBUG", "-shared",
                            "-I" + str(ROOT / "build/deps/clap/include"), "-I" + str(ROOT / "sdk/melodee-screen"),
                            str(ROOT / "tests/clap_fixture.cpp"), "-o", str(plugin)], check=True)
            compile_and_run(self, temp, plugin, "tests/clap_host.cpp", "clap ok")

    def test_vst2_host_against_fixture(self):
        with tempfile.TemporaryDirectory() as temp:
            plugin = Path(temp) / "Test.so"
            subprocess.run([os.environ.get("CXX", "g++"), *FLAGS, "-shared", "-fPIC",
                            str(ROOT / "tests/vst2_fixture.cpp"), "-o", str(plugin)], check=True)
            compile_and_run(self, temp, plugin, "tests/vst2_host.cpp", "vst2 ok")

    def test_rack_with_a_midi_fx_plugin(self):
        libraries = subprocess.run(["pkg-config", "--libs", "freetype2", "fontconfig"], capture_output=True, text=True, check=True).stdout.split()
        libraries += ["-Wl,--export-dynamic-symbol=schwung_move_info", "-lm"]
        with tempfile.TemporaryDirectory() as temp:
            clap, folder, other = Path(temp) / "Test.clap", Path(temp) / "Notes", Path(temp) / "Test.other"
            folder.mkdir()
            other.touch()
            (Path(temp) / "Synth.other").touch()  # the same, as an instrument
            (folder / "plugin-meta.xml").write_text('<PLUGIN name="Test Notes" file="Notes.so" isInstrument="0"/>')
            for source, library in (("clap_fixture", clap), ("vst2_fixture", folder / "Notes.so")):
                subprocess.run([os.environ.get("CXX", "g++"), *FLAGS, "-shared", "-fPIC",
                                str(ROOT / "tests" / (source + ".cpp")), "-o", str(library)], check=True)
            # The stand-in Schwung synth (tests/schwung/fake_module) and a new build of it, its square half as long.
            schwung = Path(temp) / "schwung"
            schwung.mkdir()
            synth = ROOT / "tests/schwung/fake_module"
            for flags, name in (([], "dsp.so"), (["-DFAKE_PERIOD=50"], "dsp-50.so")):
                subprocess.run([os.environ.get("CC", "cc"), "-O2", "-fPIC", "-shared", *flags, str(synth / "dsp.c"), "-o", str(schwung / name)], check=True)
            (schwung / "module.json").write_bytes((synth / "module.json").read_bytes())
            # A source late to sound (as Radio Garden connecting), and the stand-in effect with an echo a second later.
            subprocess.run([os.environ.get("CC", "cc"), "-O2", "-fPIC", "-shared", "-DFAKE_SOURCE", "-DFAKE_LATE_BLOCKS=400",
                            str(synth / "dsp.c"), "-o", str(schwung / "source-late.so")], check=True)
            subprocess.run([os.environ.get("CC", "cc"), "-O2", "-fPIC", "-shared", "-DFAKE_ECHO_FRAMES=44100",
                            str(ROOT / "tests/schwung/fake_fx/fake-fx.c"), "-o", str(schwung / "echo.so")], check=True)
            # The stand-in MIDI effect (tests/schwung/fake_midi_fx).
            arp = ROOT / "tests/schwung/fake_midi_fx"
            subprocess.run([os.environ.get("CC", "cc"), "-O2", "-fPIC", "-shared", str(arp / "midi_fx.c"), "-o", str(schwung / "midi_fx.so")], check=True)
            (schwung / "midi_fx.json").write_bytes((arp / "module.json").read_bytes())
            with mock.patch.dict(os.environ, MELODEE_PLUGIN_STAGE=temp + "/stage", MELODEE_PLUGIN_HOME=temp + "/home",
                                 MELODEE_SCHWUNG_RUN=temp + "/run"):
                compile_and_run(self, temp, [clap, folder, other, schwung], "tests/plugin_rack.cpp", "rack ok", libraries)

    def test_screen_example(self):
        """The plug-in SDK's Screen Example (its IDs, sample.screen/1 and sampleScreen) builds with both entry points, and
        Melodee draws its page as Edit shows it."""
        example = ROOT / "sdk/sample-plugin-sdk/examples/screen-example"
        melodee = ROOT / "build/melodee"
        with tempfile.TemporaryDirectory() as temp:
            library = Path(temp) / "screen-example.so"
            subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-fPIC", "-shared", "-fvisibility=hidden",
                            "-Wall", "-Wextra", "-Werror", "-I" + str(ROOT / "sdk/sample-plugin-sdk/include"), "-I" + str(ROOT / "build/deps/clap/include"),
                            str(example / "screen_example.cpp"), "-o", str(library)], check=True)
            symbols = subprocess.run(["nm", "-D", "--defined-only", str(library)], capture_output=True, text=True, check=True).stdout
            self.assertIn("clap_entry", symbols)
            self.assertIn("VSTPluginMain", symbols)
            if not melodee.is_file():
                return
            clap = Path(temp) / "screen-example.clap"
            shutil.copy(library, clap)
            for plugin in (clap, library):
                out = Path(temp) / ("png-" + plugin.suffix[1:])
                result = subprocess.run([str(melodee), "--melodee-plugin-screen", str(plugin), str(out),
                                         "wheel:20", "plus", "wheel:-10", "push", "k3:40"],
                                        capture_output=True, text=True, timeout=60, env={**os.environ, "HOME": temp})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("written=6", result.stdout)
                self.assertEqual(len(list(out.glob("*.png"))), 6)

                result = subprocess.run([str(melodee), "--melodee-plugin-screen", str(plugin), str(out),
                                         "strip", "png:chain", "push", "png:panel"],
                                        capture_output=True, text=True, timeout=60, env={**os.environ, "HOME": temp})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("chain screen=1 area=1", result.stdout)
                self.assertIn("panel screen=1 area=0", result.stdout)

    def test_lv2_host_against_fixture(self):
        with tempfile.TemporaryDirectory() as temp:
            bundle = Path(temp) / "Tone.lv2"
            build_lv2(bundle)
            compile_and_run(self, temp, bundle, "tests/lv2_host.cpp", "lv2 ok")


if __name__ == "__main__":
    unittest.main()
