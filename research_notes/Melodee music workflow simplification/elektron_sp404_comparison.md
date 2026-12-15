# Elektron (Digitakt II, Octatrack MKII) and Roland SP-404 MKII: press-counted workflows, for Melodee simplification

Research date: 2026-12-09. Web research only; no repo or device touched.

Primary sources, read in full text:

- **DT2 manual**: Digitakt II User Manual, OS 1.01, last updated 24 April 2024. Copy hosted by a dealer: https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf. The text identifies itself as Elektron's manual for OS 1.01. The current OS is 1.17, and no newer manual PDF was found. Facts from this manual are **OS 1.01 facts**. Later OS changes come from the release notes and are marked as such.
- **SP v5 manual**: SP-404MK2 Version 5 Reference Manual (eng03), https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf. PDF page numbers match the printed page numbers. This edition does not contain the 5.50 additions (side-chain compressor, exFAT); a text search found neither. Roland's current HTML manual is 5.50.
- **OT manual**: Octatrack User Manual, OS 1.40A, 4 February 2022 (Octatrack DPS-1), https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf. The MKII has different key labels on some keys (for example the record keys). The workflows are the same, but the labels in this file are the DPS-1 labels.

How presses are counted: every key or pad press counts, including a held modifier, so [FUNC]+[X] = 2. Knob turns are listed as "+turn". Menu scrolling is listed as "+scroll". **Derived** means counted from the numbered steps in the manual. **Inferred** means I filled in steps that the manual does not number. The device was not handled.

---

## Q1. Exact presses per task (T1–T15) on Digitakt II and SP-404 MKII, with Octatrack where its approach differs

### Takeaway
On the SP-404 MKII, the 16 pads are the selector in every mode. Sampling, resampling and skip-back take 3–4 presses: an empty pad blinks red and you press it as the destination. Editing and file tasks fall back to a VALUE-knob menu, and some need 3-key chords. The Digitakt II keeps every sound and sequence parameter on six fixed parameter pages. Holding a step and turning a knob locks any of them to that step. One [FUNC] modifier plus the transport keys does copy, paste and clear at every scope. Loading samples (OS 1.01) and managing projects go through deep menus. On the Octatrack, the 16 trig keys can be switched between slots, slices, chromatic notes and mutes. It also has dedicated sampling keys and a crossfader that morphs between scenes.

### Cited Findings

