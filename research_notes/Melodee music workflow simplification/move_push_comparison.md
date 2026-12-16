# Ableton Move and Push 3 (standalone): press-counted workflow comparison for simplifying Melodee

Scope and conventions used in these notes:
- State as of 2026-12-09. Current Move release: 2.1.5 (2026-11-02); current Move beta: 2.2.0b2 (2026-12-08). Current Push software: Push 2.4.16 / Live 12.4.16 (2026-10-30). Sources: [Move release notes](https://www.ableton.com/en/release-notes/move-1/), [Move beta release notes](https://www.ableton.com/en/release-notes/move-1-beta), [Push 12 release notes](https://ableton.com/en/release-notes/push-12).
- The Move web manual as fetched on 2026-12-09 lags the firmware: it still gives 400 MB of samples per Set (raised to 800 MB in 1.8.0) and has no audio-track section (audio tracks arrived in 2.0.0). Facts taken only from the manual may describe 1.5-1.7 era firmware. [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Press counting: a "press" is one button, pad, step or wheel-click action. A modifier chord (hold Shift, press Step 1) counts as 2 presses. Wheel or encoder turns are listed separately as "turns", not counted as presses. All counts are mine, derived from the cited step descriptions, and are marked "(inferred count)". No source publishes press counts.
- Move hardware for reference: 32 pads in a 4 x 8 grid, 16 step buttons under the pads, 4 track buttons left of the pads, 8 touch-sensitive encoders, 1 clickable jog wheel, a Volume encoder, and dedicated Shift, Note/Session, Sampling, Capture, Record, Play, Loop, Mute, Copy, Delete, Undo, Back, +/- and left/right arrow buttons; 1.3" 128 x 64 white OLED. [Move manual](https://www.ableton.com/en/move/manual/)

## Key question 1: Exact presses for tasks T1-T15 on Move, and Push 3 where notably different

### Takeaway
Move gets most tasks down to 1-4 presses by (a) giving every frequent job its own printed button (Sampling, Capture, Copy, Delete, Mute, Undo, Loop), (b) a "hold the thing, act on it" grammar, and (c) removing whole steps rather than shortening them: no Save (auto-save), no confirm on browse (autoload + Undo), no arm (auto-arm), no scene buttons (swipe), no arrangement. Push 3 does more per task but usually needs a mode button plus display-button selection first.

### Cited Findings

#### T1 New / open Set
- Move, new Set: Set Overview opens at power-on, or hold Shift + press Step 1 from anywhere; press an empty pad, then a track button to land in Note Mode. A new Set comes pre-filled with four random Track Presets (drums, bass, a pad-type sound, a lead or winds sound). 2 presses from power-on, 4 from inside a Set (inferred count). [Move manual](https://www.ableton.com/en/move/manual/)
- Move, open Set: Shift + Step 1, press the Set's pad: 3 presses (inferred count). Up to 32 Sets, one per pad (colour = exists, pulsing = selected, unlit = empty). [Move manual](https://www.ableton.com/en/move/manual/)
- Move, Set housekeeping uses the same modifier grammar: Copy + source pad + target pad copies a Set; Delete + pad, then press again to confirm; Shift + pad opens per-Set options (colour, Cloud). [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes 1.2.0](https://www.ableton.com/en/release-notes/move-1/)
- Push 3, new Set: press Sets, then the display button above "+ New Set" (2 presses), or hold Session + press New (2 presses). Open: Sets, turn jog wheel, press jog wheel (2 presses + turns). [Push manual](https://www.ableton.com/en/push/manual/)
- Push 2.1 (Oct 2024) added "Current Set" in the Sets menu to save the open Set as default or as a template. [Push 12 release notes](https://ableton.com/en/release-notes/push-12)

#### T2 Load a sample onto a pad
- Move: on a drum track press the pad; turn the wheel in Device View to the sample icon; press the wheel to open the browser; turn the wheel. Autoload is on by default, so each item loads as you scroll; Undo reverts the last load. Back closes the browser. About 3 presses + turns (inferred count). With Autoload off, one more wheel press to load. [Move manual](https://www.ableton.com/en/move/manual/)
- Move 1.2.0: pressing an empty pad keeps the browser at its current position, so the next pad can be filled without re-navigating (about 1 press + turns per extra pad, inferred count). [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Move: your own files must first be uploaded through Move Manager in a web browser (WAV/AIF/AIFF up to 100 MB, folders allowed); they appear under User Samples. [Move manual](https://www.ableton.com/en/move/manual/)
- MusicRadar's launch review called adding your own samples to kits "a bit of a hassle". [MusicRadar review, Oct 2024](https://www.musicradar.com/music-tech/daws/for-some-move-might-prove-to-be-a-gamechanger-but-others-will-likely-struggle-to-fit-it-into-their-creative-workflow-ableton-move-review)
- Push 3: tap the pad (or hold Select + pad to choose it silently), press Swap (Hot-Swap Mode), browse, load; Load Next / Load Previous step through files. About 3 presses + turns (inferred count). [Push manual](https://www.ableton.com/en/push/manual/)

#### T3 Record or resample onto a pad
- Move: press Sampling, press a pad to start, press the same pad (or any pad, or Sampling) to stop: 3 presses. Or hold the pad while recording and release to stop: 2 presses (inferred counts). Maximum 240 s. The pad pulses red during the take. [Move manual](https://www.ableton.com/en/move/manual/)
- Move input choice (Mic, Line in, Resampling, USB-C) is a wheel setting inside Sampling Mode (turn to the source, press wheel); it persists (USB source persists across restarts since 1.4.1). Gain and monitoring are also wheel items in Sampling Mode. [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Move resampling: same 2-3 presses with the Resampling source. If the transport is stopped, pressing the target pad starts playback so the sample starts in sync. [Move manual](https://www.ableton.com/en/move/manual/)
- Move auto-routing: the take lands in the track's Drum Sampler or Melodic Sampler; if the track held a synth preset, Move swaps it to a Melodic Sampler and Undo reverts the swap without losing the sample. Takes are auto-named "Set N Rec M" and listed under User Recordings. [Move manual](https://www.ableton.com/en/move/manual/)
- Move multi-pad recording ("lazy chop"): while recording on a Drum Rack, pressing another pad continues the take onto that pad, its sample starting where the pad was pressed: 1 press per slice. [Move manual](https://www.ableton.com/en/move/manual/); [MusicRadar tips, Oct 2024](https://musicradar.com/music-tech/digital-synths/slice-beats-humanise-grooves-and-work-around-the-4-track-limit-9-tips-to-help-you-get-started-with-ableton-move); [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- Move 2.0 audio tracks: in Note Mode press Sampling to arm, then Record to record straight into the selected clip slot; in Session Mode Sampling arms audio tracks and Record arms any track type. Audio tracks can record without count-in. Recordings are 16-bit 44.1 kHz WAV. [Move beta release notes (2.0.0b2-b5)](https://www.ableton.com/en/release-notes/move-1-beta); [Audio Tracks on Move FAQ (search snippet; page refused direct fetch)](https://help.ableton.com/hc/en-us/articles/26962324108572-Audio-Tracks-on-Move-FAQ)
- Move 2.1.0: "Line in - Mono" source (wheel click on the source item); mic recordings are mono. [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Push 3: no dedicated Sampling button in the manual. Record goes into an audio track (arm, Record, Record to stop; or press an empty red clip-slot pad in Session Pad Mode), then Convert moves the audio into a Simpler or onto a Drum Rack pad. About 4-5 presses (inferred count). [Push manual](https://www.ableton.com/en/push/manual/)

#### T4 Chop a sample to pads
- Move (1.5.0+): with the sample in focus, hold Shift and press the wheel (Sample Options), press the wheel on "Slice"; turn the wheel to set the slice count (equal slices); encoders 1-2 set the region start and end; press a slice's pad and turn encoder 3 to move that slice's start; press the wheel or Back to confirm. Result: a new Drum Rack with one slice per pad; unused pads stay empty; Undo restores the original. About 4 presses + turns (inferred count). [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes 1.5.0](https://www.ableton.com/en/release-notes/move-1/)
- Move slicing is manual: up to 16 equal chunks that you move by hand, no snapping to transients (criticised). [MusicRadar one year on, Sept 2025](https://www.musicradar.com/music-tech/one-year-on-ive-finally-clicked-with-ableton-move-all-because-ive-stopped-trying-to-make-music-with-it)
- Move at launch had no slicing; reviewers listed "no sample slicing". [MusicRadar review, Oct 2024](https://www.musicradar.com/music-tech/daws/for-some-move-might-prove-to-be-a-gamechanger-but-others-will-likely-struggle-to-fit-it-into-their-creative-workflow-ableton-move-review)
- Push 3: Simpler Slicing mode with Slice By Transient (Sensitivity), Beat (Division), Region (count) or Manual; Manual uses a Pad Slicing switch, then tapping empty pads at the cut points; Nudge moves a marker, Split Slice halves one, Delete + pad removes one; Convert builds a Drum Rack with one slice per pad. [Push manual](https://www.ableton.com/en/push/manual/)

#### T5 Trim / tune / reverse / envelope
- Move: tap the pad, then the 8 encoders show the Drum Sampler Main bank: Transpose (Shift + turn = cents), Sample Start (Shift + turn = zoom the waveform), Attack, Hold, Decay (Shift + tap = Length), Playback Effect type (Stretch, Loop, Pitch Env, Punch, 8-Bit, FM, Ring Mod, Sub Osc, Noise) with its two parameters on encoders 7-8. 1 press, then turns (inferred count). [Move manual](https://www.ableton.com/en/move/manual/)
- Move second bank (Filter freq/res/type, Trigger or Gate envelope, Choke, Velocity target, Pan): highlight the sample, hold Shift and turn the wheel (1.5.0+; the wheel press now opens slicing). [Move release notes 1.5.0](https://www.ableton.com/en/release-notes/move-1/); [Move manual](https://www.ableton.com/en/move/manual/)
- Move pad gain: hold the pad and turn the Volume encoder. [Move manual](https://www.ableton.com/en/move/manual/)
- Move reverse (1.6.0+): highlight the sample icon, hold Shift and press the wheel, choose Reverse, confirm with the wheel. About 4 presses + turns (inferred count). [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Move 2.0.0: waveform display for Length in Drum Sampler and Melodic Sampler; Drum Sampler Hold can be Inf (1.5.0); Pitch > Env on by default (1.5.1). [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Move has no destructive trim/crop; trimming is Start plus Length/Decay. (Inferred from the parameter lists above; no source states "no crop" explicitly.) [Move manual](https://www.ableton.com/en/move/manual/)
- Push 3: Simpler Edit Mode (upper display button) with Start/End, Zoom, non-destructive Crop and Reverse on a copy, Warp as N bars, x2 / /2, ADSR in Classic mode, Fade In/Out in One-Shot mode. [Push manual](https://www.ableton.com/en/push/manual/)

#### T6 Step-program drums
- Move: press the drum pad, then press steps (1 press per hit). Short press on a lit step removes it. Step LEDs: white = note, green = playhead; steps 1/5/9/13 mark beats. Left/right arrows change bar. Grid default 1/16, triplets and finer grids via Workflow Settings (Shift + Step 3); grids finer than 1/16 span pages. [Move manual](https://www.ableton.com/en/move/manual/)
- Move per-step edits while holding a step: wheel = length (10% of a step per detent), Volume encoder = velocity, +/- = transpose (long press = octave), arrows = nudge (Shift = 1%, long press = whole step), any encoder = per-step parameter automation (red LEDs show the range up to the next note). Hold a step + press another step = set length (1.4.0). [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Move 2.1.10b1: pressing several steps together, held 150-500 ms, toggles them all. Move 2.2.0b1 (beta, 2026-12-01): per-note Chance 0-100%: hold a step, click the wheel to list all parameters, turn to Chance. [Move beta release notes](https://www.ableton.com/en/release-notes/move-1-beta)
- Move: 16 Pitches layout (Shift + Step 8) plays the selected drum sample chromatically on the right-hand 16 pads; hold a step and press a pad to sequence pitches (1.2.0). [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Push 3: Loop Selector layout splits the 8 x 8 grid into drum pads (bottom-left 4 x 4), a step grid (top half) and loop-length pads (bottom-right 4 x 4); Layout cycles to 16 Velocities and 64 Pads; hold Layout = momentary 16 Velocities, Shift + Layout locks it; Select + pad picks a sound silently; hold step + encoders = Nudge/Length/Velocity. [Push manual](https://www.ableton.com/en/push/manual/)
- Push 2.3 (Nov 2025): Rhythm Generator layout for Drum Racks (four sliders: length, density, variation, shift) and touch-sensitive step editing (hold Accent, slide on a step for velocity; needs MPE). Push 2.3.5 (Jan 2026): holding Layout opens a layout menu on the display. [Push 12 release notes](https://ableton.com/en/release-notes/push-12)

#### T7 Record live with quantize
- Move: select track (auto-armed), press Record (one-bar count-in by default), play, press Record or Play to stop: 2 presses (inferred count). Stopping in the second half of the last bar keeps that bar. [Move manual](https://www.ableton.com/en/move/manual/)
- Move quantize after the fact: Shift + Step 16 (2 presses); amount set in Workflow Settings; Shift + Step 16 + pad quantizes one drum pad only (1.4.0). Groove: Shift + Step 7 (triplet-16th swing, 0-100%+). [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Move Capture: just play, then press Capture: 1 press (inferred count). With transport stopped Move estimates tempo and offers three BPM choices; with transport running it adds to the clip. Shift + Capture clears the capture buffer. Capture also records encoder moves as automation. [Move manual](https://www.ableton.com/en/move/manual/); [MusicRadar tips](https://musicradar.com/music-tech/digital-synths/slice-beats-humanise-grooves-and-work-around-the-4-track-limit-9-tips-to-help-you-get-started-with-ableton-move)
- Sound On Sound's reviewer said he now rarely uses the Record button because of Capture. [Sound On Sound review, Nov 2024](https://www.soundonsound.com/node/4932613)
- Push 3: Record (auto-arm in Note Mode), press again to stop recording but keep playing, third press = overdub; Fixed Length button (hold to set length); Quantize button (hold for options) and a Rec. Quantize display button; Accent held = velocity 127; Capture as on Move (track must be armed). Push 2.4.3 (Jul 2026) added a Preferences option so Record arms only the selected track. [Push manual](https://www.ableton.com/en/push/manual/); [Push 12 release notes](https://ableton.com/en/release-notes/push-12)

#### T8 Play / record a melodic part (scale, chords)
- Move: all 32 pads play notes, In-Key (Octaves, or 4ths since 1.4.0) or Chromatic; Keys & Scales = Shift + Step 9, then wheel for layout/key/scale. Changing scale does not transpose existing notes. Full Velocity = Shift + Step 10. Repeat/Arp = Shift + Step 11 (Arp Up/Down/Random since 1.1.2, melodic tracks only). [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Move chords: in the step sequencer, hold a step and press several pads; live, press several pads. I found no one-finger chord mode on Move. [Move manual](https://www.ableton.com/en/move/manual/)
- Move: polyphonic aftertouch with Drift and Wavetable; no MPE. [Move manual](https://www.ableton.com/en/move/manual/); [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- Push 3: Scale button (layout 4ths/3rds/Sequential, In Key/Fixed), 64 Notes layout, Melodic Sequencer and Melodic Sequencer + 32 Notes layouts via Layout, Repeat with interval buttons, MPE. Push 2.2 added an "Expressive Chords" Max for Live device rather than a native chord layout. [Push manual](https://www.ableton.com/en/push/manual/); [Push 12 release notes](https://ableton.com/en/release-notes/push-12)

#### T9 Edit notes after recording
- Move: hold a step; the pads show that step's notes; with the step held use wheel (length), Volume (velocity), +/- (pitch), arrows (nudge). In Loop Mode, hold a bar's step to apply the same edits to the whole bar. Delete + drum pad clears that pad's notes; in Loop Mode Delete + step clears a bar; Copy + step, then target step copies a step or a held range. [Move manual](https://www.ableton.com/en/move/manual/)
- At launch Sound On Sound noted no way to delete bars or trim clips, only copy sections. [Sound On Sound review, Nov 2024](https://www.soundonsound.com/node/4932613) (The current manual describes Delete + step in Loop Mode clearing a bar's notes; whether that answers the criticism is unclear.) [Move manual](https://www.ableton.com/en/move/manual/)
- Push 3: Clip View with Note Edit (hold a note with the jog wheel, press to add to the selection, edit with encoders); hold pads in a step to edit Nudge/Length/Velocity; Mute + step mutes a step; Clip View Quantize acts on selected notes (2.2). [Push manual](https://www.ableton.com/en/push/manual/); [Push 12 release notes](https://ableton.com/en/release-notes/push-12)

#### T10 Add an effect
- Move: every Track Preset = 1 instrument + 2 effect slots. Turn the wheel in Device View to an effect slot, press the wheel, scroll (autoload), Back: about 2 presses + turns (inferred count). The 8 encoders then show that effect's key parameters. [Move manual](https://www.ableton.com/en/move/manual/)
- Move Set-wide: two "main effects" per Set (default Dynamics + Saturator), chosen from Auto Filter, Channel EQ, Chorus-Ensemble, Delay, Dynamics, Phaser-Flanger, Redux, Reverb, Saturator; in Session Mode turn the wheel to pick one, turn encoders. Added later: Auto Filter (1.5.0), Auto Pan-Tremolo (1.8.0), Erosion and Auto Shift (2.0.0). [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Push 3: Add, then Device, then pick: about 3 presses + turns (inferred count); chains are unlimited; Delete + device display button removes, Mute + display button bypasses, hold display button + encoders reorders. [Push manual](https://www.ableton.com/en/push/manual/)

#### T11 Mix levels / mute / solo
- Move: Volume encoder alone = main output; hold a track button + Volume = track level (dB shown); hold a pad + Volume = pad gain; hold a Set pad in Set Overview + Volume = whole Set. Mute + track button mutes (in Note Mode Mute alone mutes the selected track); Mute + drum pad mutes a pad; Shift + Mute + track button solos (1.3.0). Each mute/solo is 2-3 presses (inferred count). Track LEDs act as level meters (white at high level). No pan/send page; each Set has a hidden limiter. [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Push 3: Mix once = Volume/Pan/Sends for 8 tracks on encoders (pick parameter with upper display buttons); Mix twice = single Track Mix (Mix, Input & Output); Mute/Solo/Stop Clip act on the selected track, or hold one and press another track's display button. [Push manual](https://www.ableton.com/en/push/manual/)

#### T12 Variations: duplicate clip, scenes, launch
- Move: in Note Mode, Copy (alone) duplicates the current clip into a new clip, which becomes selected: 1 press (inferred count). Shift + Step 14 adds an empty clip for the track and selects it (1.4.0). Double Loop = Shift + Step 15 (copies notes and automation). Loop length: hold Loop + turn wheel, or in Loop Mode press start and end steps together; double-tap a step = 1-bar loop. [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes 1.4.0](https://www.ableton.com/en/release-notes/move-1/)
- Move Session Mode: the grid is turned sideways (each track a row, each scene a column), up to 8 clips per track; press a clip pad to launch (quantised to next bar while playing); slide a finger along a column to launch that scene, sliding over unlit pads stops clips; Copy + clip + target pad copies; Delete + clip deletes; Shift + Play restarts all clips. [Move manual](https://www.ableton.com/en/move/manual/); [Sound On Sound review](https://www.soundonsound.com/node/4932613) (SOS describes the scene swipe as "across a row"; the manual's orientation says a column of pads.)
- Push 3: Duplicate in the default Scene Workflow creates a new scene from the playing clips and follows it; New does the same with an empty slot on the selected track; Clip Workflow makes them clip-only; Double Loop button; scene buttons and D-pad centre launch scenes. Push 2.2 (Jun 2025): Follow Actions (hold Play + clip pad or scene button), scene names/colours (Shift + scene button), scene tempo and time signature. Push 2.1: hold a track or scene and turn the jog wheel to reorder. [Push manual](https://www.ableton.com/en/push/manual/); [Push 12 release notes](https://ableton.com/en/release-notes/push-12)

#### T13 Arrange a song
- Move: no arrangement or song mode. None is listed in any release from 1.2.0 to 2.1.5 or in the 2.2.0 betas; reviewers list its absence. [Move release notes](https://www.ableton.com/en/release-notes/move-1/); [Move beta release notes](https://www.ableton.com/en/release-notes/move-1-beta); [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- Users treat manual scene launching as the song mode and ask for per-scene follow actions; one user says building sections and a rough arrangement is where they struggle. [Elektronauts Move user thread (search result summary)](https://www.elektronauts.com/t/ableton-move-user-thread/221204?page=172)
- Workarounds reported: resample sections onto pads; since 2.0 stream Move tracks or main out to Live with Link Audio and record there; finish in Live. [MusicRadar tips](https://musicradar.com/music-tech/digital-synths/slice-beats-humanise-grooves-and-work-around-the-4-track-limit-9-tips-to-help-you-get-started-with-ableton-move); [Move release notes 2.0.0](https://www.ableton.com/en/release-notes/move-1/)
- Push 3: the manual describes Arrangement Recording only in Control Mode (Record with Arrangement View focused in Live; Shift + Record from Session). For standalone the arrangement tools are Session scenes plus Follow Actions (Push 2.2). [Push manual](https://www.ableton.com/en/push/manual/); [Push 12 release notes](https://ableton.com/en/release-notes/push-12)

#### T14 Undo
- Move: Undo = 1 press; Shift + Undo = redo (2 presses). Undo is the stated safety net for autoload browsing, for the synth-to-sampler swap after sampling, and for slicing. [Move manual, Control Reference](https://www.ableton.com/en/move/manual/)
- Move 2.0.0b4: Undo during or after an audio recording no longer removes the clip's sample (an earlier beta could leave the clip silent). [Move beta release notes](https://www.ableton.com/en/release-notes/move-1-beta)
- Push 3: Undo; Shift + Undo = redo. [Push manual](https://www.ableton.com/en/push/manual/)

#### T15 Save / export / bounce
- Move save: none needed. Sets auto-save while you make music, when you enter Set Overview, and at shutdown: 0 presses. Presets: open the browser on the item, hold Shift for Options, choose Save Preset (lands in User Presets). [Move manual](https://www.ableton.com/en/move/manual/)
- Move bounce (2.1.0, Aug 2026): copy a clip in Session Mode and paste it onto a drum pad or an audio clip slot; it renders to audio in the background, even while playing, one bounce at a time; wheel press cancels; output goes to a "Bounces" browser folder. MIDI clip: Copy + clip, then target (about 3 presses, inferred count); audio clip into an audio slot needs Shift on paste. [Move release notes](https://www.ableton.com/en/release-notes/move-1/); [Move beta release notes 2.1.0b2](https://www.ableton.com/en/release-notes/move-1-beta)
- Move export: only from Move Manager in a web browser (Set options > Export as Audio, WAV or MP3); it renders all clips left to right, so trim the Set first. Sets also go to Live/Push via Ableton Cloud or as .ablbundle downloads. [Move manual](https://www.ableton.com/en/move/manual/)
- Push 3: Save button (1 press); Shift + Save = new version; Duplicate + Save = new Project with samples copied. Freeze/Flatten via Shift + track display button. Push 2.2: Shift + clip pad > Bounce Clip (to a new track); Shift + track button > Bounce (in place). Push 2.3: Convert > Stems splits an audio clip into Vocals/Bass/Drums/Other. [Push manual](https://www.ableton.com/en/push/manual/); [Push 12 release notes](https://ableton.com/en/release-notes/push-12)

#### Summary table (Move, current firmware; all counts inferred from the cited steps)
| Task | Move presses (inferred) | Push 3 presses (inferred) | Main reason Move is shorter |
|---|---|---|---|
| T1 new Set | 2 from power-on, 4 in a Set | 2 | Set grid on pads; new Set pre-loaded with 4 presets |
| T2 load sample | ~3 + turns | ~3 + turns | Autoload while scrolling, Undo instead of confirm |
| T3 sample to pad | 2-3 | ~4-5 + Convert | Dedicated Sampling button; take lands on the pad |
| T4 chop | ~4 + turns | mode + slice type + Convert | Equal slices, one count knob; fewer options |
| T5 tune/start | 1 + turns | Edit Mode + turns | Pad tap = encoders follow the pad |
| T6 step drums | 1 per hit (+1 pad) | 1 per hit (+1 pad) | Same; Move has separate step buttons |
| T7 record | 2 (Record/Record), or 1 (Capture) | 2-3 | Auto-arm; Capture with tempo detect |
| T10 add FX | ~2 + turns | ~3 + turns | Fixed 2 slots per track |
| T11 mute/solo | 2-3 | 1-2 | Hold track + Volume; no mixer page at all |
| T12 duplicate clip | 1 | 1 | Copy alone = duplicate in Note Mode |
| T14 undo | 1 | 1 | Same |
| T15 save | 0 | 1 | Auto-save |

### Inferences
- The largest savings on Move are removed steps (save, confirm, arm, scene buttons), not faster menus. Where Move does use a menu (slice, reverse, input source), it is a wheel list behind Shift + wheel press, and those are the longest Move flows (4+ presses).
- Move's sampling flow is shorter than Push 3's mainly because Move has a Sampling button and a sampler on every drum pad; Push routes audio through an audio track and Convert.
- Move's chop is short because it offers one slicing method (equal slices + hand nudge). The cost is the criticism that it does not snap to transients.

### Gaps
- No source gives official press counts; all counts above are mine.
- What the right-hand 16 pads do on a Move drum track by default is unclear: the manual (as fetched) says they are used only when 16 Pitches is on; Sound On Sound describes a "16 Notes" view on the right. [Move manual](https://www.ableton.com/en/move/manual/); [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- How audio-clip warping is edited on Move (which encoders, which gestures) is not documented in the sources I could read; the Audio Tracks FAQ refused direct fetch (HTTP 403). Whether audio tracks count against the four-track limit is not stated in the sources read.
- Whether Push 3 standalone auto-saves Sets: no source found.
- Push 3 standalone chord layout and the Melodic + 32 Notes grid split are described in manual sections I could not read in full.

## Key question 2: Global conventions that keep every Move task short

### Takeaway
Move uses one small, consistent grammar: hold an object (pad, step, track button, Set pad) and act on it with one control; hold a verb key (Copy, Delete, Mute, Shift) and press a target; Shift + a step button opens a printed shortcut; the wheel scrolls and clicks; Undo replaces confirmations. Nothing on the panel needs a menu to start a common job.

### Cited Findings
- Shift + step button shortcut row (icons printed on the steps): Step 1 Set Overview, Step 2 Setup, Step 3 Workflow Settings (quantize amount, grid, triplets, time signature, count-in), Step 5 Tempo, Step 6 Metronome, Step 7 Groove, Step 8 16 Pitches, Step 9 Keys & Scales, Step 10 Full Velocity, Step 11 Repeat/Arp, Step 14 new empty clip, Step 15 Double Loop, Step 16 Quantize. [Move manual (Control Live chapter and body)](https://www.ableton.com/en/move/manual/); [Move release notes 1.4.0, 2.1.0](https://www.ableton.com/en/release-notes/move-1/)
- MusicRadar's reviewer found some Shift-function symbols "verge on being a little style-over-clarity". [MusicRadar review](https://www.musicradar.com/music-tech/daws/for-some-move-might-prove-to-be-a-gamechanger-but-others-will-likely-struggle-to-fit-it-into-their-creative-workflow-ableton-move-review)
- Other Shift layers: Shift + track button = track colour (1.4.0) and per-track MIDI In/Out (1.5.0); Shift + pad in Set Overview = Set options/Cloud; Shift + Play = retrigger all clips; Shift + Undo = redo; Shift + Capture = clear capture buffer; Shift + Mute + track = solo; Shift + wheel press = Sample Options (Slice, Reverse); Shift + wheel turn = parameter banks; Shift + encoder turn = fine value (cents, zoom); Shift + arrows while holding a step = 1% nudge. [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Hold-to-act ("hold the object, turn one knob"): hold pad + Volume = pad gain; hold track button + Volume = track level; hold Set pad + Volume = Set level; hold step + wheel/Volume/+-/arrows/encoder = that step's length/velocity/pitch/nudge/automation; hold step = pads show its notes; hold Loop + wheel = loop length. [Move manual](https://www.ableton.com/en/move/manual/)
- Hold-to-peek: holding the Note/Session toggle shows the other mode only while held. [Move manual](https://www.ableton.com/en/move/manual/)
- Verb + target: Copy + source + target (Sets, clips, steps, bars, drum pads, across Sets); Copy alone in Note Mode = duplicate clip; press Copy again to clear the clipboard. Delete + target (Set, clip, pad notes, bar in Loop Mode); Delete + touch encoder = clear that parameter's automation. Mute + track, Mute + pad; Mute + touch encoder = toggle that automation. Since 2.1.0 the same Copy/paste gesture also bounces (paste a clip onto a pad or audio slot). [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes 2.1.0](https://www.ableton.com/en/release-notes/move-1/)
- Wheel semantics: turn = scroll/value, with Autoload loading as you scroll; press = open browser/select/confirm; Back = leave; hold Back = exit the current view; wheel press during a bounce notice = cancel; 2.2.0b1: holding a step and clicking the wheel lists all step parameters (Chance). [Move manual](https://www.ableton.com/en/move/manual/); [Move beta release notes](https://www.ableton.com/en/release-notes/move-1-beta)
- Touch encoders: touching an encoder shows its parameter on the OLED without changing it; touching while recording starts automation recording. The 8 encoders follow the last tapped pad or selected device. [Move manual](https://www.ableton.com/en/move/manual/); [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- Capture: retroactive MIDI and automation recording, tempo guessed when stopped. [Move manual](https://www.ableton.com/en/move/manual/)
- Loop gestures: Loop button shows bars on the 16 steps (up to 16 bars); press start + end steps together, or hold start and press end, to set the loop; double-tap a step = 1-bar loop; hold Loop + turn wheel. Max clip length option (default 16 bars) added in 2.0.0. [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- Removed steps: auto-save; auto-arm on track select; Autoload + Undo instead of load confirmations; sampling auto-swaps a synth for a sampler; scenes launched by swiping, no scene buttons; launches quantised to the next bar. [Move manual](https://www.ableton.com/en/move/manual/); [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- Fixed structure: 4 tracks, 8 clips per track, 1 instrument + 2 effects per track, 2 Set-wide main effects, 32 Sets. [Move manual](https://www.ableton.com/en/move/manual/); [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- Display: 128 x 64 OLED shows preset name, loop length, parameter values, bar/page, menus and messages; the LEDs (pad colours, step colours, track LED meters) carry most state. [Move manual](https://www.ableton.com/en/move/manual/)

### Inferences
- Move's grammar has only four shapes: (1) press a target, (2) hold a target and turn one control, (3) hold a verb and press a target, (4) Shift + printed step. Every task in key question 1 is built from these plus the wheel.
- The Volume encoder works as a "level of whatever you hold" knob. That one rule replaces a mixer page for the most common mix job.
- Undo is load-bearing: it is what lets Move skip confirmation on loading, sampling and slicing.
- Move pushes rare or destructive operations (slice, reverse, input source, preset save) behind Shift + wheel press lists. These are the parts reviewers found slower or less clear.

### Gaps
- Shift functions of Steps 4, 12 and 13 were not found in the sources read.
- I found no source on how long a "hold" must be before Move treats a pad or step press as a hold rather than a tap (only the 150-500 ms multi-step toggle window in 2.1.10b1). [Move beta release notes](https://www.ableton.com/en/release-notes/move-1-beta)

## Key question 3: What reviewers and users praise or criticise; what firmware 1.x-2.2 beta changed; what Move removed relative to Push and why

### Takeaway
Reviewers praise speed, Capture, sampling and the Drum Sampler, and call Move a sketchpad. The main complaints were four tracks, no audio tracks, no slicing, macro-only synths, weak MIDI and no song mode. Firmware since launch has fixed most of that list (slicing 1.5, reverse 1.6, full Drift 1.7, audio tracks 2.0, bounce 2.1, probability in 2.2 beta). Track count and arrangement are unchanged, and Ableton says the track count will stay.

### Cited Findings

#### Praise
- "A fast and intuitive workflow, aided by smart hardware design" (MusicRadar verdict); sampling singled out as fast and fun; Drum Sampler playback effects called the highlight. [MusicRadar review, Si Truss, 8 Oct 2024](https://www.musicradar.com/music-tech/daws/for-some-move-might-prove-to-be-a-gamechanger-but-others-will-likely-struggle-to-fit-it-into-their-creative-workflow-ableton-move-review)
- Capture singled out as a standout feature; instruments "wicked powerful by groovebox standards"; Move is a "true portable". [Sound On Sound review, Simon Sherbourne, Nov 2024](https://www.soundonsound.com/node/4932613)
- One year on, the MusicRadar author values Move as a place to collect sounds and ideas and move them to Live wirelessly; praises the Drum Sampler, Auto Filter and expressive pads. [MusicRadar one year on, 27 Sept 2025](https://www.musicradar.com/music-tech/one-year-on-ive-finally-clicked-with-ableton-move-all-because-ive-stopped-trying-to-make-music-with-it)

#### Criticism
- Sketchpad, not an end-to-end production tool; light sound design (eight preset macros); adding own samples is a hassle; no slicing at launch; limited I/O. [MusicRadar review](https://www.musicradar.com/music-tech/daws/for-some-move-might-prove-to-be-a-gamechanger-but-others-will-likely-struggle-to-fit-it-into-their-creative-workflow-ableton-move-review)
- No audio tracks (top wish), macro-only synth control, one-direction MIDI, no deleting bars or trimming clips, sampling cannot capture a whole song, Note Sets play only their first four tracks. [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- Slicing is manual equal chunks without transient snapping; no tools to build finished arrangements; he rarely edits or arranges on Move. [MusicRadar one year on](https://www.musicradar.com/music-tech/one-year-on-ive-finally-clicked-with-ableton-move-all-because-ive-stopped-trying-to-make-music-with-it)
- The four-track limit drew the most user pushback. [MusicRadar, 21 Nov 2024](https://www.musicradar.com/music-tech/no-we-do-not-intend-to-add-four-more-instrument-tracks-to-move-ableton-responds-to-critics-of-moves-limited-track-count)
- Move 2.0 warping is "not the full-blown desktop warping experience yet"; Move can send but not record Link Audio. [CDM, Peter Kirn, 10 Feb 2026](https://cdm.link/move-2-0-adds-audio-tracks-with-clip-warping-live-processing-more/)

#### Firmware timeline (workflow changes only)
- 1.1.2 (Oct 2024): 16 Pitches (Shift + Step 8), Arpeggiator in Repeat (Shift + Step 11), Control Live mode. [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 1.2.0 (Dec 2024): sequencing in 16 Pitches, Shift + Play restarts clips, browser keeps its place across empty pads, Cloud in Set Overview (Shift + Set pad). [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 1.3.0 (Feb 2025): USB-C as a sampling source; solo (Shift + Mute + track). [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 1.4.0 (Mar 2025): In-Key 4ths; Shift + Step 14 new clip; per-pad quantize; hold step + press step = note length; track colour via Shift + track. [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 1.5.0 (Jun 2025): Sample Slicing; Auto Filter; MIDI in and out at once, per-track MIDI channels; Hold = Inf. [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 1.6.0 (Sep 2025): Reverse; Set upload in Move Manager; Sliced Loops library. [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 1.7.0 (Oct 2025): full Drift parameter banks (Shift + wheel turn); USB-C host MIDI. [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 1.8.0 (Nov 2025): Auto Pan-Tremolo; 800 MB of samples per Set. [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 2.0.0 (May 2026): audio tracks with warping, live input processing, Link Audio send, Erosion, Auto Shift, max clip length option, waveform for Length. [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 2.1.0 (Aug 2026): bounce by copy/paste, time signatures, mono line-in. [Move release notes](https://www.ableton.com/en/release-notes/move-1/)
- 2.1.5 (Nov 2026): bugfix only. 2.1.10b1 (Nov 2026 beta): multi-step toggle. 2.2.0b1 (Dec 2026 beta): Drum Synth instrument, per-note Chance. [Move release notes](https://www.ableton.com/en/release-notes/move-1/); [Move beta release notes](https://www.ableton.com/en/release-notes/move-1-beta)
- Not added through 2.2.0b2: arrangement/song mode, more than four tracks, transient slicing, ratchets. (Absence inferred from the full release and beta notes.) [Move release notes](https://www.ableton.com/en/release-notes/move-1/); [Move beta release notes](https://www.ableton.com/en/release-notes/move-1-beta)

#### What Move removed relative to Push 3, and why
- Removed or cut (at launch, per Sound On Sound): 8 x 8 grid down to 4 x 8; four tracks; no MPE; no dedicated mixer; no arrangement or song mode; no probability, ratchets or sequence mutations; synth control limited to 8 macros; no scene launch buttons; 8 clips per track. [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- Also removed vs Push: colour display (Move has a 128 x 64 OLED), unlimited device chains (Move: 1 instrument + 2 effects per track), sends (Move: 2 Set-wide main effects), Save button (auto-save), Fixed Length/Automate/Convert buttons (Move uses Capture, Record + encoder, and Sample Options). [Move manual](https://www.ableton.com/en/move/manual/); [Push manual](https://www.ableton.com/en/push/manual/)
- Added on Move that Push 3 lacks: a dedicated Sampling button with sample-to-pad, multi-pad lazy chop during recording, 16 step buttons separate from the pads, battery and speaker. [Move manual](https://www.ableton.com/en/move/manual/); [Sound On Sound review](https://www.soundonsound.com/node/4932613)
- Why (Ableton): Head of Product Johannes Russ said Ableton does not intend to add four more instrument tracks; CPU was tuned for a "really stable, snappy and fluid experience" so users stay in the flow; performance was the number one priority; prototype testers found four tracks fun and creative; finishing happens in Live and Push. The product goal was "accessible and affordable". [MusicRadar, 21 Nov 2024](https://www.musicradar.com/music-tech/no-we-do-not-intend-to-add-four-more-instrument-tracks-to-move-ableton-responds-to-critics-of-moves-limited-track-count)
- Ableton's help FAQ frames the four tracks as being for portability and immediate music making, with Live for adding complexity and tracks. [Move Technical FAQ (search result summary)](https://help.ableton.com/hc/en-us/articles/13997458993180)
- Move was "intentionally limited in what it's capable of" (MusicRadar's description). [MusicRadar review](https://www.musicradar.com/music-tech/daws/for-some-move-might-prove-to-be-a-gamechanger-but-others-will-likely-struggle-to-fit-it-into-their-creative-workflow-ableton-move-review)

### Inferences
- Ableton later restored several cuts as firmware matured (slicing, audio tracks, full Drift, probability in beta) but kept the four tracks and the lack of arrangement. That points to fixed track count and no song mode being deliberate design limits, while the other cuts were launch scope.
- Each restored feature was added through the existing grammar (Shift + wheel press for Slice/Reverse, Copy/paste for bounce, hold step + wheel click for Chance) instead of new buttons or pages.

### Gaps
- I found no reliable Reddit r/abletonmove threads in search results; community views come from Elektronauts and Ableton forum summaries, treated as user reports.
- Attack Magazine and Gearnews hands-on reviews were not read.

## Key question 4: Which ideas transfer to a 4 x 4-pad device with about 3 soft keys and 4 encoders

### Takeaway
The transferable parts are the grammar and the removed steps, not the layout: sample-to-pad in one or two presses with lazy chop, Capture, hold-object-plus-one-knob, verb-key + pad, Copy-paste-as-bounce, autoload with Undo, auto-save and fixed small limits. Move's 32-pad split, scene swipe and 16 step buttons do not fit 16 pads without a separate step row.

### Cited Findings
- Melodee context (local notes, not web): the MPC Sample has 16 pads, B1-B3 soft keys, K1-K4 encoders and a wheel; Melodee's control rules are printed keys first, B1-B3 kept for the page, one-press toggles, no push-and-turn, keys rather than list sheets. [Local memory index](local-memory/MEMORY.md)
- Melodee has already borrowed Move's mixer EQ/COMP layout and built a Push/MPC-informed manual chop (walking red pad, pad tap = cut). [melodee-mixer-focus.md](local-memory/melodee-mixer-focus.md); [melodee-chop-overhaul.md](local-memory/melodee-chop-overhaul.md)
- The Move patterns below are cited in key questions 1-2. [Move manual](https://www.ableton.com/en/move/manual/); [Move release notes](https://www.ableton.com/en/release-notes/move-1/)

### Inferences
Fits a 4 x 4 device directly:
- Sampling key, then pad: press to start, press to stop, or hold the pad and release (2 presses). Pressing another pad during the take continues onto it (lazy chop, 1 press per slice). Resample as an input choice, with transport auto-start in sync when stopped.
- Capture: always-on note (and knob) buffer and one key that turns the last phrase into a clip, guessing tempo when stopped. This removes arm, count-in and Record/Stop from the most common recording job.
- Hold object + one control: hold pad + K1 (or the volume control) = pad level; hold a track or step + knob = its value. One rule covers pad gain, track level and step velocity without a mixer page.
- Verb key + pad: Copy + pad + pad, Delete + pad, Mute + pad, Shift + Mute + pad = solo. Copy alone = duplicate the current pattern. Copy a pattern and paste onto a pad = bounce to a sample (Move 2.1), which needs no menu.
- Autoload while browsing, with Undo as the escape: removes the load confirmation. Keep the browser position when the next empty pad is pressed (Move 1.2) so filling a kit is pad, turn, pad, turn.
- Auto-save, with no save step.
- Pad tap selects; the knobs follow the last tapped pad (Move's 8 encoders do this; on 4 knobs this means 2 banks for a Move-style Drum Sampler page: Transpose/Start/Decay/Effect, then Filter/Res/Env mode/Pan).
- Fixed small limits shown as the structure itself (Move: 4 tracks, 8 clips, 2 effects per track, 2 Set-wide effects); each fixed limit is a page that does not need scrolling.
- Equal-slice chop with a count knob, region on two knobs, and pad + knob to move a slice, confirmed into a kit and undoable. Reviewers' main complaint (no transient snap) argues for keeping a transient option.

Needs adapting:
- Move's Shift + step shortcut row relies on 16 printed step buttons. On a 16-pad device the same idea becomes Shift + pad with printed labels (the memory notes say the MPC Sample panel has printed Shift labels; check the panel before mapping).
- Step sequencing on Move keeps pads playable because steps are separate buttons. With only 16 pads, a step page means pads become steps; Push's Loop Selector split (4 x 4 pads + steps + loop pads) needs 64 pads and does not fit.
- Scene launch by swiping a pad column needs a grid of tracks x scenes; with 16 pads this would be a dedicated page.
- Move's Shift + wheel-press option lists (Slice, Reverse) and hold-step + wheel-click parameter list conflict with Melodee's "no push-and-turn" and "keys not list sheets" rules; the same jobs would need a printed key or a B-key on the page.

Do not transfer, per Move's own criticism:
- No arrangement or song mode is Move's most criticised gap after the track count; the local memory index lists Song/arrange work for Melodee (proposal picked, partly unbuilt), so Move is not a model there.
- Macro-only sound design was criticised and then reversed (full Drift in 1.7).

### Gaps
- No source measures how much faster Move is than Push or than an MPC in timed tasks; speed claims are reviewer opinion.
- I did not check the MPC Sample's printed panel labels for this note; the mapping suggestions above assume B1-B3, K1-K4 and a wheel as listed in the local memory notes.
