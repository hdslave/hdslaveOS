# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Kerem Kilic (Ellic Studio)
"""A project written as an Ableton Live Set by the built app (core/src/melodee/shell/live_export.h), then read back."""
import gzip
from pathlib import Path
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET

from test_mpc_project import BINARY, instrument, note, project, wav, write
from test_mpc3_export import float_wav


def live_set(path):
    """A Live Set's XML: the .als is gzip around it."""
    return ET.fromstring(gzip.decompress(Path(path).read_bytes()))


def value(node, path):
    """The Value of the element at `path` ("Name/EffectiveName") under `node`."""
    found = node.find(path)
    return None if found is None else found.get("Value")


def name_of(track):
    return value(track, "Name/EffectiveName")


def slots(track):
    """A track's Session View clip slots, one a scene."""
    return track.findall("DeviceChain/MainSequencer/ClipSlotList/ClipSlot")


def notes(clip):
    """A MIDI clip's notes as (time in beats, key)."""
    out = []
    for key_track in clip.findall("Notes/KeyTracks/KeyTrack"):
        key = int(value(key_track, "MidiKey"))
        out += [(float(n.get("Time")), key) for n in key_track.findall("Notes/MidiNoteEvent")]
    return sorted(out)


@unittest.skipUnless(BINARY.is_file(), "build/melodee is not built")
class LiveExport(unittest.TestCase):
    def run_tool(self, *args):
        return subprocess.run([str(BINARY), *map(str, args)], capture_output=True, text=True, timeout=120)

    def export(self, folder, *changes, pads=None, up=0, more=()):
        """The MPC Sample project of test_mpc_project (a kit of Kick and Snare, 3/4, A1 and A2) as "Beat Project"."""
        source = Path(folder) / "in"
        data = source / "Song_[ProjectData]"
        data.mkdir(parents=True)
        (data / "Kick.wav").write_bytes(wav(44100))
        (data / "Snare.wav").write_bytes(wav(22050))
        song = project(pads or [instrument("Kick.wav", 10, 90, group=2),
                                instrument("Snare.wav", 10, 40, volume=48 / 127, filter_type=3, cutoff=0.5, one_shot=False)])
        for played in song["data"]["sequences"]:  # its notes `up` pads on
            for clips in played["value"]["trackClipMaps"]:
                for clip in clips:
                    for event in clip["value"]["eventList"]["events"]:
                        event["note"]["note"] += up
        first = next(played["value"] for played in song["data"]["sequences"] if played["key"] == 0)
        first["trackClipMaps"][0][0]["value"]["eventList"]["events"] += more  # `more` notes in A1
        path = write(source, "Song", song)
        out = Path(folder) / "out"
        out.mkdir()
        result = self.run_tool("--live-export", path, out, "Beat", *[c.replace("FOLDER", str(folder)) for c in changes])
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return result.stdout, out / "Beat Project"

    def tracks(self, root, tag="MidiTrack"):
        return root.findall("LiveSet/Tracks/" + tag)

    def test_document(self):
        # The kit as a Drum Rack of two Simplers, its two patterns as clips in scenes A1 and A2, the samples copied
        # beside the set and named by their path in it.
        with tempfile.TemporaryDirectory() as folder:
            report, out = self.export(folder)
            self.assertIn("exported tracks=1 clips=2 arranged=0 scenes=2 notes=3 samples=2 missing=0 skipped=0", report)
            root = live_set(out / "Beat.als")
            copied = sorted(p.name for p in (out / "Samples" / "Imported").iterdir())
        self.assertEqual(copied, ["Kick.wav", "Snare.wav"])
        self.assertEqual(root.tag, "Ableton")
        self.assertTrue(root.get("MinorVersion").startswith("12."))
        self.assertEqual(root.get("Creator"), "Melodee")
        tracks = self.tracks(root)
        self.assertEqual([name_of(t) for t in tracks], ["Drum 001"])
        kit = tracks[0]
        self.assertEqual(value(kit, "Color"), "28")  # track 1's Coral as Live's salmon
        self.assertEqual(len(kit.findall(".//DrumGroupDevice")), 1)
        branches = kit.findall(".//DrumBranch")
        self.assertEqual(len(branches), 2)
        # Pad 1 on C1 (Live keeps 128 - the note), its mute group a choke group, one shot; pad 2 gate.
        self.assertEqual([value(b, "BranchInfo/ReceivingNote") for b in branches], ["92", "91"])
        self.assertEqual([value(b, "BranchInfo/ChokeGroup") for b in branches], ["2", "0"])
        simplers = [b.find("DeviceChain/MidiToAudioDeviceChain/Devices/OriginalSimpler") for b in branches]
        self.assertEqual([value(s, "Globals/PlaybackMode") for s in simplers], ["1", "0"])
        kick, snare = (s.find("Player/MultiSampleMap/SampleParts/MultiSamplePart") for s in simplers)
        self.assertEqual(value(kick, "IsActive"), "true")
        self.assertEqual((value(kick, "SampleStart"), value(kick, "SampleEnd")), ("10", "90"))
        # 22.05 kHz: Melodee's 44.1 kHz frames 20..80 are the file's 10..40
        self.assertEqual((value(snare, "SampleStart"), value(snare, "SampleEnd")), ("10", "40"))
        self.assertEqual(value(kick, "SampleRef/FileRef/RelativePath"), "Samples/Imported/Kick.wav")
        self.assertEqual(value(kick, "SampleRef/FileRef/RelativePathType"), "1")
        # Each pattern a clip in the scene of its number, as long as the pattern (7680 ticks: 8 beats).
        self.assertEqual(len(slots(kit)), 2)
        a1, a2 = (s.find("ClipSlot/Value/MidiClip") for s in slots(kit))
        self.assertEqual((value(a1, "Name"), value(a2, "Name")), ("A1", "A2"))
        self.assertEqual(value(a2, "Loop/LoopEnd"), "8")
        self.assertEqual(notes(a1), [(0.0, 37)])
        self.assertEqual(notes(a2), [(0.0, 36), (1.0, 37)])
        # The tempo, 3/4, and each scene at its pattern's tempo.
        self.assertEqual(value(root, "LiveSet/MainTrack/DeviceChain/Mixer/Tempo/Manual"), "72.5")
        self.assertEqual(value(root, "LiveSet/MainTrack/DeviceChain/Mixer/TimeSignature/Manual"), "200")
        scenes = root.findall("LiveSet/Scenes/Scene")
        self.assertEqual([(value(s, "Name"), value(s, "Tempo"), value(s, "IsTempoEnabled")) for s in scenes],
                         [("A1", "105", "true"), ("A2", "72.5", "true")])
        self.assertEqual(root.findall("LiveSet/Tracks/ReturnTrack"), [])

    def test_pitched_pad_track_of_its_own(self):
        # A WAV pad its notes play five semitones up: a track of its own with a Simpler, its notes 60 + their pitch;
        # the Drum Rack keeps the Snare.
        with tempfile.TemporaryDirectory() as folder:
            _, out = self.export(folder, "0.0^5")
            root = live_set(out / "Beat.als")
        tracks = self.tracks(root)
        self.assertEqual([name_of(t) for t in tracks], ["Drum 001", "Drum 001 A01"])
        self.assertEqual(len(tracks[0].findall(".//DrumBranch")), 1)
        self.assertEqual(len(tracks[1].findall("DeviceChain/DeviceChain/Devices/OriginalSimpler")), 1)
        a2 = slots(tracks[1])[1].find("ClipSlot/Value/MidiClip")
        self.assertEqual(notes(a2), [(0.0, 65)])

    def test_instrument_pad_as_sampler(self):
        # An SFZ of two key zones on the Snare's pad, played up: a Sampler of both zones on a track of its own.
        with tempfile.TemporaryDirectory() as folder:
            keys = Path(folder) / "Piano"
            keys.mkdir()
            (keys / "low.wav").write_bytes(wav(44100))
            (keys / "high.wav").write_bytes(wav(48000))
            (keys / "Piano.sfz").write_text("<region> sample=low.wav lokey=0 hikey=59 pitch_keycenter=48\n"
                                            "<region> sample=high.wav lokey=60 hikey=127 pitch_keycenter=72 tune=10 volume=-6\n")
            report, out = self.export(folder, "0.1=FOLDER/Piano/Piano.sfz", "0.1^5")
            self.assertIn("samples=3", report)
            root = live_set(out / "Beat.als")
        tracks = self.tracks(root)
        self.assertEqual([name_of(t) for t in tracks], ["Drum 001", "Drum 001 A02"])
        parts = tracks[1].findall("DeviceChain/DeviceChain/Devices/MultiSampler/Player/MultiSampleMap/SampleParts/MultiSamplePart")
        self.assertEqual([(value(p, "KeyRange/Min"), value(p, "KeyRange/Max"), value(p, "RootKey"), value(p, "Detune")) for p in parts],
                         [("0", "59", "48", "0"), ("60", "127", "72", "10")])
        self.assertAlmostEqual(float(value(parts[1], "Volume")), 10 ** (-6 / 20), places=4)
        a2 = slots(tracks[1])[1].find("ClipSlot/Value/MidiClip")
        self.assertEqual(notes(a2), [(1.0, 65)])

    def test_keygroup_track(self):
        # A KEYGROUP track of one zone: a Simpler over every key, its notes as they are.
        with tempfile.TemporaryDirectory() as folder:
            keys = Path(folder) / "Piano"
            keys.mkdir()
            (keys / "low.wav").write_bytes(wav(44100))
            (keys / "Piano.sfz").write_text("<region> sample=low.wav lokey=0 hikey=127 pitch_keycenter=48\n")
            _, out = self.export(folder, "K:0=FOLDER/Piano/Piano.sfz")
            root = live_set(out / "Beat.als")
        tracks = self.tracks(root)
        self.assertEqual([name_of(t) for t in tracks], ["Drum 001"])
        part = tracks[0].find("DeviceChain/DeviceChain/Devices/OriginalSimpler/Player/MultiSampleMap/SampleParts/MultiSamplePart")
        self.assertEqual((value(part, "KeyRange/Min"), value(part, "KeyRange/Max"), value(part, "RootKey")), ("0", "127", "48"))
        a2 = slots(tracks[0])[1].find("ClipSlot/Value/MidiClip")
        self.assertEqual(notes(a2), [(0.0, 36), (1.0, 37)])

    def test_midi_track(self):
        # A MIDI track: its notes as they are, its program sent by each clip.
        with tempfile.TemporaryDirectory() as folder:
            _, out = self.export(folder, "M:0=5,11")
            root = live_set(out / "Beat.als")
        tracks = self.tracks(root)
        self.assertEqual([name_of(t) for t in tracks], ["MIDI OUT"])
        self.assertEqual(tracks[0].findall("DeviceChain/DeviceChain/Devices/*"), [])
        a2 = slots(tracks[0])[1].find("ClipSlot/Value/MidiClip")
        self.assertEqual(value(a2, "ProgramChange"), "10")  # program 11, stored from 0
        self.assertEqual(notes(a2), [(0.0, 36), (1.0, 37)])

    def test_multi_midi_track(self):
        # hdslaveOS: on Multi each pad plays Middle C on a channel of its own, and a Live track plays one: a track for each
        # channel played, its pad's notes on it. The program goes out on the first channel only, by a clip without its
        # pad's notes too; a clip of another channel without any is left out.
        with tempfile.TemporaryDirectory() as folder:
            report, out = self.export(folder, "M:0=17,11")
            root = live_set(out / "Beat.als")
        self.assertIn("exported tracks=2 clips=4", report)
        tracks = self.tracks(root)
        self.assertEqual([name_of(t) for t in tracks], ["MIDI OUT CH 1", "MIDI OUT CH 2"])
        clips = [[slot.find("ClipSlot/Value/MidiClip") for slot in slots(track)] for track in tracks]
        self.assertEqual([[notes(clip) for clip in track] for track in clips], [[[], [(0.0, 60)]], [[(0.0, 60)], [(1.0, 60)]]])
        self.assertEqual([[value(clip, "ProgramChange") for clip in track] for track in clips], [["10", "10"], ["-1", "-1"]])
        with tempfile.TemporaryDirectory() as folder:  # no program: nothing for the first clip to do on channel 1
            _, out = self.export(folder, "M:0=17,0")
            root = live_set(out / "Beat.als")
        first = [slot.find("ClipSlot/Value/MidiClip") for slot in slots(self.tracks(root)[0])]
        self.assertIsNone(first[0])
        self.assertEqual(notes(first[1]), [(0.0, 60)])

    def test_multi_midi_track_without_a_pad_on_its_first_channel(self):
        # hdslaveOS: its bank and program go out on channel 1 all the same: a track of its own sends them, a clip in each
        # scene without a note. A pattern's own program too; with none there is nothing to send, and no track for it.
        both = [("MIDI OUT CH 3", [[(0.0, 60)]], ["-1"]), ("MIDI OUT CH 4", [[(0.0, 60)], [(1.0, 60)]], ["-1", "-1"])]
        for changes, first in ((("M:0=17,11",), ("MIDI OUT CH 1", [[], []], ["10", "10"])),
                               (("M:0=17,0", "P:0.1=5"), ("MIDI OUT CH 1", [[]], ["4"])),
                               (("M:0=17,0",), None)):
            with self.subTest(changes=changes), tempfile.TemporaryDirectory() as folder:
                _, out = self.export(folder, *changes, up=2)
                seen = []
                for track in self.tracks(live_set(out / "Beat.als")):
                    clips = [clip for clip in (slot.find("ClipSlot/Value/MidiClip") for slot in slots(track)) if clip is not None]
                    seen.append((name_of(track), [notes(clip) for clip in clips], [value(clip, "ProgramChange") for clip in clips]))
                self.assertEqual(seen, ([first] if first else []) + both)

    def test_multi_midi_track_pads_of_two_banks(self):
        # hdslaveOS: A02 and B02 play the same note of the same channel, and a Live clip can't hold two over each other:
        # each ends where the next begins, and of two that begin together the louder is kept, as long as the longer.
        more = [note(0, 53, 0.5, 960), note(480, 53, 0.5, 480), note(1440, 37, 1.0, 960), note(1920, 53, 0.5, 240)]
        for change, track_name, expected in (("M:0=17,0", "MIDI OUT CH 2", [(0.0, 60, 0.5, 127), (0.5, 60, 0.5, 64), (1.5, 60, 0.5, 127), (2.0, 60, 0.25, 64)]),
                                             ("M:0=5,0", "MIDI OUT", [(0.0, 37, 0.25, 127), (0.0, 53, 1.0, 64), (0.5, 53, 0.5, 64), (1.5, 37, 1.0, 127), (2.0, 53, 0.25, 64)])):
            with self.subTest(change=change), tempfile.TemporaryDirectory() as folder:
                _, out = self.export(folder, change, more=more)
                track = next(t for t in self.tracks(live_set(out / "Beat.als")) if name_of(t) == track_name)
                clip = slots(track)[0].find("ClipSlot/Value/MidiClip")
                made = [(float(n.get("Time")), int(value(keys, "MidiKey")), float(n.get("Duration")), int(float(n.get("Velocity"))))
                        for keys in clip.findall("Notes/KeyTracks/KeyTrack") for n in keys.findall("Notes/MidiNoteEvent")]
                self.assertEqual(sorted(made), expected)

    def test_prints_beside_plugin_track(self):
        # A plug-in track: a MIDI track of its notes, no instrument, and an audio track of its prints beside it.
        with tempfile.TemporaryDirectory() as folder:
            prints = Path(folder) / "Song Prints"
            prints.mkdir()
            float_wav(prints / "T02 A1.wav", 48000, 2, 1000)
            report, out = self.export(folder, f"1@0={prints}/T02 A1.wav")
            self.assertIn("samples=3", report)
            root = live_set(out / "Beat.als")
            copied = (out / "Samples" / "Imported" / "Synth Print A1.wav").is_file()
        self.assertTrue(copied)
        self.assertEqual([name_of(t) for t in self.tracks(root)], ["Drum 001", "Synth"])
        audio = self.tracks(root, "AudioTrack")
        self.assertEqual([name_of(t) for t in audio], ["Synth Print"])
        clip = slots(audio[0])[0].find("ClipSlot/Value/AudioClip")
        self.assertEqual(value(clip, "SampleRef/FileRef/RelativePath"), "Samples/Imported/Synth Print A1.wav")
        self.assertEqual(value(clip, "IsWarped"), "true")
        self.assertIsNone(slots(audio[0])[1].find("ClipSlot/Value/AudioClip"))

    def test_audio_track_takes(self):
        # An audio track's take: an audio clip in its pattern's scene, warped to the tempo it was recorded at.
        with tempfile.TemporaryDirectory() as folder:
            takes = Path(folder) / "Song Audio"
            takes.mkdir()
            (takes / "Take 004.wav").write_bytes(wav(48000))
            _, out = self.export(folder, f"A:3.0={takes}/Take 004.wav")
            root = live_set(out / "Beat.als")
            copied = (out / "Samples" / "Imported" / "Take 004.wav").is_file()
        self.assertTrue(copied)
        audio = self.tracks(root, "AudioTrack")
        self.assertEqual([name_of(t) for t in audio], ["Vox"])
        clip = slots(audio[0])[0].find("ClipSlot/Value/AudioClip")
        self.assertEqual(value(clip, "SampleRef/FileRef/RelativePath"), "Samples/Imported/Take 004.wav")
        self.assertEqual(len(clip.findall("WarpMarkers/WarpMarker")), 2)

    def test_song(self):
        # The song in Arrangement View: pattern A2 on the kit's lane for four bars of 3/4, the print from bar 3.
        with tempfile.TemporaryDirectory() as folder:
            prints = Path(folder) / "Song Prints"
            prints.mkdir()
            float_wav(prints / "T02 A1.wav", 44100, 2, 100)
            report, out = self.export(folder, f"1@0={prints}/T02 A1.wav", "S:0.1@0+4", "S:1.0@2+2")
            self.assertIn("arranged=3", report)  # the kit's clip, and the plug-in track's on its MIDI track and its prints
            root = live_set(out / "Beat.als")
        kit = self.tracks(root)[0]
        arranged = kit.findall("DeviceChain/MainSequencer/ClipTimeable/ArrangerAutomation/Events/MidiClip")
        self.assertEqual([(c.get("Time"), value(c, "CurrentEnd"), value(c, "Loop/LoopEnd")) for c in arranged], [("0", "12", "8")])
        audio = self.tracks(root, "AudioTrack")[0]
        printed = audio.findall("DeviceChain/MainSequencer/Sample/ArrangerAutomation/Events/AudioClip")
        self.assertEqual([(c.get("Time"), value(c, "CurrentEnd")) for c in printed], [("6", "12")])

    def test_missing_sample_counted(self):
        with tempfile.TemporaryDirectory() as folder:
            report, _ = self.export(folder, pads=[instrument("Kick.wav", 10, 90), instrument("Gone.wav", 0, 50)])
        self.assertIn("samples=1 missing=1", report)

    def test_nothing_to_export(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "Empty.mldp"
            path.write_bytes(b"")
            result = self.run_tool("--live-export", path, folder, "X")
        self.assertEqual(result.returncode, 1)
        self.assertIn("error=", result.stdout)


if __name__ == "__main__":
    unittest.main()
