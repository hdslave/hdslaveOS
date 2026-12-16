# Stock MPC Sample (firmware 1.4) workflow baseline, with MPC 3.x step-saving ideas

Scope note: as of 2026-12-09. Akai's online MPC Sample guide is still "Manual Version 1.3.0 (RevA)" ([index](https://www.akaipro.com/guides/mpc-sample/index.htm)), so press sequences below come from the 1.3 guide. 1.4 changes come only from the 1.4.0 release notes. Where a guide page does not describe a step, that is said, not filled in.

Counting rule used in this file (my own convention, not Akai's): **P** = one discrete press (button, pad tap, encoder push; a SHIFT + key chord counts as 1 P). **T** = one turn gesture of the encoder or a K knob (any number of detents). Holds are noted separately. All P/T totals are **inferred by counting the guide's steps**. Akai publishes no counts.

## Q1. Press-counted task flows T1–T15 on stock MPC Sample 1.4 (with MPC 3.x where notably shorter)

### Takeaway
Stock MPC Sample flows are short: most tasks take 1–5 presses. The sample-centred jobs are shortest: Recall (1 P), Chop (3 P, slices land on pads 1–16 at once), and Sample Record (3 P). The weak spots are melodic work (no keygroups; 16 Levels Tune only, scales since 1.4), note editing (list-style Step Edit), song building (2 P per step, no repeats field), and export (stereo mixdown only, no stems). Name entry is the slowest common step: one encoder turn and one push per character.

### Cited Findings

**T1 New / open / save project**
- New project: SHIFT + PAD 16 (Project) → turn ENCODER to New Project → push ENCODER → B3 to confirm clearing unsaved changes (B1 cancels). ≈ 3 P + 1 T (+1 P if unsaved). [Tutorial](https://www.akaipro.com/guides/mpc-sample/tutorial.htm); [Project](https://www.akaipro.com/guides/mpc-sample/project.htm)
- Load: SHIFT + PAD 16 → Load Project → pick category Demos / Kits / User → pick item. In Kits, an ENCODER push loads the kit with four default sequences, and B3 (Load Kit) loads only the samples. ≈ 4–5 P + 2–3 T. [Project](https://www.akaipro.com/guides/mpc-sample/project.htm)
- Save: SHIFT + PAD 16 → Save Project → name entry (ENCODER turn + push per character, SHIFT for capitals, −/+ move the cursor, B2 erases a character, SHIFT + B2 erases all) → B3 Do It. Shortest case: ≈ 3 P + 1 T, plus per-character cost. [Project](https://www.akaipro.com/guides/mpc-sample/project.htm)
- An autosave runs in the background, and the project reloads at its last state after a power cycle. Save Project copies the stored files to internal or external storage. [Project](https://www.akaipro.com/guides/mpc-sample/project.htm)
- The guide describes no Save As. [Project](https://www.akaipro.com/guides/mpc-sample/project.htm)
- SD Card Access (Project menu, added in 1.2) mounts the card over USB, and no other mode works while it is on. [Project](https://www.akaipro.com/guides/mpc-sample/project.htm); [CDM](https://cdm.link/mpc-sample-updates/)
- On stock, a project is one kit stored on the internal drive. [Local guide: coming-from-the-stock-mpc-sample.md](docs/guide/coming-from-the-stock-mpc-sample.md)

**T2 Load a sample onto a pad**
- Tap target pad → SAMPLE SELECT → turn ENCODER to a folder → push to open → turn to a sample (it previews if Preview is on) → push ENCODER to load to the pad → SAMPLE SELECT to return. ≈ 5 P + 2 T. [Tutorial](https://www.akaipro.com/guides/mpc-sample/tutorial.htm)
- In the browser, B3 toggles automatic preview, B1 goes back, B2 switches Internal / External (SD). The default location is MPC-Sample/Samples. −/+ also scroll. [Loading and Saving Samples](https://www.akaipro.com/guides/mpc-sample/loading_and_saving_samples.htm)
- 1.4: hold SHIFT in the Sample Select browser to show a Preview Volume slider. [1.4.0 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf)
- MPC 3.x comparison (touchscreen): Browse → Places tab → drive → sample → tap Load. [Akai support](https://support.akaipro.com/en/support/solutions/articles/69000859300-mpc-series-convert-your-chopped-samples-into-a-drum-program)

**T3 Record a sample onto a pad (line in, mic, USB, resample; threshold; auto-assign)**
- SAMPLE RECORD → (B1 monitor Off/Auto/On; K1 source Mic / Rear / Rear L / Rear R / Resample / USB / USB L / USB R; K2 length Free or Seq; K3 threshold) → tap the destination pad to start → tap the same pad, STOP, or SAMPLE RECORD to stop. With defaults already set: ≈ 3 P. Each setting change adds 1 P or 1 T. The guide describes no separate arm step. [Sample Record Mode](https://www.akaipro.com/guides/mpc-sample/sample_record_mode.htm)
- Source, threshold and monitor start at the values in Input Configuration (SHIFT + SAMPLE). [Sample Record Mode](https://www.akaipro.com/guides/mpc-sample/sample_record_mode.htm); [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)
- With Seq length and playback running, recording starts at the end of the current loop. Tapping other pads during recording chops the take. [Sample Record Mode](https://www.akaipro.com/guides/mpc-sample/sample_record_mode.htm)
- Stopping with SAMPLE RECORD returns to Sample Mode with the new sample selected. Stopping with the pad or STOP stays in Sample Record. [Sample Record Mode](https://www.akaipro.com/guides/mpc-sample/sample_record_mode.htm)
- Recall: SHIFT + SAMPLE RECORD puts the last 25 s of the selected source on the next available pad (1 P, auto-assigned). [Sample Record Mode](https://www.akaipro.com/guides/mpc-sample/sample_record_mode.htm)
- Resample the whole sequence: SHIFT + PAD 11 (Resample), then press the target pad (2 P). [Editing Sequences](https://www.akaipro.com/guides/mpc-sample/editing_sequences.htm)
- 1.4: a sequence-length recording now plays back automatically when it ends, and a sequence event is added. [1.4.0 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf); [Sonicstate](https://sonicstate.com/news/2026/11/25/akai-professional-updates-mpc-sample/)
- 1.4 also fixed recording when several pads are pressed at once in Sample Record, and pad lighting in sequence-length recording. [1.4.0 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf)
- SOS (pre-1.4) complained that a captured loop did not play automatically after recording. 1.4 addresses this for sequence-length takes. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)

**T4 Chop a sample to pads**
- SAMPLE → select the pad (hold SAMPLE + pad selects without playing) → CHOP. The sample is chopped by the current chop type between Start and End, and pads 1–16 play slices 1–16 at once. ≈ 3 P. [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm); [Sample Mode](https://www.akaipro.com/guides/mpc-sample/sample_mode.htm)
- Chop knobs: K1 slice Start, K2 slice End, K3 Chop Type (Threshold, Regions 4/8/16, Manual), SHIFT + K3 Threshold 0–100% (higher gives fewer slices). SHIFT + K1/K2 zoom. Changing type or threshold costs 1 T. [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm)
- Manual: tap PAD 1 to start playback and set the first slice, then tap pads during playback to add slices, up to 16 per sample. [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm)
- Slice edits: SHIFT + B1 Extract (selected slice becomes a new sample on the next free pad, original unchanged). SHIFT + B2 Split. SHIFT + B3 Merge into previous. ERASE + pad removes a slice. Any slice edit switches the type to Manual. Slice edits **cannot be undone**. [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm)
- CHOP again exits chop mode. [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm)
- There is no "Beats/BPM" chop type on MPC Sample. The guide lists only Threshold, Regions and Manual. [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm); [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- SOS: chopping needs "no further steps" (no Convert), unlike other MPCs. The 16-slice cap applies "for no immediately obvious reason". [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- MusicRadar: all slices share the original pad's pitch and filter settings. The reviewer wanted slices assignable to new slots. [MusicRadar](https://www.musicradar.com/music-tech/samplers/the-closest-thing-akai-has-released-to-a-vintage-mpc-in-decades-akai-mpc-sample-review)
- MPC 3.x comparison: Menu → Sample Edit → tap Trim tab to switch to Chop → Threshold → SHIFT + Convert → "New Drum Track Using Slices" → Do It → Main. That is ≈ 7 touch/press actions before slices are on pads. [Akai support](https://support.akaipro.com/en/support/solutions/articles/69000859300-mpc-series-convert-your-chopped-samples-into-a-drum-program)
- MPC desktop/standalone chop modes also include BPM (bars/beats). A Non-Destructive Slices convert option exists. [SOS slicing techniques (Oct 2021)](https://www.soundonsound.com/techniques/sample-slicing-beatmaking-hardware)
- MPC 3.7 adds a "Default Chop Button Mode" for MPC XL's CHOP key. An unsliced sample enters Chop with the user's chosen mode, and a sliced one enters Manual. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)

**T5 Trim / tune / reverse / envelope a pad sound**
- Pages: B1 cycles Trim → Mix → Amp Env. B2 cycles Tune → Play. B3 cycles Filter → Filt Env. Each press moves one page in the cycle. ENCODER push cycles the K1–K3 focus (SHIFT + push goes back), and ENCODER turn or −/+ edits the focused value. [Sample Mode](https://www.akaipro.com/guides/mpc-sample/sample_mode.htm)
- Trim: SAMPLE → pad → K1 Start, K2 End, K3 Loop. ≈ 2 P + 2 T. SHIFT + K1–K3 zoom. SHIFT + B1 Loop Lock. SHIFT + B2 Normalize (added in 1.3). Destructive trim: SHIFT + PAD 13 (1 P). [Sample Mode](https://www.akaipro.com/guides/mpc-sample/sample_mode.htm); [Tutorial](https://www.akaipro.com/guides/mpc-sample/tutorial.htm); [1.3 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.3%20Release%20Notes.pdf)
- Tune: B2 → K1 Semi, K2 Fine, K3 Warp. SHIFT + K3 sets # Beats. Warp mode (Time Stretch / Pitch) is SHIFT + PAD 15. ≈ 3 P + 1 T from another page. [Sample Mode](https://www.akaipro.com/guides/mpc-sample/sample_mode.htm)
- Amp Env (on B1 after Trim and Mix): K1 Attack, K2 Decay (One Shot) or Release (Note On), SHIFT + K2 Decay From, K3 Vel Sens. Filter Env is on B3 after Filter. [Sample Mode](https://www.akaipro.com/guides/mpc-sample/sample_mode.htm)
- Reverse: SHIFT + LOOP (1 P). Loop: LOOP (1 P). Note On / One Shot: SHIFT + CHOP (1 P). [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm)
- Fader: SHIFT + PAD 9 picks one of Pad Volume, Pad Pan, Pad Tune, Pad Amp Attack, Pad Amp Decay/Release, Pad Filter Cutoff or Kit Volume (B3 turns fader control on/off). The fader then sets that value for the selected pad. [Fader](https://www.akaipro.com/guides/mpc-sample/fader.htm)
- 1.3 added Knob Takeover modes (Pickup / Scaled / Instant) in MIDI Config (SHIFT + PAD 8), set separately for knobs, Knob FX and the fader. Default is Scaled for knobs and Knob FX and Pickup for the fader. [1.3 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.3%20Release%20Notes.pdf)

**T6 Step-program a drum pattern**
- Stock has no 16-step grid. Step Edit (SHIFT + SEQ) is an event stepper. The ENCODER moves one Q step at a time (K2 sets Q). −/+ or a pad tap selects an event on the step. K3 sets velocity, the FADER nudges timing, B3 deletes the event, and K1 sets sequence length. [Step Edit](https://www.akaipro.com/guides/mpc-sample/step_edit.htm)
- The guide page does not say how to add a new note in Step Edit. [Step Edit](https://www.akaipro.com/guides/mpc-sample/step_edit.htm)
- SOS calls step editing "primitive", a MIDI-list-style editor with no pad-based step sequencing. Notes from Chop or 16 Levels pads cannot be added in it. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- 1.4: "Preview" in Step Edit plays each event as you move through the sequence. [1.4.0 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf)
- In practice the stock route to a drum pattern is live recording with Record Quantize (see T7). [Sequence Mode](https://www.akaipro.com/guides/mpc-sample/sequence_mode.htm)
- MPC 3.7 (MPC XL / Live III), for comparison:
  - The hardware 1–16 step sequencer has a "Step Sequencer" Q-Link mode. In Drum/Note Seq the Q-Links set per-step velocity. In Step Edit they set Velocity, Ratchet, Probability, Nudge, Tuning, Level, Pan, Cutoff, Resonance, Sample Slice, envelope and more.
  - Hold a step and press Next Bank and another step to make a note span banks.
  - Inserted steps follow the current TC Swing.

  [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)

**T7 Record a pattern live with quantize / TC**
- SEQ → tap an empty (dim) pad → (optional: hold B1 + turn ENCODER for BPM, K1 length 1–128 bars, K2 Q, B3 Rec Quantize on/off, K3 RT Swing) → SEQ RECORD (flashes, pads now play samples) → PLAY → play pads. At the end of the loop it switches to overdub on its own. SEQ RECORD stops recording and keeps playing, and STOP stops both. Minimum ≈ 5 P. [Recording Sequences](https://www.akaipro.com/guides/mpc-sample/recording_sequences.htm); [Sequence Mode](https://www.akaipro.com/guides/mpc-sample/sequence_mode.htm); [Tutorial](https://www.akaipro.com/guides/mpc-sample/tutorial.htm)
- Count-in: SHIFT + PAD 4. Metronome: SHIFT + TAP TEMPO cycles Off / On / Record (metronome volume is SHIFT + K3 in Seq mode). Rec Quantize: SHIFT + PAD 10 or B3 in Seq mode. [Features](https://www.akaipro.com/guides/mpc-sample/features.htm); [Sequence Mode](https://www.akaipro.com/guides/mpc-sample/sequence_mode.htm)
- While armed:
  - SHIFT + −: undo all events since recording began.
  - ERASE + pad: erase that pad's events.
  - SHIFT + SEQ RECORD (Recall): add the events from the last loop.
  - Turning K1–K3 or moving the fader records automation.

  [Recording Sequences](https://www.akaipro.com/guides/mpc-sample/recording_sequences.htm)
- Time Correct after recording: SHIFT + PAD 14 → tap pads (or B2 for all pads) → K1 Q, K2 Shift, K3 Swing → B3 Do It. ≈ 3–4 P + 1–3 T. Q and Swing are global and also affect Sequence Mode and Note Repeat. There is no Strength parameter. [Time Correct](https://www.akaipro.com/guides/mpc-sample/time_correct.htm)
- Note Repeat: NOTE REPEAT toggles it at the set division, and SHIFT + NOTE REPEAT shows triplet divisions. [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)
- SOS: chords recorded with quantise can collapse to one note. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)

**T8 Play / record a melodic part**
- Stock has no keygroup programs. Melodic playing is 16 LEVELS with type Tune: select a pad → SHIFT + 16 LEVELS until Tune (cycles Velocity / Filter / Tune) → 16 LEVELS. The sample is copied to 16 pads, with original pitch on PAD 4. ≈ 2–4 P. Recording then follows T7. [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm)
- 1.4 added "16-Level Tune (Scale) modes", which play notes of a selected scale across the 16 pads. Chromatic is still available. [1.4.0 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf)
- SOS (pre-1.4): 16 Levels pitch had no scales, only 16 semitones from the sample's base pitch. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- A Synthtopia reader asked for scales and XOX-style sequencing. A reader comment says "the sequencer is one track". [Synthtopia comments](https://www.synthtopia.com/content/2026/03/24/mpc-sample-in-depth-review/)
- MPC 3.x has Pad Perform chords mode and Progressions, with a touch strip "Strum" mode (3.7) for held chords. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)

**T9 Edit notes after recording**
- Step Edit (SHIFT + SEQ): ENCODER to the step → −/+ or pad to the event → K3 velocity / FADER nudge / B3 delete. [Step Edit](https://www.akaipro.com/guides/mpc-sample/step_edit.htm)
- Whole-pad erase: ERASE + pad, then B3 Do It (B1 Cancel). [Step Edit](https://www.akaipro.com/guides/mpc-sample/step_edit.htm)
- Bulk edits are 1 P each:
  - SHIFT + PAD 2 Half Seq
  - SHIFT + PAD 3 Double Seq (duplicates events)
  - SHIFT + PAD 6 Half Speed
  - SHIFT + PAD 7 Double Speed

  [Editing Sequences](https://www.akaipro.com/guides/mpc-sample/editing_sequences.htm)
- Erase automation: select the pad, hold ERASE and move the knob or fader, then B3 confirms. [Recording Sequences](https://www.akaipro.com/guides/mpc-sample/recording_sequences.htm)
- There is no graphical or grid editor, only note-level timing and velocity. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- Automation cannot be recorded for sample start/end or loop length. [MusicRadar](https://www.musicradar.com/music-tech/samplers/the-closest-thing-akai-has-released-to-a-vintage-mpc-in-decades-akai-mpc-sample-review)

**T10 Add an effect to a pad / the kit**
- Knob FX:
  - Pick the effect: SHIFT + KNOB FX (FX Select) → ENCODER to one of 28 effects → push.
  - Choose pads: tap pads to enable (lit = affected), or B2 for All Pads. B3 bypasses on all affected pads.
  - Engage: KNOB FX, then K1–K3 (SHIFT + K for secondary parameters).

  ≈ 4 P + 1 T. Only one Knob FX is loaded at a time, and while it is engaged K1–K3 do nothing else. [Knob FX](https://www.akaipro.com/guides/mpc-sample/knob_fx.htm); [Tutorial](https://www.akaipro.com/guides/mpc-sample/tutorial.htm)
- Pad FX: PAD FX → hold pads 1–16 (16 fixed effects, pressure sets the amount, up to 4 at once) → K1–K3 parameters → B1 latches the selected effect. [Pad FX](https://www.akaipro.com/guides/mpc-sample/pad_fx.htm)
- Flex Beat: SHIFT + PAD FX → PLAY → pads 2–16 (PAD 1 = Empty). K1 sets One Shot or Loop, K3 Mix, B3 Quantize. [Flex Beat](https://www.akaipro.com/guides/mpc-sample/flex_beat.htm)
- The master compressor is SHIFT + PAD 5. [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)
- 1.4 "Resample Pad" in Sample Mode prints a pad's current Knob FX into its sample, so a second effect can be stacked. [1.4.0 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf)
- 1.4 community Knob FX (Plugin Builder SDK) appear in the Knob FX list. [1.4.0 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf)
- SOS: Knob FX is "one adjustable global effect". Per-pad bypass replaces send effects, and the bus compressor has no side-chain. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- MusicRadar: Pad FX cannot be recorded into patterns. Flex Beat can be latched and recorded. [MusicRadar](https://www.musicradar.com/music-tech/samplers/the-closest-thing-akai-has-released-to-a-vintage-mpc-in-decades-akai-mpc-sample-review)

**T11 Mix levels, mute, solo**
- Pad level: SAMPLE → pad → B1 to Mix (one press from Trim) → K1 Volume, K3 Pan, SHIFT + K2 Kit Volume. ≈ 3 P + 1 T. [Sample Mode](https://www.akaipro.com/guides/mpc-sample/sample_mode.htm)
- The fader sets the selected pad's volume by default. [Features](https://www.akaipro.com/guides/mpc-sample/features.htm); [Fader](https://www.akaipro.com/guides/mpc-sample/fader.htm)
- Mute: MUTE toggles mute mode (hold for momentary) → tap pads to mute (red) or unmute (yellow). SHIFT + MUTE unmutes all. It works from any mode. 1 P + 1 P per pad. [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm)
- On stock there is no mixer page. [Local guide](docs/guide/coming-from-the-stock-mpc-sample.md)
- MPC 3.7 Pad Mute and Track Mute modes:
  - Muted items blink amber and soloed items blink blue.
  - On MPC XL / Live III, SHIFT + step button solos.
  - The Q-Links follow the mode: Track Mute → track volume, Pad Mute → pad level.

  [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)
- MPC 3.4 added a choice between Event Mute and Audio Mute in Track Mute (from a search excerpt of the quickstart TOC/text). [MPC 3.4 Quickstart](https://cdn.inmusicbrands.com/akai/MPC%20Standalone%20OS%20-%20v3.4%20-%20Quickstart%20Guide%20-%20Beta%203.pdf)

**T12 Make variations (new / copy sequence, launch)**
- New sequence: in SEQ, tap a dim (empty) pad (1 P). Used pads are lit light green. [Sequence Mode](https://www.akaipro.com/guides/mpc-sample/sequence_mode.htm)
- Launch: tap another pad while playing. It flashes and starts when the current sequence ends, with no launch-quantize choice described (1 P). [Sequence Mode](https://www.akaipro.com/guides/mpc-sample/sequence_mode.htm); [Tutorial](https://www.akaipro.com/guides/mpc-sample/tutorial.htm)
- Copy: SHIFT + ERASE (COPY) copies samples and sequences. [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)
- Each sequence has its own BPM (B2 toggles SEQ / GBL tempo), length and swing. [Sequence Mode](https://www.akaipro.com/guides/mpc-sample/sequence_mode.htm); [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- Erase a sequence: ERASE + pad in Sequence Mode (from a search excerpt of the Features page). [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)
- 1.4 known issue: copying a sequence quickly can leave the copy muted at first. [1.4.0 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf)
- Double Seq (SHIFT + PAD 3) is the 1-P way to grow a 1-bar idea into a 2-bar variation base. [Editing Sequences](https://www.akaipro.com/guides/mpc-sample/editing_sequences.htm)
- Holding SEQ + SAMPLE shows the Sequence display while the pads stay in Sample Mode. [Sequence Mode](https://www.akaipro.com/guides/mpc-sample/sequence_mode.htm)
- MPC 3.7 Next Sequence mode shows unused sequences dim yellow and used ones bright yellow. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)

**T13 Arrange a song**
- SHIFT + PAD 12 → tap a sequence pad → B3 adds it after the highlighted step → repeat → ENCODER or −/+ browse → B2 removes a step → PLAY plays from the start → SHIFT + PLAY plays from the highlighted step. [Song Mode](https://www.akaipro.com/guides/mpc-sample/song_mode.htm)
- No repeat count or looping is described. Each step costs 2 P. [Song Mode](https://www.akaipro.com/guides/mpc-sample/song_mode.htm)
- Export: B1 → B2 for an audio mixdown (name entry, B3 Do It), or B1 → B3 for a new sequence in the next free slot (no length editing if over 128 bars). Export Song to Sequence was added in 1.2. [Song Mode](https://www.akaipro.com/guides/mpc-sample/song_mode.htm); [CDM](https://cdm.link/mpc-sample-updates/)
- SOS: playback "always starts from the beginning" (this conflicts with the guide's SHIFT + PLAY from the highlighted step). During Song playback Pad FX and most other actions are locked out. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- SOS: Export Song → sequence is the workaround for a linear arrangement. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- MPC 3.0 added a DAW-style linear Arranger. [akaipro.com MPC 3](https://akaipro.com/mpc3.html); [MusicRadar news](https://musicradar.com/news/akai-pro-mpc-3-software)
- An NI forum user says the MPC 3 arranger still works per sequence. [NI community](https://community.native-instruments.com/discussion/comment/176749)
- MPC 3.7 adds copying an Arrangement row into a Clip Matrix row. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)

**T14 Undo**
- SHIFT + − is Undo and SHIFT + + is Redo (1 P each). [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)
- During recording, Undo removes all events since recording began. [Recording Sequences](https://www.akaipro.com/guides/mpc-sample/recording_sequences.htm)
- Time Correct can be undone. [Time Correct](https://www.akaipro.com/guides/mpc-sample/time_correct.htm)
- Chop slice edits cannot be undone. [Pad Play](https://www.akaipro.com/guides/mpc-sample/pad_play.htm)

**T15 Save, export, bounce, stems**
- Save a sample: SHIFT + SAMPLE SELECT → name → B3 Do It (B1 Cancel). ≈ 2 P + name. [Loading and Saving Samples](https://www.akaipro.com/guides/mpc-sample/loading_and_saving_samples.htm)
- Save a project: see T1. Song mixdown: see T13. Bounce a sequence to a pad: SHIFT + PAD 11 + pad. [Editing Sequences](https://www.akaipro.com/guides/mpc-sample/editing_sequences.htm)
- There is no stem export, and stems take multiple passes. USB audio carries the stereo master only, with no multichannel USB. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample); [MusicRadar](https://www.musicradar.com/music-tech/samplers/the-closest-thing-akai-has-released-to-a-vintage-mpc-in-decades-akai-mpc-sample-review)
- Projects open in MPC desktop software, and MPC 3.8 can convert drum tracks back to Sample projects. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- MusicRadar calls the DAW transfer process "a shame" for not being quicker, and notes there is no Wi-Fi. [MusicRadar](https://www.musicradar.com/music-tech/samplers/the-closest-thing-akai-has-released-to-a-vintage-mpc-in-decades-akai-mpc-sample-review)

### Inferences
- Summary counts on stock 1.4 (inferred by counting guide steps; assumes you start on the relevant mode and settings are already right):

| Task | Stock MPC Sample 1.4 | Notes |
| --- | --- | --- |
| T1 new project | 3 P + 1 T (+1 P confirm) | Save adds name entry |
| T2 load sample | 5 P + 2 T | +T per folder level |
| T3 record sample | 3 P (Recall: 1 P) | Settings 1 T each |
| T4 chop | 3 P | Type/threshold +1 T; no convert step |
| T5 reverse / loop / note-on | 1 P each | Tune ≈ 3 P + 1 T |
| T6 step-program 4 kicks in 1 bar | ≈ 5 P + 4 T | **Inferred only**: assumes a pad tap adds a note at the cursor, which the guide does not confirm |
| T7 live record | 5 P | +TC pass ≈ 4 P + T |
| T8 melodic (16 Levels Tune) | 2–4 P | No keygroups or chords |
| T9 edit one note | ≈ 2 P + 2 T | List-style |
| T10 Knob FX on a pad | ≈ 4 P + 1 T | One effect at a time |
| T11 mute a pad | 2 P | No solo described |
| T12 new / launch sequence | 1 P | Launch only at sequence end |
| T13 8-step song | ≈ 17–18 P | 2 P per step |
| T14 undo | 1 P | |
| T15 song mixdown | 3 P + name | Stereo only |

- The stock design is shortest wherever one printed key or one SHIFT + pad does the whole job (Chop, Recall, Reverse, Double Seq, Resample). It is longest wherever the encoder walks a list (browser, Project menu, FX Select, name entry, Step Edit).
- Chop on MPC Sample is about 4 actions shorter than MPC 3's Sample Edit → Convert route, because slices map to pads immediately. The cost is a 16-slice cap and slices sharing one pad's parameters.
- Name entry (turn + push per character) dominates the press count of every save/export flow. A default auto-name would remove most of it.

### Gaps
- Exact Copy flow for a sequence (hold SHIFT + ERASE, press destination pad, release) comes from a search excerpt of the Features page. The fetched Features page summary only said COPY "copies samples and sequences". The order of presses is unverified.
- How to add a note in Step Edit is not described on the Step Edit page.
- How Note Repeat's division is chosen is not found. It is likely the global Q, since Time Correct says Swing also affects Note Repeat, but that is unconfirmed. The guide has no note_repeat page (404).
- Full Level (SHIFT + PAD 1) behaviour beyond "sets all pads to full velocity" is not documented further.
- The 1.4 access path for picking a 16-Level scale, and the exact keys for Resample Pad, are not given in the release notes or press.
- The number of sequences per project and whether PAD BANK pages sequences were not found.
- No solo function was found on stock.
- Undo depth is undocumented.
- MPC 3.x press counts for T1–T3, T7, T9–T12, T15 were not researched in detail. The MPC 3 user-guide PDFs (6 MB+) could not be text-extracted here.

## Q2. Dedicated panel keys, printed SHIFT labels and how stock uses them

### Takeaway
Every printed key is a mode or one-shot action, and every printed SHIFT label is a second action on the same key. The 16 pads carry 16 more SHIFT jobs (Full Level … Project). The panel needs no menus for roughly 40 functions, which is why reviewers call it menu-light. Settings and Project still sit behind SHIFT + pad lists.

### Cited Findings
- Key → primary / SHIFT (Akai Features page):

| Key | Primary | SHIFT |
| --- | --- | --- |
| −/+ | Decrease/increase or move in a list | Undo / Redo |
| ERASE | Erase | COPY |
| NOTE REPEAT | Note Repeat | TRIPLET |
| PAD BANK | Next bank A–H (hold + PADS 1–8 jumps) | Previous bank |
| SAMPLE SELECT | Browser | SAVE SAMPLE |
| TAP TEMPO | Tap tempo (hold + encoder for BPM) | METRO Off / On / Record |
| SAMPLE | Sample Mode | INPUT CONFIG |
| SEQ | Sequence Mode | STEP EDIT |
| PAD FX | Pad FX | FLEX BEAT |
| KNOB FX | Knob FX | FX SELECT |
| CHOP | Chop | NOTE ON |
| LOOP | Loop | REVERSE |
| MUTE | Mute mode | UNMUTE ALL |
| 16 LEVELS | 16 Levels | TYPE |
| SAMPLE RECORD | Sample Record | RECALL (25 s) |
| SEQ RECORD | Seq Record | RECALL (last loop) |
| PLAY | Play from start | CONTINUE |
| STOP | Stop; double press stops all audio | none |

  [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)
- B1–B3 cycle pages or run functions, K1–K3 edit on-screen values, and SHIFT reveals second parameters on both. The fader sets pad volume by default and nudges timing in Step Edit. [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)
- SHIFT + PAD jobs: [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)

| Pad | Job |
| --- | --- |
| 1 | Full Level |
| 2 | Half Seq |
| 3 | Double Seq |
| 4 | Count-In |
| 5 | Compressor |
| 6 | Half Speed |
| 7 | Double Speed |
| 8 | MIDI Config (MIDI, CV, takeover; Usage Monitor and Dev options since 1.4) |
| 9 | Fader |
| 10 | Rec Quantize |
| 11 | Resample |
| 12 | Song |
| 13 | Trim Sample |
| 14 | Time Correct |
| 15 | Warp |
| 16 | Project |
- The pads are velocity-sensitive with poly aftertouch. [Features](https://www.akaipro.com/guides/mpc-sample/features.htm)
- Physical layout (from Kerem, 2026-11-09): left column SAMPLE | SEQ, PAD FX | KNOB FX, SHIFT | PAD BANK, FADER, ERASE | NOTE REPEAT. Right column CHOP | MUTE, LOOP | 16 LEVELS, SAMPLE SELECT | TAP TEMPO, ENCODER, − | +, SAMPLE RECORD | SEQ RECORD, STOP | PLAY. B1–B3 sit above the display and K1–K3 below it. Pad bank LEDs A–H. SHIFT, − and + have no LEDs. [Local memory: mpc-sample-panel-layout.md](local-memory/mpc-sample-panel-layout.md)
- Hold SAMPLE + pad selects a pad without playing it. Hold SEQ + SAMPLE shows the Seq display with pads still in Sample Mode. [Sample Mode](https://www.akaipro.com/guides/mpc-sample/sample_mode.htm); [Sequence Mode](https://www.akaipro.com/guides/mpc-sample/sequence_mode.htm)
- In Sequence Mode, hold B1 + turn the encoder to set BPM. In Step Edit, hold B1 for tempo. [Sequence Mode](https://www.akaipro.com/guides/mpc-sample/sequence_mode.htm); [Step Edit](https://www.akaipro.com/guides/mpc-sample/step_edit.htm)
- SOS: "all other operations and menus" need SHIFT plus the pads. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- Melodee keeps all printed key meanings, with one change for Pad 8: SHIFT + PAD 8 opens Settings, and MIDI Config is one of its pages. [Local guide](docs/guide/coming-from-the-stock-mpc-sample.md)

### Inferences
- The stock app uses hold-chords in three places: SAMPLE + pad (silent select), B1 + encoder (tempo), and SEQ + SAMPLE (split view). Everything else is a tap or a SHIFT tap. No push-and-turn gesture is used, apart from encoder push to cycle knob focus.
- SHIFT + pad jobs are invisible until learned. They are printed under the pads, but the MPC Sample has no on-screen legend for them in the guide.

### Gaps
- Printed SHIFT labels of B1–B3 / K1–K3 per page change with context and are not printed on the panel. Only the guide lists them.
- No official list of the full SHIFT + pad screen behaviour per mode, e.g. whether SHIFT + pad works while recording.

## Q3. What reviewers and users praise and criticise

### Takeaway
Praise centres on speed and directness: chop to pads with no convert step, Recall of audio and MIDI, Seq-length sampling, Pad FX and Flex Beat, "barely any menu dives". Complaints centre on depth: a primitive list Step Edit, one-track sequences, no scales before 1.4, a 16-slice cap, slices sharing pad settings, a weak Song mode, one Knob FX, stereo-only USB and no stems.

### Cited Findings
- Praise:
  - SOS: Seq sampling, the 25 s Recall buffer, Pad FX "fun and effective", Flex Beat for "subtle interest and fills".
  - SOS: chop needs no further steps.
  - SOS: the screen is better than the KO II and TR-1000 displays.

  [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- Praise (MusicRadar): chopping is "a fast and easy workflow", with Sample Recall and Seq Recall. [MusicRadar](https://www.musicradar.com/music-tech/samplers/the-closest-thing-akai-has-released-to-a-vintage-mpc-in-decades-akai-mpc-sample-review)
- Praise (KVR user, March–April 2026): first results in about 10 minutes, a beat in about 15, "Barely any menu dives". [KVR](https://www.kvraudio.com/forum/viewtopic.php?p=9221619)
- Synthtopia readers: "the UI looks very direct" and "Great fun and simple to use". Also: "the sequencer is one track". [Synthtopia](https://www.synthtopia.com/content/2026/03/24/mpc-sample-in-depth-review/)
- Complaints (SOS):
  - Step edit is "primitive", with no pad-step sequencing.
  - 16 Levels had no scales.
  - Quantized chords can collapse.
  - Chop is capped at 16 slices.
  - Real-time changes, pads and Pad FX are locked out while sampling, resampling or playing Song.
  - Song always starts from the top.
  - There is one global Knob FX and no side-chain.
  - No multichannel USB, and stems need multiple passes.

  [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)
- SOS also noted that the knobs needed pickup before 1.3. Takeover modes fixed this. [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample); [1.3 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.3%20Release%20Notes.pdf)
- Complaints (MusicRadar):
  - Slices share pitch and filter, giving "fiddly automation workarounds".
  - No automation of start, end or loop length.
  - No LFOs.
  - Pad FX cannot be recorded and is unavailable while resampling.
  - Knob FX is one shared module.
  - USB is stereo only, there is no Wi-Fi, and DAW transfer is slow.

  [MusicRadar](https://www.musicradar.com/music-tech/samplers/the-closest-thing-akai-has-released-to-a-vintage-mpc-in-decades-akai-mpc-sample-review)
- KVR user wish: drag MIDI into a DAW easily. [KVR](https://www.kvraudio.com/forum/viewtopic.php?p=9221619)

### Inferences
- The step-saving qualities Melodee should keep are one-press capture (Recall, Seq-length sampling) and immediate chop-to-pads.
- The pain points stock leaves open are melodic input, grid step entry, per-slice settings, song structure and multi-out/stems. They map directly to T6, T8, T13 and T15.

### Gaps
- MPC-Forums threads found via search (sequence-length vs looped samples toggling off every other loop, a moderator saying limits are deliberate to feel like a legacy MPC, Step Edit not showing note duration, the browser jumping to the top of the list after backing out of a folder) could not be verified: pages returned HTTP 403. Treat them as unconfirmed.
- MusicTech's 8/10 review returned 403. Its workflow detail was not read.
- No Reddit r/mpcusers threads surfaced.
- Gearnews and CDM hands-on reviews were not read.

## Q4. What changed in firmware 1.4 (and earlier) for workflow

### Takeaway
1.4 (released 24–25 Nov 2026) adds four workflow items: 16-Level Tune scale modes, auto-play after Seq-length sample recording, Resample Pad (print Knob FX), and Step Edit preview. It also adds browser preview volume, plus developer and plug-in features. 1.3 (April 2026) added Normalize and knob takeover modes. 1.2 added SD Card Access, Export Song to Sequence and per-pad Loop Lock.

### Cited Findings
- 1.4.0 Added:
  - Dev Enhancements (Beta): MPC Plugin Builder SDK effects in the Knob FX list, remote USB access, screenshots, screen/audio share.
  - Resample Pad: prints Knob FX in Sample Mode.
  - Automatic playback after sequence-length recording.
  - 16-Level Tune (Scale) modes.
  - Sample preview volume: SHIFT in the browser.
  - Step Edit previews.
  - Usage Monitor in MIDI Config.

  Changes: a RAM warning above 80%, MIDI Config grouped under headings, simpler numbered names for trimmed/copied/normalized/flattened samples. Fixes include multi-pad Sample Record and long-name crashes. Known issues include "Disk Too Slow" when scrubbing long samples and copied sequences that start muted. [1.4.0 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf)
- Release date: 25 Nov 2026 per Sonicstate, 24 Nov 2026 per The Fader URL. Free via the desktop updater or a manual .img. [Sonicstate](https://sonicstate.com/news/2026/11/25/akai-professional-updates-mpc-sample/); [The Fader](https://thefader.com/2026/11/24/akais-mpc-sample-firmware-14-opens-the-sampler-to-community-built-effects)
- 1.3.0:
  - Normalize Sample: SHIFT + B2 on Trim.
  - Knob Takeover modes Pickup / Scaled / Instant, set separately for knobs, Knob FX and the fader, via SHIFT + PAD 8. Default Scaled, fader Pickup.
  - Fixes: default Attack after sample record is now 2, and Loop Lock resets when a pad is cleared.

  [1.3 Release Notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.3%20Release%20Notes.pdf)
- 1.3 was dated 13 April 2026. [CDM](https://cdm.link/mpc-sample-updates/)
- 1.2.0 / 1.2.1: SD Card Access in Project, Export Song to Sequence, per-pad Loop Lock (SAMPLE > TRIM, B1), saving and disk-streaming improvements. [CDM](https://cdm.link/mpc-sample-updates/)

### Inferences
- 1.4 closes two review complaints: no autoplay after capture, and no scales in 16 Levels. It does not touch Step Edit structure, Song mode, slice limits, stems or the single Knob FX (Resample Pad is a print-and-stack workaround).
- Since the online guide is still v1.3.0, any Melodee comparison for 1.4-only features (scale picker, Resample Pad keys) should be checked on the device.

### Gaps
- The 1.1 release notes were not found.
- The 1.4 notes give no key path for choosing a scale or for Resample Pad.

## Q5. MPC 3.x design ideas that cut steps

### Takeaway
The MPC 3.x ideas most relevant to a 4×4-pad, 3-knob box are these:
- modes that turn the pads into mute/solo or step grids and re-map the knobs per mode
- a hardware step sequencer with per-step Q-Link parameters (ratchet, probability, nudge)
- a CHOP key with a user-default mode
- clear pad colours for used and unused sequences
- clip/arrange copy shortcuts

### Cited Findings
- MPC 3.7 Q-Link per mode:
  - Track Select, Arm and Mute → track volume.
  - Pad Mute → pad level.
  - Step Edit → that step's parameters (Velocity, Ratchet, Probability, Nudge, Tuning, Level, Pan, Cutoff, Resonance, Filter Env, Sample Slice, Attack, Decay, Release, Layer).
  - Note Length → length in pulses.
  - Automation → the selected parameter value.

  [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)
- MPC 3.7 Pad Mute / Track Mute modes on step buttons: SHIFT + step solos, muted items blink amber, soloed items blink blue. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)
- MPC 3.7 step entry:
  - Notes can span banks (hold a step + Next Bank + an end step).
  - Inserted steps take the current TC Swing.
  - Nudge buttons wrap events inside the clip or sequence.

  [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)
- MPC 3.7 MPC XL "Default Chop Button Mode": one press goes into Chop with the preferred algorithm. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)
- MPC 3.7 Mod Matrix target Slice: velocity or pad X can pick the slice at note-on, e.g. 128 slices by velocity. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)
- MPC 3.7 Partial Pad Presets: save and load a pad's engine and FX setup. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)
- MPC 3.7 Next Sequence mode colours (dim yellow unused, bright yellow used). Copy Arrangement row to Clip Matrix row. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)
- MPC 3.7 Pad Perform chords and Progressions, and touch-strip Strum for held chords. [MPC 3.7 Release Notes](https://cdn.inmusicbrands.com/Software/37/MPC%203.7%20Update%20Release%20Notes.pdf)
- MPC 3.0 headline items: linear Arranger, enhanced Main mode, track and pad mixer, XL channel strip, Q-Link macros, enhanced drum grid. [akaipro.com MPC 3](https://akaipro.com/mpc3.html); [Gearnews](https://gearnews.com/?p=187964)
- Classic MPC hardware (older model manual, from a search excerpt):
  - Full Level forces velocity 127, and SHIFT gives Half Level (63).
  - 16 Levels temporarily copies the last-hit pad to all 16.
  - Hold NOTE REPEAT + pad to repeat, and SHIFT + NOTE REPEAT latches.

  [Manualslib older MPC manual](https://www.manualslib.com/manual/1383932/Akai-Mpc.html?page=7)
- MPC Sample's own chop is already shorter than MPC 3's Convert flow (see T4). [Akai support](https://support.akaipro.com/en/support/solutions/articles/69000859300-mpc-series-convert-your-chopped-samples-into-a-drum-program); [Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample)

### Inferences
- Ideas that would cut presses on MPC Sample hardware without new keys:
  - knobs re-mapped by mode (in mute mode K1 = level of the last-touched pad)
  - SHIFT + pad = solo inside MUTE mode
  - a 16-step pad grid inside Step Edit, with K1–K3 for velocity / probability / ratchet per held step
  - CHOP using a remembered default type
  - used/unused sequence colours
  - a Note Repeat latch on SHIFT

  These are design inferences, not stock behaviour.
- XYFX and Track Mute/Pad Mute entry keys on MPC One/Live II were not confirmed. Treat them as concept references only.

### Gaps
- XYFX, MPC 3 Note Repeat (rate on pads/Q-Link, latch), TC Strength, and Clip mode details on MPC One/Live II could not be read: the MPC 3 Standalone user-guide PDFs could not be text-extracted in this session. Only TOC references were found (XYFX Mode p.148 in the v3.10 guide). [MPC Standalone OS v3.10 guide](https://cdn.inmusicbrands.com/Software/M310PCFIN26OCT/MPC%20Standalone%20OS%20-%20User%20Guide%20-%20v3.10.pdf)
- Press counts for MPC 3.x One/Live II equivalents of T1–T15 were not established.