#### T1. New or open a project
- **DT2, new project**: [SETTINGS] › PROJECT › LOAD PROJECT › scroll to CREATE NEW at the bottom of the list › [YES]. About 4 presses + scroll (inferred). Loading a project replaces the active project without saving it. — [DT2 manual p.74](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2, save**: [FUNC]+[SETTINGS] saves over the active project (2 presses). SAVE PROJECT AS picks a slot. — [DT2 manual p.74, p.87](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **SP-404 MKII, open**: [SHIFT]+[SUB PAD], then pad 1–16 picks project 1–16 (3 presses, derived). Loading a project folder from SD: [SHIFT]+[SUB PAD], [SUB PAD], [VALUE] (OK), pad (5 presses). Folders must be named PROJECT_01–16 under /EXPORT/PROJECT. — [SP v5 manual p.95](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, new**: the manual has no "new project" command. Picking an empty project slot is the equivalent (inferred).
- **SP-404 MKII, saving**: there is no save step. A sample is saved to the pad when recording stops. A pattern is saved automatically when recording ends with [EXIT]. A chain is saved automatically when you leave the chain screen. The exception is the main effect parameters of BUS 1/2, which are saved only by holding [SHIFT]+[MARK] for 3 s or more. — [SP v5 manual p.30, 35, 60, 68, 145](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **Octatrack**: [FUNCTION]+[MIXER] opens the PROJECT menu. — [OT manual p.12](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

#### T2. Load a sample onto a pad or track
- **DT2 (OS 1.01)**, two stages:
  - Copy the file into the project pool: [FUNC]+[SAMPLING] › select +DRIVE [YES] › browse › [YES] › [RIGHT] › LOAD TO PROJECT [YES] › [YES] › [FUNC]+[SAMPLING] to exit.
  - Assign it to a track: [TRK]+[TRIG n] › [SRC] › turn knob D to the sample › [YES].
  - About 14 presses + browsing (derived). — [DT2 manual p.69–70](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2 review**: SOS (Nov 2024) criticised this "load to the pool, then find it in a track" step. — [SOS review](https://www.soundonsound.com/reviews/elektron-digitakt-ii)
- **DT2 OS 1.10** added loading samples to a track straight from the Sample browser, and loading a kit to all empty patterns. — [DT2 OS release notes](https://www.elektron.se/en/digitakt-ii-os-release-notes). I did not find the exact presses (see Gaps).
- **DT2, sample per step**: the SAMP parameter can be parameter-locked. Hold a step and turn the SAMP knob, and that step plays another sample from the project pool (up to 1016 samples). — [DT2 manual p.92](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **SP-404 MKII, import from SD**: [SHIFT]+pad 13 › turn [VALUE] to IMPORT, press › "IMPORT from SD-CARD", press › SAMPLE, press › destination pad › turn [VALUE] to the file, press. About 9 presses + turns (derived). Import runs in the background while you keep working. — [SP v5 manual p.111](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **Octatrack**: each project has Flex and Static sample slot lists (128 each). The SLOTS trig mode turns the 16 trig keys into a player for those slots, 16 per row. In live recording, the key presses are written as sample locks. — [OT manual p.29, p.70](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

#### T3. Record and resample
- **DT2, basic recording**: [SAMPLING] › knob A sets SRC (IN L R, MAIN L R, TRK1–16, USB) › [YES] starts (RECORD NOW) › [YES] stops › trim with knobs E/H › [YES] saves › name, [YES] › [TRACK 1–16] assigns, or [NO] skips. About 6 presses + turns (derived).
  - R.LEN sets the length in steps (1–128) or MAX. The maximum is 66 s. The sample is normalised automatically.
  - Threshold arming: [SAMPLING]+[YES] arms, [SAMPLING]+[NO] cancels.
  - Resampling is the same procedure with SRC set to MAIN L R or a single track.
  - — [DT2 manual p.68–69](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2 OS 1.10** brought back mono sampling alongside stereo. — [SOS news, 22 Mar 2025](https://www.soundonsound.com/news/elektron-update-digitakt-ii-digitone-ii)
- **SP-404 MKII, sampling**: [REC] (empty pads blink red) › a blinking pad › [REC] starts › the same pad or [REC] stops. 4 presses (derived).
  - In standby, CTRL 2 sets the length: 1–32 bars or ∞.
  - [START/END] in standby turns on END SNAP, which snaps the end to the nearest beat.
  - [SHIFT]+pad 10 cycles the count-in: 1 bar, 2 bars, WAIT (starts on input level), OFF.
  - — [SP v5 manual p.33–36](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, resample**: [RESAMPLE] › empty pad (blinks) › press the source pad (recording starts as it plays) › [REC] or the pad stops. 4 presses when ROUTING is already Mix (inferred).
  - The first time, add [RECORD SETTING], CTRL 2 = Mix, [EXIT] (+3).
  - With [PATTERN SELECT] lit, the same steps resample a pattern.
  - — [SP v5 manual p.37–38, 65–66](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, skip-back**: [MARK] › [REC] › target pad. 3 presses (derived).
  - The buffer holds 25 s by default, or 40 s with Mark Function = "SBS Long".
  - It records only while the input is above Auto Trig Level and pauses after 3 s below it. [MARK] blinks while it is recording.
  - [EXIT] without assigning, or power-off, loses the buffer.
  - Skip-back and the looper cannot be used at the same time.
  - — [SP v5 manual p.38–39](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf); [Roland HTML v5.00 skip-back page](https://static.roland.com/manuals/sp-404mk2_reference_v500/en-US/7907879578474123.html)
- **SP-404 MKII, looper (Loop Capture, v4.04)**: [SHIFT]+[VALUE] press switches [MARK] between skip-back and looper. Then [MARK] › CTRL 1 MEAS (Free/1/2/4) › [REC] › [RESAMPLE] to overdub › [COPY], pad, [VALUE] to save to a pad › [MARK] exits.
  - [SHIFT]+[PATTERN SELECT] = undo/redo of the last pass. [DEL] clears.
  - Maximum length 16 s. Feedback rate is on the VALUE knob.
  - — [SP v5 manual p.41–42, 146](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **Octatrack, a different idea**: each of the 8 tracks has its own recorder buffer, and you record with one chord.
  - [TRACK]+[AUDIO REC AB] records inputs A/B, [TRACK]+[AUDIO REC CD] records inputs C/D, [TRACK]+[MIDI] records internal sound (2 presses).
  - RECORD QUICK MODE drops the [TRACK] key, so recording takes 1 press.
  - The device guesses BPM and bar count.
  - Recorder trigs placed on sequencer steps start sampling automatically. QREC quantises the record start.
  - — [OT manual p.48–49](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

#### T4. Chop a sample to pads or slices
- **DT2 (OS 1.01), Grid machine**: [FUNC]+[SRC] (MACHINE menu) › pick GRID › SRC knob GRID = slice count (even slices, cut at zero crossings) › place trigs › on the SRC page [YES] opens ALLOCATE SLICE › [UP]/[DOWN] chooses CREATE LINEAR LOCKS or CREATE RANDOM LOCKS › [YES]. Each extra [YES] re-randomises › [NO] exits.
  - SLICE = NOTE plays the slices from the trig keys in keyboard mode.
  - — [DT2 manual p.87, 95–96](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2 OS 1.15 (25 Jun 2025), Slice machine**:
  - Up to 64 slices, from a grid or by transient detection.
  - A slice editor sets start, end and loop per slice and can link adjacent slices.
  - Random and linear locks assign slices to existing trigs.
  - Slice Trig Mode lets the trig keys reach every slice, even at 64.
  - The old Grid machine remains.
  - — [Elektronauts 1.15 release thread](https://www.elektronauts.com/t/os-upgrade-digitakt-ii-1-15/235062/); [MusicRadar, 26 Jun 2025](https://www.musicradar.com/music-tech/samplers/digitakt-iis-new-firmware-update-adds-a-major-user-requested-feature-and-finally-lets-it-step-out-of-the-shadow-of-the-original)
  - I did not get the exact presses (see Gaps).
- **SP-404 MKII, tap markers while listening**: select the pad › [SHIFT]+[START/END] › pad 1 plays the sample › tap pads 2–16 (they blink blue) in time to drop markers › [VALUE] › ASSIGN TO PAD, [VALUE] › press the first destination pad › [MARK] confirms the order › [VALUE] assigns. About 8 presses + one tap per slice (derived).
  - CTRL 3 sets GATE on the slices.
  - CTRL 1/2/3 move the cursor, move a marker and select a marker. [MARK] adds a marker at the cursor. [DEL] deletes a marker. Lit [RESAMPLE] snaps to zero crossings.
  - — [SP v5 manual p.46–48](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, automatic markers**: [SHIFT]+[START/END] › [VALUE] › AUTO MARK › choose TIME DIVISION (2–16), LEVEL (1–10) or TRANSIENT (HARD/MID/SOFT) › CTRL 3 value › [VALUE] › OK. Then assign as above. About 13 presses for 16 equal chops onto pads (inferred). — [SP v5 manual p.47](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **Octatrack, a different idea**:
  - The audio editor's SLICE EDIT menu ([FUNCTION]+[BANK] or [YES]) has CREATE SLICE GRID with 2/3/4/6/8/12/16/24/32/48/64 slices. It then asks whether to align to zero crossings. The same menu has CREATE LINEAR LOCKS, REVERSE SLICE and NORMALIZE SLICE.
  - In SLICES trig mode ([FUNCTION]+[UP]/[DOWN]) the 16 keys play slices, with 4 pages of 16. Live recording key presses rearranges the loop as STRT locks.
  - — [OT manual p.69–71, 83](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

#### T5. Trim, tune, reverse, envelope
- **DT2**: every setting is a knob on a fixed page, so each one takes 1 page key + 1 turn.
  - [SRC] page (Oneshot machine): TUNE (±5 octaves; [FUNC]+turn snaps to octaves, push+turn snaps to semitones), PLAY (FORWARD, REVERSE, FORWARD LOOP, REVERSE LOOP), SAMP, STRT, LEN, LOOP, LEV.
  - [AMP] page: ATK, HOLD, DEC, SUS, REL (AHD/ADSR modes), PAN, VOL.
  - Any of these can be locked per step: hold the step and turn the knob.
  - [PARAM]+[YES] randomises a page, [PARAM]+[NO] reloads it, [PARAM]+[PLAY] resets it to defaults.
  - — [DT2 manual p.53, 56, 87–88, 91–92](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **SP-404 MKII, trim**: [START/END] › pad › CTRL 1 start, CTRL 2 loop point, CTRL 3 end › [EXIT].
  - [MARK] while the sample plays sets start, then end.
  - [ROLL] previews the few seconds before the end point.
  - The [VALUE] menu has TRUNCATE, NORMALIZE and EMPHASIS. These are destructive and cannot be restored.
  - — [SP v5 manual p.44–45](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, tune**: [PITCH/SPEED] › pad › CTRL 1 SPEED 50–150 %, CTRL 2 PITCH ±12 semitones. — [SP v5 manual p.51](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, reverse**: select the pad, then press [REVERSE] (2 presses). [LOOP], [GATE] and [BPM SYNC] are per-sample toggle buttons in the same way. [SHIFT]+[LOOP] gives ping-pong. — [SP v5 manual p.19–21, 146](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, envelope**: [SHIFT]+[PITCH/SPEED] › pad › CTRL 1 ATTACK, CTRL 2 HOLD (% of the sample), CTRL 3 RELEASE. Holding [MARK] while pressing a pad selects it silently. — [SP v5 manual p.49](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, group edits**: turning a knob on the pitch/speed or envelope screen while holding [REMAIN] changes every sample in the bank. Holding [COPY] changes every sample in the same mute group. — [SP v5 manual p.49, 146–148](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, Groove (v4.04)**: [PITCH/SPEED] › [ROLL] › CTRL 1–3 (Humanize and others) apply a timing-shift template to a sample. — [SP v5 manual p.53](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)

#### T6. Step-program drums
- **DT2**: [RECORD] (grid recording) › [TRK]+[TRIG n] picks the track › tap [TRIG 1–16] › [PLAY]. A four-on-the-floor kick takes about 8 presses (derived). A quick tap on a lit step removes it; a slightly longer hold opens it for editing.
  - [FUNC]+[TRIG] adds a lock trig (parameters only, no note).
  - Hold a step + [LEFT]/[RIGHT] sets micro timing. [FUNC]+[LEFT]/[RIGHT] shifts all trigs of the track one step.
  - Hold [PAGE] + a trig key jumps to that page. Hold [PAGE] + trig keys 9–16 chooses which pages play and loop.
  - — [DT2 manual p.42, 87](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2, conditions**:
  - Hold a step › [TRIG PARAMETERS] page › knob H = COND.
  - Conditions: PRE, NEI, 1ST, LST, A:B, each also in negated form.
  - PROB and FILL are separate parameters on TRIG page 1, so a step can carry probability, fill and a condition at once.
  - — [DT2 manual p.48, 53](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf). SOS called these separate slots a first for Elektron. — [SOS review](https://www.soundonsound.com/reviews/elektron-digitakt-ii)
- **DT2, Euclidean**: [FUNC]+[AMP] opens the SEQUENCER menu. Two pulse generators are combined with a Boolean operator. Holding [FUNC] while turning Euclidean off converts the result to normal trigs. — [DT2 manual p.44](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **SP-404 MKII, TR-REC**: [PATTERN SELECT] › [REC] › empty pad (destination) › [REMAIN] until it blinks (TR-REC) › CTRL 2 LENGTH (1–64 bars) › [REC] › [SUB PAD]+pad picks the sample › press step pads 1–16 › turn [VALUE] for bar 2 onward › [EXIT] saves › [EXIT] stops. A four-on-the-floor kick takes about 12 presses (inferred).
  - From a playing pattern, [SHIFT]+[REC] goes straight into TR-REC.
  - Per-step controls: CTRL 1 SUBSTEP (splits a step into 2–4 sub-steps with set patterns), CTRL 2 PITCH, CTRL 3 VELOCITY, [SHIFT]+CTRL 3 START offset (−50 to 99 %).
  - [REMAIN] switches MODE between TRIG and HOLD STEP (tied steps; turns GATE on).
  - [HOLD] solos the selected pad while editing.
  - [ROLL]+CTRL 1/2/3 records knob motion into the steps.
  - [DEL]+[A/F] clears one bar of the selected pad. [DEL]+[B/G] clears one bar of all pads.
  - — [SP v5 manual p.58, 60–63, 149](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)

#### T7. Record live with quantize
- **DT2**: [RECORD]+[PLAY] starts live recording. [RECORD] + double-press [PLAY] toggles input quantize.
  - Knob moves during the take are recorded as parameter locks.
  - [NO]+[TRIG] erases trigs on that track while held, in time with the playhead.
  - [PLAY] leaves recording and keeps playing. [STOP] stops.
  - [FUNC]+[TRIG PARAMETERS] opens the QUANTIZE menu for quantizing after the take.
  - — [DT2 manual p.42–43, 87](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2 OS 1.10** added an overdub option for live recording, and an option to record parameter locks only onto existing trigs. — [SOS news](https://www.soundonsound.com/news/elektron-update-digitakt-ii-digitone-ii)
- **SP-404 MKII**: [PATTERN SELECT] › [REC] › empty pad › [REMAIN] lit (Real-Time) › set the take: CTRL 1 BPM, CTRL 2 LENGTH (1–64 bars), [VALUE] QTZ (Off, GRID 32 … GRID 4, SHUFFLE 16/8), CTRL 3 STRENGTH % › [REC] › play pads (loops and overdubs) › [EXIT] saves, [EXIT] stops. About 6 presses + settings (derived).
  - [REC] during the take switches between rehearsal (no recording) and recording.
  - [SHIFT]+[PATTERN SELECT] undoes the last input.
  - [DEL] enters an erase mode: hold pads to wipe their notes.
  - [ROLL]+pad records rolls.
  - — [SP v5 manual p.58–60, 73](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, quantize after the take**: [PATTERN SELECT] › [PATTERN EDIT] › pattern pad › [RECORD SETTING] › pads to include › CTRL 2 QTZ, CTRL 3 STR, [SHIFT]+CTRL 2/3 range start/end › [VALUE] › OK. — [SP v5 manual p.74–75](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)

#### T8. Play or record a melodic part (scale, chords)
- **DT2**: [KEYBOARD] toggles keyboard mode on the active track, which spreads its sound across the 16 trig keys.
  - [FUNC]+[KEYBOARD] opens setup: KB SCALE, ROOT NOTE, fold (out-of-scale keys removed). These settings are stored per pattern.
  - With U/D KEY MODE = KB OCT, [UP]/[DOWN] shift the octave.
  - Chords exist only on MIDI tracks: up to 4 notes per trig from an external keyboard. The OS 1.01 manual has no chord mode for audio tracks.
  - — [DT2 manual p.25, 42–43, 81](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2 OS 1.02** added NOTE PARAM, which limits step note entry to the scale. — [DT2 OS release notes](https://www.elektron.se/en/digitakt-ii-os-release-notes)
- **DT2 problem**: SOS reports that with a scale set, some Grid slices cannot be reached from the keys. — [SOS review](https://www.soundonsound.com/reviews/elektron-digitakt-ii)
- **SP-404 MKII, chromatic mode**: select the pad › [SHIFT]+pad 4 (CHROMATIC). Pads play semitones, [VALUE] shifts the range, [REMAIN] cycles the play method (LEGATO and others), [EXIT] leaves. — [SP v5 manual p.23](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, pitch per step in TR-REC**: [PITCH/SPEED] sets PITCH MODE = CHROMATIC. Press [VALUE] to choose a scale; hold and turn [VALUE] to pick a scale note for each step. — [SP v5 manual p.62](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, Sound Generator (v4.04)**: [SHIFT]+[RECORD SETTING]; 15 waveforms for basslines. — [SP v5 manual p.146](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf); [Synthtopia, Apr 2024](https://www.synthtopia.com/content/2024/04/03/roland-sp-404mk2-gets-firmware-update-for-404-day/)
- **SP-404 MKII, chords**: no chord mode found in the manual. "Harmony" is an INPUT FX only. — [SP v5 manual p.34](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **Octatrack**: CHROMATIC trig mode ([FUNCTION]+[UP]/[DOWN]) plays the track's sample pitched across the trig keys. It can live-record pitch changes. — [OT manual p.69](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

#### T9. Edit notes after recording
- **DT2**: in grid recording, hold a step and turn a knob to edit NOTE, VEL, LEN, PROB, COND or any sound parameter (a lock).
  - Hold a trig that has locks and the [PARAMETER] keys light red to show where the locks are.
  - Hold step + [LEFT]/[RIGHT] = micro timing.
  - Hold step + DATA ENTRY knob press removes one lock.
  - [TRIG]+[YES] previews a step with its locks.
  - Multiple held steps + [RECORD] copy them; hold the destination step + [STOP] pastes with the same relative spacing.
  - — [DT2 manual p.42, 47, 49, 86–87](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2 OS 1.10**: "parameter lock all active trigs" applies one edit across all trigs of a page or track. Track swap exchanges two tracks with their sequences. — [SOS news](https://www.soundonsound.com/news/elektron-update-digitakt-ii-digitone-ii); [DT2 OS release notes](https://www.elektron.se/en/digitakt-ii-os-release-notes)
- **SP-404 MKII, Microscope (v4.04)**: in TR-REC › [SUB PAD]+pad selects the sample › [PATTERN EDIT]+step pad selects a recorded note.
  - CTRL 1 picks the note within the step, CTRL 2 PITCH, CTRL 3 VELOCITY. Turning [VALUE] nudges timing. [DEL] deletes the note. [EXIT] leaves.
  - — [SP v5 manual p.64](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, pattern edit**: [PATTERN SELECT] › [PATTERN EDIT] › pad. CTRL 1 BPM, CTRL 2 LOOP START, CTRL 3 LENGTH. The [VALUE] menu has DUPLICATE (copies the pattern and joins the copy on) and CROP.
  - "Extract": [COPY] › source › destination › [REMAIN] › pick pads › [REMAIN] › [VALUE] makes a new pattern holding only the chosen pads.
  - — [SP v5 manual p.74, 77–78](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)

#### T10. Add an effect
- **DT2, per-track effects**: the [FX] page has bit reduction, overdrive, SRR with routing, and send levels for delay, reverb and chorus.
  - [FUNC]+[FX] opens the send-effect pages: delay, reverb, chorus, compressor.
  - Effects are ordinary page parameters, so they can be locked per step.
  - — [DT2 manual p.57, 87](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **SP-404 MKII**: press one of five dedicated effect buttons ([FILTER+DRIVE], [RESONATOR], [DELAY], [ISOLATOR], [DJFX LOOPER]) or [MFX]. 1 press turns it on and shows its edit screen; CTRL 1–3 are the main parameters. Holding [VALUE] while turning gives the sub-parameters. — [SP v5 manual p.28, 30](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
  - **Choosing a bus**: [BUS FX] picks the bus being set (lit = BUS 1, blinking = BUS 2). [REMAIN]+pad cycles that pad's send: orange = BUS 1, green = BUS 2, white = dry. The pad colour shows the routing. — [SP v5 manual p.28–29](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
  - **Choosing an MFX**: hold [MFX] and turn [VALUE] or CTRL 3, or press pad 1–16. [MFX]+[DJFX LOOPER] pages to effects 17+, [MFX]+[ISOLATOR] to 33+. — [SP v5 manual p.29, 148](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
  - **Momentary effects and screen hold**: holding [VALUE] + an effect button applies the effect only while held ("EFFECT GRAB"). [SHIFT]+[BUS FX] = MUTE BUS (only the effect tail sounds). [REMAIN]+effect button keeps the edit screen open. — [SP v5 manual p.30–31](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
  - **Other buses and assignment**: BUS 3/4 are master effects, set under [SHIFT]+pad 16 (EFX SET). DIRECT FX lets you put any effect on the effect buttons. INPUT FX sits under [RECORD SETTING] › [VALUE]. — [SP v5 manual p.34, 104–107](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
  - **Motion recording**: [PATTERN SELECT] › pattern pad › [REC] › [MARK] (MOTION REC START) › tweak › [EXIT]. [START/END] toggles motion playback. [DEL]+[MARK] in pattern edit erases the motion. — [SP v5 manual p.70–71](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
  - **v5.50 (April 2026)**: adds a side-chain compressor, set up in the EFX settings under a Side Chain tab: source, target, threshold, ratio, release, gain. — [CDM](https://cdm.link/sp-404mkii-does-side-chain-compression-plus-404day-videos/); [Roland 5.50 page](https://in.roland.com/support/by_product/sp-404mk2/updates_drivers/511064)
- **Octatrack, a different idea: scenes on a crossfader**:
  - [SCENE A]+[TRIG n] and [SCENE B]+[TRIG n] assign two of 16 scenes.
  - Hold [SCENE A] and turn any knob to lock that value into the scene. Hold [SCENE] + press a knob to remove the lock.
  - The crossfader interpolates every locked parameter between scene A and scene B. Scene locks take priority over step locks.
  - [FUNCTION]+[SCENE] mutes a scene.
  - — [OT manual p.13, 54–55](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

#### T11. Mix levels, mute, solo
- **DT2**:
  - The LEVEL/DATA knob sets the active track's level on the main screen.
  - [FUNC]+[MOD] opens the mixer pages.
  - [FUNC]+[TRIG n] mutes or unmutes tracks directly (2 presses).
  - [FUNC]+[TRK] enters GLOBAL MUTE mode (green keys); [FUNC]+double-press [TRK] enters PATTERN MUTE mode (magenta keys).
  - Mutes can be prepared while [FUNC] is held and take effect when it is released.
  - — [DT2 manual p.18, 26–27, 87](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
  - The OS 1.01 manual mentions no solo function (text search found no "solo").
- **SP-404 MKII**:
  - **Pad mute**: [SHIFT]+[REVERSE]+pad (3 keys at once). [SHIFT]+[REVERSE]+[REMAIN] latches the two modifiers so pads can be muted one-handed.
  - **Pad mute recording**: mutes can be recorded into a pattern (PAD MUTE MOTION REC).
  - **Levels**: [SHIFT]+bank button sets bank volume; the pitch/speed screen holds per-sample volume and pan.
  - **Monitoring**: [SHIFT]+pad 3 = CUE (headphone balance).
  - I found no mixer page and no solo in sample mode. [HOLD] solos the selected pad only inside TR-REC.
  - — [SP v5 manual p.17, 23–24, 62, 71–72, 145–146](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **Octatrack**: the [MIXER] menu has track mute and solo. [CUE]+[TRACK] sends a track to the cue outputs. — [OT manual p.12](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

#### T12. Variations: copy a pattern, chain, launch
- **DT2**:
  - **Launch**: [PTN]+[TRIG n] queues a pattern for the end of the current one ([LEFT]/[RIGHT] after [PTN] change bank).
  - **Copy without leaving the pattern**: [PTN], then [TRIG]+[RECORD] on the source and [TRIG]+[STOP] on the destination (about 5 presses, derived). [FUNC]+[RECORD]/[STOP]/[PLAY] copy, paste and clear the active pattern.
  - **Chain**: [PTN] › [FUNC]+[YES] (chain creator) › [TRIG] keys in order (up to 64 patterns) › [YES] › [PLAY]. The chain is not saved and is lost when you select another pattern.
  - **Restore point**: [FUNC]+[YES] makes a temporary save of the pattern; [FUNC]+[NO] reloads it.
  - **Fill**: hold [PAGE] = fill while held; [YES]+[PAGE] = fill for one cycle.
  - **Perform Kit**: [FUNC]+[PRESET/KIT] keeps tweaked sounds across pattern changes without saving them. [PRESET/KIT]+[NO] reloads the kit, [PRESET/KIT]+[YES] saves it.
  - — [DT2 manual p.40–41, 49–50, 52, 86–88](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
  - **OS 1.01** added quick pattern chaining within a bank. — [DT2 OS release notes](https://www.elektron.se/en/digitakt-ii-os-release-notes)
- **SP-404 MKII**:
  - **Launch**: [PATTERN SELECT] › pad queues it for the end of the current pattern. [SUB PAD]+pad changes at once. [VALUE]+pad selects without playing.
  - **Copy**: [COPY] › source pad › destination pad › [VALUE] or [COPY] (4 presses). [COPY]+[EXIT] copies a whole bank. [SHIFT]+pad 5 exchanges two patterns.
  - **Chain**: [PATTERN SELECT] › [HOLD]+pad picks a chain slot (16 per project) › pads in order (up to 16 patterns, banks allowed) › [EXIT] auto-saves. [REMAIN] toggles repeat; [START/END] picks REPEAT All/Current/Off. [SUB PAD] plays or stops the chain. [SHIFT]+[DEL] reverts unsaved chain edits.
  - — [SP v5 manual p.58, 67–68, 77–78](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **Octatrack**:
  - Each bank has 4 parts. A part holds machines, samples, track parameters, effects and 16 scenes.
  - Switching parts gives a large change of sound under the same pattern. [FUNCTION]+[CUE] reloads the part's saved settings.
  - [FUNCTION]+[MIDI] opens the PARTS menu.
  - — [OT manual p.12, 17](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

#### T13. Arrange a song
- **DT2**: song mode is present in the OS 1.01 manual, so it has been there since launch.
  - **Steps**: [SONG]+[TRIG n] picks a song › [FUNC]+[SONG] opens SONG EDIT › for an empty song choose INSERT ROW or CREATE ROWS FROM CHAIN (turns the current chain into rows) › [FUNC]+[DOWN] adds a row (a copy of the selected row), [FUNC]+[UP] deletes one › arrow keys edit pattern, repeats, length, tempo, mutes and label › [NO] exits.
  - **Limits**: up to 99 rows and 16 songs per project. The END row is set to STOP or LOOP.
  - **Playback shortcuts**: [SONG]+[LEFT] loops the current row; [SONG]+[UP]/[DOWN] chooses the next row.
  - **Row edits**: [FUNC]+[RECORD]/[STOP]/[PLAY] copy, paste and reset rows.
  - **Saving**: songs auto-save into the project, but the project still has to be saved.
  - — [DT2 manual p.50–52, 88](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **SP-404 MKII**: no song mode. A pattern chain (16 patterns) is the longest structure.
  - **Bounce a chain to a sample**: [PATTERN SELECT] › [COPY] › [HOLD]+pad (the chain) › destination pad › [COPY] or [ENTER].
  - **Resample a chain**: possible with effects included.
  - — [SP v5 manual p.67–70](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **Octatrack**: [FUNCTION]+[PATTERN] opens the arranger; there are 8 arrangements per project. In ARRANGER mode, [FUNCTION]+[BANK] opens the arranger menu (EDIT and others). — [OT manual p.13, 17, 88](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

#### T14. Undo
- **DT2 (OS 1.01)**: no general undo.
  - Repeating a paste or clear key combination undoes it. The clipboard holds one item.
  - [FUNC]+[YES]/[NO] temporarily saves and reloads the pattern.
  - [PARAM]+[NO] reloads a parameter page; [TRK]+[TRIG]+[NO] reloads a preset; [PRESET/KIT]+[NO] reloads a kit in Perform Kit mode.
  - — [DT2 manual p.19, 49–50, 52–53, 87](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **SP-404 MKII**:
  - [SHIFT]+[PATTERN SELECT] = undo, only while recording a pattern; in looper mode it is undo/redo.
  - [SHIFT]+[DEL] reverts chain edits.
  - TRUNCATE and other sample processing cannot be undone.
  - [SHIFT]+[COPY] protects a bank.
  - — [SP v5 manual p.42, 45, 60, 68, 79, 146](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)

#### T15. Save, export, bounce
- **DT2**:
  - [FUNC]+[SETTINGS] saves the project. Patterns are saved permanently via SETTINGS › PATTERN › SAVE TO PROJ.
  - Bouncing is done by resampling (SRC = MAIN L R or TRK1–16).
  - Samples go to a computer with Elektron Transfer. Backup is by SysEx dump.
  - — [DT2 manual p.50, 68, 73–79](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **SP-404 MKII**:
  - **Export samples**: [SHIFT]+pad 13 › EXPORT to SD-CARD › SAMPLE › pads.
  - **Bounce a pattern**, without effects and silent: [COPY] › pattern pad › [PATTERN SELECT] › destination pad › [VALUE]/[COPY]. **Resampling** a pattern keeps the effects.
  - **MULTIPAD EXPORT** writes one WAV stem per pad from a pattern: [SHIFT]+pad 14 › EXPORT to SD-CARD › MULTIPAD › pattern pad › [VALUE].
  - **BACKUP** stores up to 64 sets per SD card.
  - — [SP v5 manual p.65–67, 113, 117–118](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)

### Inferences
- **Fastest tasks on the SP-404 MKII** (3–4 presses): sample, resample and skip-back. The device asks for a destination by blinking the empty pads, and the press that picks the pad also starts or commits the take.
- **Slowest tasks on the SP-404 MKII**: anything that goes through the [VALUE] menu (import, export, auto-mark, chop assign).
- **Digitakt II**: sound editing is the fastest part, because every parameter is 1 page key + 1 knob and can be locked per step. Sample loading (OS 1.01) and project management were the slowest.
- **Undo**: neither device has a general undo. Both offer narrow, scoped restore points:
  - Digitakt II: repeat the paste/clear combination, temporary pattern save/reload, page and kit reloads.
  - SP-404 MKII: undo inside pattern recording and the looper.
- **Arrangement**: the SP-404 MKII has no song layer beyond 16-pattern chains. Users who need more bounce chains to samples.

### Gaps
- **Missing manual**: no DT2 manual newer than OS 1.01 was found (the current OS is 1.17). Not verified for later OS versions:
  - the presses for the OS 1.10 load-from-browser path;
  - the slice editor and Slice Trig Mode presses of OS 1.15;
  - whether the copy and undo rules changed after OS 1.01.
- **Octatrack MKII**: MKII-specific key labels were not checked; the manual used is the DPS-1 OS 1.40A edition.
- **Presses not counted**: SP-404 DJ mode tasks, and DT2 menu scroll lengths.
- **New project on the SP-404**: no explicit "new project" step was found in the manual.

---

## Q2. Global conventions that keep tasks short

### Takeaway
- **Digitakt II**: a small grammar. One [FUNC] modifier opens secondary functions and menus. "Scope key + [RECORD]/[STOP]/[PLAY]" means copy/paste/clear at every level, and "hold the step + turn a knob" means a lock.
- **SP-404 MKII**: hold-modifier families. [SHIFT] + any of the 16 pads opens 16 printed functions. [REMAIN] widens an edit to the whole bank, [COPY] widens it to the mute group, and the pads select things on every screen. On edit screens, CTRL 1–3 are the three main parameters of the current screen.
- **Octatrack**: one [FUNCTION]+[UP]/[DOWN] switch turns the 16 trig keys into different instruments (slots, slices, notes, mutes).

### Cited Findings
- **DT2, the [FUNC] convention**: hold [FUNC] and make a short press on the second key; secondary functions are printed on the panel. — [DT2 manual p.19](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2, copy/paste/clear**: [RECORD] = copy, [STOP] = paste, [PLAY] = clear, combined with the scope key:
  - [FUNC] = pattern;
  - [TRK] = track sequence (in grid recording) or preset (otherwise);
  - [TRIG] = step with its locks;
  - [PAGE] = sequencer page;
  - [PARAMETER] key = that page's parameters;
  - in SONG EDIT, [FUNC] = row.
  - Repeating a paste or clear undoes it. — [DT2 manual p.19, 49, 86–88](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2, [FUNC] + parameter-page keys open related menus**: TRIG › QUANTIZE, SRC › MACHINE, FLTR › SETUP, AMP › SEQUENCER (Euclidean), FX › SEND FX, MOD › MIXER, PAGE › PAGE SETUP, KEYBOARD › keyboard setup. — [DT2 manual p.87](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2, the same operations on every page**: [PARAM]+[YES] randomises, [PARAM]+[NO] reloads to saved, [PARAM]+[PLAY] resets to defaults, knob press + [NO] resets one parameter. — [DT2 manual p.53, 87–88](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2, fixed knob positions**: the manual names a knob letter for each job. Knob H is COND on TRIG page 1; knob D picks the sample on the SRC page; knobs E/H trim start/end after sampling; knob A sets the sampling source. — [DT2 manual p.48, 68–70](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **DT2, locks work everywhere**: hold a step and turn any knob to set a lock. A lock trig ([FUNC]+[TRIG]) carries locks without a note. Up to 80 different parameters can be locked per pattern. — [DT2 manual p.47](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)
- **SP-404 MKII, [SHIFT] + pad 1–16 = 16 printed functions**:
  - pads 1–4: FIXED VELOCITY, 16 VELOCITY, CUE, CHROMATIC;
  - pads 5–8: EXCHANGE, INIT PARAM, PAD LINK, MUTE GROUP;
  - pads 9–12: METRONOME, COUNT-IN, TAP TEMPO, GAIN;
  - pads 13–16: UTILITY, IMPORT/EXPORT, PAD SETTING, EFX SETTING.
  - [SHIFT] + function buttons gives a second layer: ENVELOPE, CHOP, UNDO, PING-PONG, GATE ALL, SYNC ALL, TR-REC, PROJECT, MUTE BUS, PAUSE.
  - — [SP v5 manual p.145–146](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, the other modifiers**:
  - [REMAIN]: per-pad bus send, whole-bank bus, bank-wide parameter edits, holding the effect screen, swapping BUS 1/2.
  - [VALUE] held: + pad selects without sound; + effect button = momentary effect; + [GATE] = one-shot toggle.
  - [DEL] held: + [MARK] erases effect motion, + [REVERSE] erases mute motion, + [EXIT] deletes the bank.
  - [COPY] held: mute-group edits; + [EXIT] copies a bank.
  - — [SP v5 manual p.146–148](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, latches for long chords**: [SHIFT]+[REVERSE]+[REMAIN] latches pad-mute mode. In DJ mode, [SHIFT]+[REMAIN] latches [SHIFT] for marker playback. [SHIFT]+[REMAIN] held 3 s gives LIVE MODE, which disables the sampling and edit buttons during a performance. — [SP v5 manual p.24, 26, 146, 148](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, pads as the selector, with colour as state**:
  - The pads choose the sample, pattern, project, chain slot, step, marker, velocity level (16 VELOCITY) and pitch (CHROMATIC).
  - Empty destinations blink red; pattern pads light purple; bus routing shows as orange/green/white; muted pads light red.
  - — [SP v5 manual p.23, 29, 34, 58](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **SP-404 MKII, per-sample state on lit toggle buttons**: GATE, LOOP, REVERSE and BPM SYNC are each one press after selecting the pad. — [SP v5 manual p.18–21](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)
- **Octatrack, copy/paste/clear**: [FUNCTION]+[REC]/[STOP]/[PLAY] copy, paste and clear in many menus — the same keys as on Elektron's later devices. — [OT manual p.13](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)
- **Octatrack, trig modes**: [FUNCTION]+[UP]/[DOWN] cycles TRACK, CHROMATIC, SLOTS, SLICES, QUICK MUTE and DELAY CONTROL. Each gives the 16 trig keys a different job, and live recording turns key presses into locks. — [OT manual p.69–71](https://elektron.se/wp-content/uploads/2024/09/Octatrack-User-Manual_ENG-OS1.40A_220204.pdf)

### Inferences
- **Elektron is short because of one grammar**: a scope key plus three transport keys gives copy/paste/clear at every level, and the same holds for randomise, reload and reset. Once you learn the grammar, it covers every page.
- **SP-404 is short because of 16 printed shortcuts and pad selection**, but the modifiers are overloaded. For example, [REMAIN] means "bank-wide" on one screen, "record mode" on another and "repeat" on a third. That ties in with the "cryptic shortcuts" complaints in Q3.
- **Both devices show state on the keys themselves**: lit or blinking keys, colours, and inverted graphics for locked values. This replaces a confirmation screen.

### Gaps
- Not verified: whether DT2 OS 1.10–1.17 added new global combinations beyond the release-note items (metronome shortcut; [FUNC]+[UP]/[DOWN] for Outbox 8 channels in 1.17).

---

## Q3. Praise and criticism on speed, menu depth and discoverability; firmware changes through late 2026

### Takeaway
- **Digitakt II praise**: reviewers call it fast once learned. Perform Kit and the separate PROB/FILL/COND slots are singled out.
- **Digitakt II criticism**: the pool-then-track sample loading (OS 1.01; fixed in OS 1.10), assigning modulation through a long list, and the weak slicer (Grid only, until the Slice machine in OS 1.15).
- **SP-404 MKII praise**: eyes-free pad play and skip-back.
- **SP-404 MKII criticism**: cryptic shortcut chords, some menu diving, a limited step sequencer, and only a few knobs.
- **Firmware, Digitakt II through late 2026**: Slice machine (1.15, June 2025), then Outbox 8 support (1.16–1.17).
- **Firmware, SP-404 MKII through late 2026**: Loop Capture, Microscope and Sound Generator (4.04, April 2024); Serato (5.00, April 2025); side-chain compressor and exFAT (5.50, April 2026).

### Cited Findings
#### Digitakt II reviews and users
- **SOS review (Simon Sherbourne, Nov 2024)**:
  - The architecture takes time to learn, then you can work quickly.
  - Browsing kits and presets without filling the pool makes loading more immediate.
  - Storage samples must first go to the pool and then be found from a track (criticised).
  - Modulation assignment through a long list is the main UI complaint.
  - Sampling: 66 s stereo, and the length set in steps gives bar-accurate grabs. The inputs cannot be chosen individually.
  - Perform Kit is a big gain for performing, though keeping the changes still means saving a kit and reloading patterns.
  - Separate PROB/FILL/COND slots were called a first for Elektron. He would like conditions that change pitch or retrig rather than only play or skip.
  - Euclidean sequences can be predictable.
  - Song mode now has its own button and playlists patterns with adjusted loops and lengths.
  - The Octatrack still has true slicing, multiple inputs and scenes, which the Digitakt II lacks.
  - — [SOS review](https://www.soundonsound.com/reviews/elektron-digitakt-ii)
- **Elektronauts reaction to OS 1.15** was almost entirely positive. MusicRadar called the lack of manual slicing a key shortcoming before 1.15. — [Elektronauts 1.15 thread](https://www.elektronauts.com/t/os-upgrade-digitakt-ii-1-15/235062/); [MusicRadar](https://www.musicradar.com/music-tech/samplers/digitakt-iis-new-firmware-update-adds-a-major-user-requested-feature-and-finally-lets-it-step-out-of-the-shadow-of-the-original)

#### Digitakt II firmware (the release notes give no dates; dates come from the press)
| OS | Date | Main features |
|---|---|---|
| 1.01 | — | Quick pattern chaining within a bank; choose which pages play and loop in grid recording; PERSONALIZE menu; option to turn off auto-copy when adding pages; U/D KEY MODE; VELOCITY TO VOL. |
| 1.02 | — | NOTE PARAM (step notes limited to the scale); page loop indicators. |
| 1.03 | — | Overbridge 2.13. |
| 1.10 | SOS news 22 Mar 2025 | Comb+ filter; KEY TRACKING mod; mono sampling; load samples to a track from the Sample browser; sound renaming; track swap; live-record overdub; p-lock all active trigs; tap tempo via MIDI note; load a kit to all empty patterns; metronome shortcut. |
| 1.15 | 25 Jun 2025 | Slice machine (64 slices, grid or transient, slice editor, linear/random locks, Slice Trig Mode). |
| 1.15A–C | — | Fixes and production-process updates. |
| 1.16 / 1.17 | — | Outbox 8 support. In 1.17, the main outputs can go through Outbox 8. |

- The release-notes page was last updated 1 Oct 2026; 1.17 is the latest listed. — [DT2 OS release notes](https://www.elektron.se/en/digitakt-ii-os-release-notes); [SOS news](https://www.soundonsound.com/news/elektron-update-digitakt-ii-digitone-ii); [Elektronauts 1.15](https://www.elektronauts.com/t/os-upgrade-digitakt-ii-1-15/235062/)
- **Song mode** is in the OS 1.01 manual, so the Digitakt II had it from launch. The original Digitakt and its siblings got song mode through a 2023 OS update (CDM and SOS headlines; not read in full). — [DT2 manual p.50](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf); [CDM](https://cdm.link/elektrons-song-mode-os-updates-at-a-glance/)

#### SP-404 MKII reviews and users
- **MusicRadar review (updated 4 Apr 2025)**:
  - The workflow is praised because almost everything can be done without looking at the screen, and project loading is very quick.
  - The OLED shows waveforms.
  - There is "a bit of menu diving" compared with earlier models.
  - The sequencer is still fairly limited compared with other grooveboxes; most users tap pads live rather than use it.
  - Four knobs limit hands-on control.
  - Skip Back is praised.
  - — [MusicRadar review](https://www.musicradar.com/reviews/roland-sp-404-mkii)
- **MusicTech review**: Roland kept the quick two-button shortcuts and avoided too much menu diving. It is not always clear which knob does what in menus. (Seen in a search summary only, not read in full.) — [MusicTech review](https://musictech.com/reviews/hardware-instruments/roland-sp-404mkii-review/)
- **Thomann user reviews** mention sluggish software, many cryptic shortcuts, a limited sequencer, and complex shortcuts that feel like programming. (Search summary; not read in full.) — [Thomann reviews](https://www.thomann.co.uk/roland_sp_404mkii_reviews.htm?rating=3)
- **r/SP404 thread (Sep 2024)**: one user was repeatedly put off by the step sequencer and by having to learn every menu function. Read via a Reddit mirror, from a search summary. — [r/SP404 thread (mirror)](https://lr.us.psf.lt/r/SP404/comments/1fpvhj1/constantly_being_put_off_by_the_step_seq_minirant)
- **Elektronauts**: some users found the shortcuts irritating at first; others said they make sense with use. (Search summary; the exact page holding each comment was not confirmed.) — [Elektronauts SP-404 Mk2 thread](https://www.elektronauts.com/t/roland-sp-404-mk2-part-1/161021?page=74)

#### SP-404 MKII firmware
- **Before v2.00**: the v1.13 HTML manual has a pattern sequencer with real-time recording, pattern chain and DJ mode, but no TR-REC. — [Roland HTML manual v1.13 contents](https://static.roland.com/manuals/sp-404mk2_reference/eng/index.html)
- **v2.00**: the v2.00 manual has a "Creating a New Pattern (TR-REC)" page. — [Roland v2.00 TR-REC page](https://static.roland.com/manuals/sp-404mk2_reference_v200/eng/35684388.html) (seen in search results)
- **v4.04 (404 Day, April 2024)**: Loop Capture looper, modelled on the SP-555; Groove (from the VP-9000); Koala Sampler controller mode; Sound Generator (15 waveforms); Microscope editing in TR-REC; Sample Merge; preset-length sampling; bounce of pattern chains; Multipad Export (listed by one source). — [Synthtopia](https://www.synthtopia.com/content/2024/04/03/roland-sp-404mk2-gets-firmware-update-for-404-day/); [CDM](https://cdm.link/2024/04/roland-sp-404mkii-404/); [MusicRadar news](https://musicradar.com/news/sp-404-update)
- **v5.00 (April 2025)**: Serato DJ Lite, Serato DJ Pro (paid upgrade) and Serato Studio integration — stems, hot cues, loops, beat jump and roll, SP effects on Serato audio. — [MusicRadar](https://musicradar.com/music-tech/happy-404-day-rolands-latest-sp-404-mkii-update-turns-its-legendary-sampler-into-a-serato-dj-controller); [Roland 5.00 page](https://tw.roland.com/support/by_product/sp-404mk2/updates_drivers/509826)
- **v5.50 (404 Day, 4 April 2026)**: built-in side-chain compressor (EFX settings, Side Chain tab) and exFAT SD cards. — [CDM](https://cdm.link/sp-404mkii-does-side-chain-compression-plus-404day-videos/); [Bonedo](https://www.bonedo.de/artikel/roland-sp-404-mkii-firmware-update-2-0/); [Roland 5.50 page](https://in.roland.com/support/by_product/sp-404mk2/updates_drivers/511064)
- **v5.51 (April 2026) and v5.52 (June 2026)**: the 5.52 note says only the version number changed. (Search summary.) — [Roland 5.52 page](https://www.roland.com/ro/support/by_product/sp-404mk2/updates_drivers/174cc2fc-ddb2-4128-87a0-848b882cdcea/)

### Inferences
- **Complaints aimed at the main controls**: SP-404 users criticise the hidden chords and the step sequencer, not the sampling path. Digitakt II users criticise the extra stages around the main controls (sample pool, modulation list), not the main controls themselves.
- **Updates have shortened the slow paths**: DT2 OS 1.10 removed the pool-then-track step and added overdub. SP v4.04 added Microscope to fix after-the-fact note editing, and Loop Capture for looping.

### Gaps
- No full v2.00 or v3.00 change lists were found for the SP-404 MKII.
- No dates were found for DT2 1.01–1.03 or 1.16–1.17.
- No user data (surveys, measured times) were found; all opinion here comes from reviews and forum posts.

---

## Q4. Which ideas transfer to a 4x4-pad device with about 3 soft keys and 4 encoders (Melodee on the MPC Sample)

### Takeaway
The SP-404 MKII is the closer hardware match: 16 pads, few knobs (CTRL 1–3 + VALUE), and a small screen. Its best patterns are:
- the empty pad blinks, and pressing it picks the destination and starts the take;
- holding a modifier while pressing a pad opens a printed function;
- "hold a key while turning" applies the edit to a group.

The ideas worth taking from Elektron are its grammar: one scope modifier plus the same three actions (copy/paste/clear), "hold the step + turn the encoder" for a lock, and fixed encoder positions. The Octatrack adds two pad-reuse ideas: switching what the 16 pads mean (slots, slices, notes, mutes) and a crossfader that morphs between scenes.

### Cited Findings (what Melodee already has, from the local notes, read-only)
- **Elektron sequencer features already built**: per-track SPEED ×1/64–×4, track direction FWD/REV/RND, and per-step SOUND/SLICE/PLAY (sample and slice per step). — local note melodee-elektron-seq-mocks.md (core 5360711, app e62936e)
- **Recall (built 2026-11-29)**: SP-style skip-back with a 25 s–4 min buffer. FREE pattern length grows a bar at a time during a take. — local note melodee-free-length-proposal.md (core 06dfd67, app a43df9d; f279276)

### Inferences
The press counts referred to below are from Q1.

1. **Blinking empty pad as the destination prompt, with commit on the same press** (SP-404 sampling, resampling, skip-back, looper save; 3–4 presses). Any "where does this go?" step in Melodee can become: show empty pads blinking, the press picks the pad, and that press commits. This avoids a destination list. Melodee's Recall already fits this; check whether its "grab to pad" path has a confirm step it does not need.
2. **One copy/paste/clear grammar.** On a device with no spare transport keys, a single COPY or ERASE key can stand in for Elektron's [RECORD]/[STOP]/[PLAY] roles, with the scope set by what is held:
   - hold a step = that step and its locks;
   - hold a track key = the track;
   - nothing held = the pattern.
   - Pressing the same combination again undoes it, as on Elektron.
   - Melodee has contextual Erase/Copy (memory index: 75803d2). This should be compared with Elektron's rule that one combination works on every page.
3. **Hold the step + turn the encoder = lock, on every page.** Add separate slots for probability, fill and condition, which SOS praised. Melodee's Step Edit LOCK card already exists; the Elektron lesson is that a lock should not need a mode change.
4. **Fixed encoder positions.** On the SP-404, CTRL 1/2/3 always hold the three main parameters of the current screen, and VALUE is always list, menu and confirm (press = OK). On the DT2, the manual can say "knob H = COND" because positions never move. With 4 encoders, keep for example K4 (or the wheel) as list/confirm everywhere, and use K1–K3 as the three main parameters in a stable order (position or start, amount, value or end). This is a design inference, not a measured result.
5. **16 printed Shift functions on the pads** (SP-404 [SHIFT]+pad 1–16). The MPC Sample panel has printed Shift labels (memory: mpc-sample-panel-layout). Where a function has no printed key, a fixed pad map with a screen legend copies the SP-404 approach without hidden chords.
6. **Switchable pad roles** (Octatrack TRACK/CHROMATIC/SLOTS/SLICES/QUICK MUTE; DT2 keyboard mode and Slice Trig Mode). Live recording in any of these modes writes locks: a sample lock, a slice (STRT) lock, or a note. This gives "rearrange slices by playing" in one take.
7. **Chop.** Several ways to fill the pads from one sample:
   - SP-404: tap-to-mark while listening (pads 2–16 blink, one tap per marker);
   - SP-404 AUTO MARK: divisions 2–16, level, or transient HARD/MID/SOFT;
   - SP-404 "assign to pads starting at pad N", with GATE on CTRL 3;
   - DT2/OT LINEAR LOCKS and RANDOM LOCKS: one command places slices onto existing trigs, and each repeat re-randomises.
   Of these, random locks is the cheapest add-on for a sequencer that already has per-step SLICE.
8. **Safe, tweak-and-revert performing**:
   - DT2 Perform Kit (keep sound tweaks across pattern changes without saving);
   - temporary save and reload of a pattern;
   - SP-404 EFFECT GRAB (an effect sounds only while held), MUTE BUS (tails only) and LIVE MODE (locks out edit keys).
   Each of these is one combination, and each removes the fear of losing work without needing a general undo.
9. **Group edits by holding a key** (SP-404: [REMAIN] while turning = whole bank, [COPY] while turning = mute group). With few encoders, "hold X while turning = apply to all pads in the bank" removes per-pad repetition.
10. **Queued vs immediate launch on the same pad** (SP-404 pad queues, [SUB PAD]+pad changes at once; DT2 queues at the pattern end), with chain → song conversion (DT2 CREATE ROWS FROM CHAIN). A chain played live becomes the first draft of a song in one press.
11. **Motion recording into patterns** (SP-404 EFX MOTION REC via [MARK] during a recording; PAD MUTE MOTION REC). This gives automation without a step editor and suits a small screen.
12. **What to avoid**:
    - 3-key chords (SP [SHIFT]+[REVERSE]+pad mute), which users call cryptic;
    - modifiers whose meaning changes from screen to screen (SP [REMAIN]);
    - a two-stage "pool, then track" load (DT2 OS 1.01, removed in OS 1.10);
    - long flat lists for assignment (DT2 modulation, criticised by SOS).
    Where a chord stays, give it a latch, as the SP-404 does.

### Gaps
- No source measures task times or error rates, so the value of each pattern for Melodee is inferred from press counts and review comments.
- The local Melodee notes were read only for the two items above. This file does not compare each Melodee page's press counts against the tables in Q1.
