# Sequencing and arrangement workflow (Melodee on the MPC Sample)

Scope: how a player makes and arranges music with patterns, sequences, editors, Time Correct, keys/chords, Song and the Looper. State: HEAD bca57ccb on main, 2026-12-09. Read-only code and doc study: nothing was run on the MPC, so every behaviour below is what the code or docs say, not what was seen on the device.

Conventions. Links are relative to the repo root (`../../`). Memory notes are Kerem's design history in `local-memory/` (cited as `mem:<file>`); they can be stale and were checked against code where it mattered. An "action" is one press, one chord (SHIFT + X, or a held key + another key or pad), or one knob or encoder turn. Defaults are those of a fresh settings file ([settings.h:46-126](../../src/melodee/shell/settings.h#L46)).

## 1. T6, T7, T8, T9, T12, T13: press sequences today

### Takeaway
Each task is short once the player is on the right page, but the right page differs per task and the pads change meaning on every SEQ page (launch patterns, launch sequences, write notes, toggle steps, pick lanes). The documented first-beat path (QUICKSTART "Record a beat") opens SEQ and then says "play the pads", but on that page the pads launch patterns. Arranging has three ways to write Song clips (by hand, jam TAKE, Seq Record into the song) and three Song-free ways to run patterns in order (chains, follow actions, sequence chains).

### Cited Findings

**Defaults that shape every task**
- New pattern: 16 sixteenths long, Q 1/16, Free on (its first take sets its length) — [pattern.h:269-282](../../core/src/melodee/model/pattern.h#L269).
- Settings defaults: Count-In Off, Rec Quantize On, metronome Off, Follow Off, Note preview On, Mute quantize On, Seq + pad = Patterns, Launch = Pattern end, Sequences Off, Full features On — [settings.h:46-126](../../src/melodee/shell/settings.h#L46).
- Pads by page: on Patterns the pads are the track's patterns (`C::SeqLayer`), on Sequences they launch sequences — [pad_context.h:61-62](../../src/melodee/shell/pad_context.h#L61). On Roll a pad plays and, when not recording, writes a note at the cursor — [roll_page.cpp:267-289](../../src/melodee/pages/roll_page.cpp#L267). Step Edit PLAY writes at the caret, STEPS toggles steps — [step_edit_page.cpp:3-9](../../src/melodee/pages/step_edit_page.cpp#L3). Song: pads pick the lane — [song_page.cpp:483](../../src/melodee/pages/song_page.cpp#L483). Time Correct: pads play the track — [time_correct_page.cpp:13](../../src/melodee/pages/time_correct_page.cpp#L13). Motion: a kit pad plays and takes its pad's first lane — [motion_page.cpp:10](../../src/melodee/pages/motion_page.cpp#L10).
- The header's first chip names the pad job (PATTERNS, SEQUENCES, STEPS, LOOPS, CHORDS, LEVELS …) — [pad_job.h:21-36](../../src/melodee/shell/pad_job.h#L21).

**T6 Step-program a drum pattern** (kit on the selected track, kick/snare/hat on pads 1-3, stopped, empty P1; target: kick 1-5-9-13, snare 5-13, hats on 8ths)
- Path A, Step Edit STEPS (best fit): SHIFT + SEQ opens Step Edit in PLAY mode ([seq_layer.cpp:93](../../src/melodee/shell/seq_layer.cpp#L93); default `step_pads = false` [ui_state.h:491](../../src/melodee/shell/ui_state.h#L491)) → SHIFT + B1 PADS = STEPS ([sequencing.md:376-377](../../docs/guide/sequencing.md#L376)) → the lane is the last pad hit; SAMPLE held + pad picks another ([sequencing.md:399-403](../../docs/guide/sequencing.md#L399)) → tap steps → PLAY. Count: 2 chords to enter + 3 sound picks (SAMPLE + pad) + 14 step taps + PLAY = 20 actions, 1 page, no sheet.
- Path B, Step Edit PLAY (step entry): SHIFT + SEQ, then one entry per step: pads held together write a chord at the caret, the caret moves on at release; B2 REST skips a step ([step_edit_page.cpp:5-6](../../src/melodee/pages/step_edit_page.cpp#L5); [sequencing.md:381-384](../../docs/guide/sequencing.md#L381)). Count: 1 + 16 entries + PLAY = 18 actions, one pass for all sounds.
- Path C, EUCLID: on a kit B1 steps NOTE → LOCK → TRIG → SOUND → EUCLID, so EUCLID is four B1 presses deep; K1 hits, K2 steps, K3 rotation, on the last pad's lane ([sequencing.md:420-427](../../docs/guide/sequencing.md#L420); [generator_jobs.cpp:3-5](../../src/melodee/shell/generator_jobs.cpp#L3)). About 6 actions a lane plus a SAMPLE + pad pick.
- Path D, Roll: pads write at the cursor, but the wheel stops every quarter of Q, so one 16th step is 4 detents when the steps are empty ([roll_page.cpp:13](../../src/melodee/pages/roll_page.cpp#L13); [CHANGELOG.md:79](../../CHANGELOG.md#L79)).
- Leaving Step Edit: Push, SEQ or SHIFT + SEQ all go back to the page under it ([step_edit_page.cpp:17](../../src/melodee/pages/step_edit_page.cpp#L17)).

**T7 Record a pattern live with quantize** (from a page whose pads play the kit, e.g. Stage)
- SEQ RECORD (stopped: arms; LED blinks) → PLAY (take starts; no count-in by default) → play pads → SEQ RECORD or STOP (a Free pattern closes at the end of the bar playing) — [context.cpp:2919-2934](../../src/melodee/shell/context.cpp#L2919); [lights.cpp:674](../../src/melodee/shell/lights.cpp#L674); [sequencing.md:199-236](../../docs/guide/sequencing.md#L199). Count: 3 actions + the hits. Optional: SHIFT + TAP TEMPO (metronome, Off by default) and SHIFT + Pad 4 (count-in, Off by default) — [shell.cpp:591-596](../../src/melodee/shell/shell.cpp#L591); [settings.h:51](../../src/melodee/shell/settings.h#L51), [settings.h:66](../../src/melodee/shell/settings.h#L66). Typical first take: 5 actions + hits.
- Rec Quantize is On by default, notes land on the pattern's Q ([settings.h:52](../../src/melodee/shell/settings.h#L52)).
- After the take, quantize by ear: SHIFT + Pad 14 → K2 STRENGTH → B1 APPLY → SHIFT + Pad 14 = 4 actions ([sequencing.md:635-656](../../docs/guide/sequencing.md#L635)).
- The QUICKSTART path: "1. Press SEQ to open Sequences … 5. Press PLAY. Recording starts. Play the pads." ([QUICKSTART.md:171-192](../../docs/QUICKSTART.md#L171)). With the default Sequences Off, SEQ opens Patterns ([page_stack.cpp:38](../../src/melodee/shell/page_stack.cpp#L38)); on Patterns (and on Sequences) the pads launch, they do not play the kit ([pad_context.h:61-62](../../src/melodee/shell/pad_context.h#L61)). Step 1 also still describes the Sequences page, which is not reachable with Sequences Off ([CHANGELOG.md:73](../../CHANGELOG.md#L73)).

**T8 Play/record a melodic part** (plug-in or keygroup track, stopped)
- PAD BANK + pad (select the track) → SAMPLE (Stage; pads play the track's layout) → hold SAMPLE: Keys view, K1 root, K2 scale, K3 layout (Scale, Chromatic, Chords, 16 Levels, Drums, Prog) → let go → SEQ RECORD → PLAY → play → SEQ RECORD — [instrument-and-midi-tracks.md:264-283](../../docs/guide/instrument-and-midi-tracks.md#L264); [bindings.cpp:1179](../../src/melodee/shell/bindings.cpp#L1179). Count: about 6 actions + 2-3 knob turns + the notes. Default layout is Scale ([project.h:316](../../core/src/melodee/model/project.h#L316)).
- Key and scale belong to the project; layout to the track ([instrument-and-midi-tracks.md:281](../../docs/guide/instrument-and-midi-tracks.md#L281)).
- Chords, four routes: (1) hold 16 LEVELS + B2 CHORDS (one chord), progression picked with 16 LEVELS held + B2 FILE, encoder, push ([kits-and-sampling.md:788-823](../../docs/guide/kits-and-sampling.md#L788)); (2) Keys K3 = Prog, encoder picks the progression ([instrument-and-midi-tracks.md:295-316](../../docs/guide/instrument-and-midi-tracks.md#L295)); (3) Keys K3 = Chords layout ([project.h:285](../../core/src/melodee/model/project.h#L285)); (4) Stage B2 CHORD page, SHIFT + K1 on, type/voicing/inversion ([instrument-and-midi-tracks.md:58-61](../../docs/guide/instrument-and-midi-tracks.md#L58)). Stage's MENU HERE also lists CHORDS and CHORD FILE ([instrument-and-midi-tracks.md:292-293](../../docs/guide/instrument-and-midi-tracks.md#L292)).
- Take length: with notes on other tracks, a Free pattern takes the longest of their patterns, else grows a bar at a time ([free_length.h:8-13](../../core/src/melodee/shell/free_length.h#L8); [sequencing.md:239-242](../../docs/guide/sequencing.md#L239)).

**T9 Edit notes after recording** (Roll)
- Open: SEQ held + B2 opens Roll from any page (1 chord) — [seq_layer.cpp:165-170](../../src/melodee/shell/seq_layer.cpp#L165). SEQ tap opens the SEQ page last open on the track ([page_stack.cpp:40-51](../../src/melodee/shell/page_stack.cpp#L40)).
- Select: the wheel walks each step's notes, then the next step; −/+ walk the chord, then move the cursor's pitch ([sequencing.md:282-285](../../docs/guide/sequencing.md#L282)).
- Delete: ERASE tap (1). Length K1, velocity K2, chance K3 (1 turn each). Nudge one note: SHIFT + K1 ([sequencing.md:287-289](../../docs/guide/sequencing.md#L287)).
- Move a note by a step: SHIFT + wheel to mark it, let go of SHIFT, wheel 1 detent, then SHIFT tap to clear marks = 3 actions. Pitch: mark, then SHIFT + wheel a row, or −/+ an octave = 3 actions ([sequencing.md:303-325](../../docs/guide/sequencing.md#L303)). Quantize marked notes: ERASE + wheel pulls them a quarter of the way to the grid ([roll_edit.cpp:84](../../src/melodee/shell/roll_edit.cpp#L84)).
- Four ways to delete on Roll: ERASE alone, Push → note sheet → Delete card, marks + ERASE, ERASE + pad (all notes of that key, asks) ([sequencing.md:293-296](../../docs/guide/sequencing.md#L293), [sequencing.md:321](../../docs/guide/sequencing.md#L321)).
- Step Edit alternative for pitch: STEPS mode, hold the step, turn the wheel ([sequencing.md:404-406](../../docs/guide/sequencing.md#L404)).

**T12 Make variations**
- Copy a pattern: hold SEQ, hold pad A, tap pad B (copy, no launch), tap B again (launch, at Pattern end while playing) — [seq_layer.cpp:112-156](../../src/melodee/shell/seq_layer.cpp#L112). Count: 1 hold + 3 pads; + B2 (still holding SEQ) for Roll. Same on Patterns without SEQ held. Third way: SHIFT + ERASE, source pad, target pad ([sequencing.md:120](../../docs/guide/sequencing.md#L120)).
- New empty pattern: SEQ held + an empty pad; it takes the length of the one playing ([seq_layer.cpp:26-44](../../src/melodee/shell/seq_layer.cpp#L26)).
- VARY: SEQ (Patterns, with Sequences Off) → SHIFT + B3 → encoder picks Thinner/Busier/Humanised/Reversed/Octave → K1 amount → B3 DO IT = 4-5 actions; result in the next empty pattern, launched at the next bar ([patterns_page.cpp:206-221](../../src/melodee/pages/patterns_page.cpp#L206); [generator_jobs.cpp:53](../../src/melodee/shell/generator_jobs.cpp#L53); [sequencing.md:141-150](../../docs/guide/sequencing.md#L141)).
- After the fact: SHIFT + SEQ RECORD (Recall) puts the last phrase of every track into patterns ([capture_jobs.cpp:3-11](../../src/melodee/shell/capture_jobs.cpp#L3)).
- Scenes (sequences) first need Settings: SHIFT + Pad 8 → wheel to the SEQ door → Push → K1 on the first row (Sequences) → SHIFT + Pad 8 = about 5 actions ([settings_page.cpp:57-61](../../src/melodee/pages/settings_page.cpp#L57), [settings_page.cpp:254-260](../../src/melodee/pages/settings_page.cpp#L254)). Then: a sequence pad on Sequences; a new sequence keeps nothing; each pattern launched is kept in the sequence in hand; or SHIFT + B2 CAPTURE + pad keeps what plays (2 actions); SHIFT + ERASE + 2 pads copies a sequence with new pattern copies ([sequencing.md:23-44](../../docs/guide/sequencing.md#L23), [sequencing.md:712-749](../../docs/guide/sequencing.md#L712)).
- Launch timing: Pattern end by default (a pattern waits for its track's pattern to end, a sequence for the longest playing) — [launch_at.cpp:3-9](../../src/melodee/shell/launch_at.cpp#L3), [settings.h:121](../../src/melodee/shell/settings.h#L121).

**T13 Arrange a song**
- A, Song by hand: SHIFT + Pad 12 → pad (lane) → K2 pattern → K3 length → B3 PLACE → wheel to the next bar → repeat. `place()` does not move the cursor; B3 on a clip duplicates it after itself and moves the cursor there ([song_page.cpp:438-452](../../src/melodee/pages/song_page.cpp#L438), [song_page.cpp:512-534](../../src/melodee/pages/song_page.cpp#L512)). About 4-5 actions a clip; 4 tracks × 4 sections ≈ 16 clips ≈ 65-80 actions. Helpers: NOTE REPEAT repeats a clip to the next marker (needs a marker), LOOP twice + SHIFT + ERASE + wheel + Push copies a section, PAD BANK shows all lanes ([song.md:13-35](../../docs/guide/song.md#L13), [song.md:54-71](../../docs/guide/song.md#L54)).
- B, Jam capture: PLAY outside Song, launch patterns live, STOP → SHIFT + Pad 12 → SHIFT + B1 JAMS → (encoder) → B3 TAKE: 3-4 actions after the jam; always on, no arming ([song.md:115-158](../../docs/guide/song.md#L115); [jam_jobs.cpp:3-7](../../src/melodee/shell/jam_jobs.cpp#L3)).
- C, Record into the song: on Song PLAY → SEQ RECORD → launch patterns (SEQ held + pad works on Song) → SEQ RECORD or STOP ([song.md:76-91](../../docs/guide/song.md#L76); [context.cpp:1859](../../src/melodee/shell/context.cpp#L1859)).
- D, without Song: pattern chains (SEQ held, pads tapped in order, up to 8, "round again; a song for one track without opening Song") — [chain_jobs.cpp:3-14](../../src/melodee/shell/chain_jobs.cpp#L3), [project.h:287](../../core/src/melodee/model/project.h#L287); follow actions (Patterns SHIFT + B2 FOLLOW, K1 action, K2 after, K3 chance) — [sequencing.md:700-710](../../docs/guide/sequencing.md#L700); sequence chains (SHIFT + pads with SEQ held, Sequences On) — [seq_layer.h:12-15](../../src/melodee/shell/seq_layer.h#L12).
- Song B1 EXPORT → B3 PATTERN writes the song back into new patterns ([song.md:172](../../docs/guide/song.md#L172)).

### Inferences
- The shortest paths are good: a quantized first take is 3 actions + hits; a one-bar STEPS beat is about 20 actions. The cost is in knowing which page the pads play on. A player who follows the QUICKSTART or taps SEQ first lands on Patterns, where pad hits launch patterns; under Pattern end the change is silent until the pattern ends, so this can read as "nothing happens".
- Step Edit is the cheaper step editor; Roll's quarter-Q wheel makes step input slow there, and a pad on Roll writes a note even when the player only wants to hear it. There is no page among the SEQ pages where the pads only play.
- Song by hand is the most expensive task (roughly 4-5 actions a clip). Jam TAKE is the cheapest route to a Song (3-4 actions after playing). Record-into-song and jam capture produce the same kind of result from the same live launches.
- Candidate simplifications (checked against the standing rules):
  - Fix QUICKSTART "Record a beat" to the Sequences Off default: tap SEQ only to set length/Q, then SAMPLE (Stage) before "play the pads". Doc-only. Status: not proposed before (QUICKSTART not updated with 0.12.0).
  - Make jam TAKE the documented way to arrange, and present Record-into-song as its live variant. No new controls. Status: not proposed; jam list built (mem:melodee-song-daw-arrange, core 76fa441 / app 90d563a).
  - Song placing: move the cursor to the clip's end after B3 PLACE, as duplicate already does ([song_page.cpp:445-452](../../src/melodee/pages/song_page.cpp#L445)). Reuses existing code. Status: not proposed. The 2026-11-28 DAW-arrange picks (1a SNAP on K1 zoom, 2a lane pad held + K1-K3 START/END/OFFSET, 3a held lanes + encoder move) are picked and unbuilt (mem:melodee-song-daw-arrange).

### Gaps
- Press counts are from code and docs; no timing with a player, and nothing was tried on the MPC.
- Which door Settings opens on depends on `ui.settings_door` from the last visit; the 5-action Settings count assumes one wheel detent.
- How a MIDI track's take differs from a plug-in track's beyond routing was not checked (the take path in [context.cpp:2905-2910](../../src/melodee/shell/context.cpp#L2905) has no MIDI branch).

## 2. How patterns, sequences, chains, follow actions, Looper loops, jams and Song relate

### Takeaway
The pattern is the one unit of musical material: notes, Motion, lane lengths, feel, Euclid lanes, kept Pad FX punches, follow action, MIDI program and an audio take all live in it, 128 per track. Six other mechanisms reference or reorder patterns (sequences, chains, sequence chains, follow actions, Song clips, jams) and two capture what was played after the fact (Recall into patterns, jam log into Song). The Looper is a separate audio system that does not reach patterns or Song except by committing a loop to a kit pad. Sequences are off by default since 0.12.0; chains, follow actions, VARY, Motion and the Looper are on in Full (the default).

### Cited Findings

**The containers**
- Pattern contents: length, Q, events, Motion points, lane lengths, feel, Euclid lanes, kept punches, follow action, MIDI program, audio take, Free flag, tempos — [pattern.h:268-284](../../core/src/melodee/model/pattern.h#L268). 128 per track in banks A–H of 16 — [sequencing.md:125](../../docs/guide/sequencing.md#L125), [coming-from-the-stock-mpc-sample.md](../../docs/guide/coming-from-the-stock-mpc-sample.md) ("Each track has its own 128 patterns, in banks A–H").
- A track's selected pattern (`Track::pattern`) is what the editors edit: `Pattern& pattern()` reads `track().pattern` — [context.h:105](../../src/melodee/shell/context.h#L105).
- Sequence (model `Scene`): for each track a kept pattern, off, or nothing ("plays on"), plus kept track mutes, name, tempo, colour; a hand pick is kept in the sequence in hand — [scene_jobs.cpp:3-11](../../src/melodee/shell/scene_jobs.cpp#L3), [sequences.h:10-19](../../src/melodee/shell/sequences.h#L10). Gate: `sequences_on()` = Settings > SEQ > Sequences, default Off — [sequences.h:22-25](../../src/melodee/shell/sequences.h#L22), [settings.h:122-126](../../src/melodee/shell/settings.h#L122). Off: no sequence in hand, nothing kept, SEQ opens Patterns, `launch_scene` shows "Sequences are Off: Settings, SEQ" — [scene_jobs.cpp:71-75](../../src/melodee/shell/scene_jobs.cpp#L71). Off→On leaves stored sequences in the file — [sequencing.md:17-19](../../docs/guide/sequencing.md#L17).
- Pattern chain: per track, up to 8 patterns tapped in one SEQ hold, each played once, then round again; a hand launch ends it — [chain_jobs.cpp:3-14](../../src/melodee/shell/chain_jobs.cpp#L3), [project.h:287](../../core/src/melodee/model/project.h#L287).
- Sequence chain: SHIFT + pads in one SEQ hold (Sequences On), each plays as long as the selected track's pattern in it — [sequencing.md:164-168](../../docs/guide/sequencing.md#L164).
- Follow action: per pattern, Next/Previous/Any/Again/Stop after 1-64 bars or plays, with chance and a second action — [sequencing.md:700-710](../../docs/guide/sequencing.md#L700). On Sequences the K1-K3 cards are the follow action in Full, the pattern's length/Q/swing in Basic — [bindings.cpp:1245-1251](../../src/melodee/shell/bindings.cpp#L1245).
- "Follow actions, chains and the song do not change what a sequence keeps" — [sequencing.md:44](../../docs/guide/sequencing.md#L44); the ≠ mark shows a track moved off its kept pattern by them — [sequences.h:41-50](../../src/melodee/shell/sequences.h#L41).
- Song: one lane per track, clips of that track's patterns, markers, loop range, tempo lane; clip = {track, pattern, bar, bars, muted}, 256 clips, 16 markers, 64 tempo points (mem:melodee-song-daw-arrange, "Song model"); 999 bars and 256 clips limit for a jam — [song.md:5-52](../../docs/guide/song.md#L5), [song.md:157-158](../../docs/guide/song.md#L157). Song cannot place a sequence as one block: K2 is one track's pattern — [song.md:18](../../docs/guide/song.md#L18).
- Jams: every PLAY→STOP outside Song logs, per bar, each track's pattern, mutes, tempo and sequence launches; newest 8 kept with the project; TAKE lays them after the song's end — [jam_jobs.cpp:3-9](../../src/melodee/shell/jam_jobs.cpp#L3), [song.md:115-158](../../docs/guide/song.md#L115).
- Recall: every note played is kept in a ring, recording or not; SHIFT + SEQ RECORD lays the last phrase (Settings Capture bars, Capture quantize) into each track's playing pattern if empty, else its next empty one, which then plays — [capture_jobs.cpp:3-12](../../src/melodee/shell/capture_jobs.cpp#L3), [settings.h:62-65](../../src/melodee/shell/settings.h#L62).
- VARY writes a variation into the next empty pattern and launches it — [generator_jobs.cpp:3-6](../../src/melodee/shell/generator_jobs.cpp#L3), [generator_jobs.cpp:53](../../src/melodee/shell/generator_jobs.cpp#L53).
- Looper: four audio loops L1-L4, each a track with its own strip and chain, lengths Free/1-128 bars, its own quantize; Full only; off until turned on; B2 COMMIT puts a loop on the next empty kit pad, SHIFT + B2 + NOTE also writes a note at bar 1 — [looper.md:5-16](../../docs/guide/looper.md#L5), [looper.md:20-28](../../docs/guide/looper.md#L20), [looper.md:60-65](../../docs/guide/looper.md#L60).
- Audio track takes live in patterns and play wherever the pattern plays, also as Song clips — [audio-tracks.md:83-90](../../docs/guide/audio-tracks.md#L83).
- Pad FX punches: kept in the pattern with B3 KEEP; while recording into the song they are written into the song — [punch_page.cpp:3-21](../../src/melodee/pages/punch_page.cpp#L3), [song.md:93-94](../../docs/guide/song.md#L93).

**Overlapping ways to hold, launch and arrange**
- Launch a pattern: Patterns pad; SEQ held + pad; SEQ held + −/+; Time Correct −/+ ([seq_layer.h:37-39](../../src/melodee/shell/seq_layer.h#L37)); a Song clip opened with Push (launches at next bar, [sequencing.md:64-65](../../docs/guide/sequencing.md#L64)).
- Launch a sequence (On only): Sequences pad; SHIFT + pad on Patterns; SHIFT + pad with SEQ held (or plain pad with Seq + pad = Sequences); Push on Patterns relaunches the one in hand — [sequences.h:27-30](../../src/melodee/shell/sequences.h#L27), [patterns_page.cpp:183-191](../../src/melodee/pages/patterns_page.cpp#L183).
- Ordered playback without Song: chains, sequence chains, follow actions (three mechanisms).
- Song clips: B3 PLACE, jam TAKE, Seq Record into the song, MPC .xpj song import (mem:melodee-song-daw-arrange, "MPC song import" built v0.6.5).
- Capture after the fact: Recall (notes → patterns), jam log (launches → Song), Audio Recall (SHIFT + SAMPLE RECORD, audio → pad; [shortcut-tables.md:24](../../docs/guide/shortcut-tables.md#L24)), Looper COMMIT (audio → pad).
- Mutes are stored four ways: live mixer mute; per-sequence track mutes (Sequences On) — [basics.md:240-243](../../docs/guide/basics.md#L240); kit pad MUTE lanes recorded in patterns with SEQ RECORD on — [sequencing.md:535-539](../../docs/guide/sequencing.md#L535); muted Song clips and jam muted bars — [song.md:21](../../docs/guide/song.md#L21), [song.md:149-150](../../docs/guide/song.md#L149).
- Tempo has four scopes: project, per pattern (Tempo page Push), per sequence (Sequences encoder, Patterns SHIFT + B1 K1), Song tempo lane (SHIFT + K1 on Song) — [sequencing.md:751-779](../../docs/guide/sequencing.md#L751), [sequencing.md:693-697](../../docs/guide/sequencing.md#L693), [song.md:46-50](../../docs/guide/song.md#L46).

**On and off by default**
- Off: Sequences, Seq + pad = Sequences, Count-In, metronome, Follow (editors move with playhead), the Looper itself (until B3 TURN ON) — [settings.h:51](../../src/melodee/shell/settings.h#L51), [settings.h:66](../../src/melodee/shell/settings.h#L66), [settings.h:101](../../src/melodee/shell/settings.h#L101), [settings.h:117](../../src/melodee/shell/settings.h#L117), [settings.h:126](../../src/melodee/shell/settings.h#L126), [looper.md:12-14](../../docs/guide/looper.md#L12).
- On: Rec Quantize, Note preview, Mute quantize, Launch = Pattern end, Full features, Pad FX QUANTIZE — [settings.h:46-121](../../src/melodee/shell/settings.h#L46), [punch_page.cpp:10](../../src/melodee/pages/punch_page.cpp#L10).
- Basic hides SEQ B3 (MOTION/MOD/MACRO) unless the pattern holds Motion, follow actions, VARY and the Looper — [settings.md:67-75](../../docs/guide/settings.md#L67).

**History (mem notes, checked against code where marked)**
- Sequences toggle, default Off: decided 2026-12-03 after users kept confusing sequences and patterns; built 99ccaab9; released 0.12.0 (mem:melodee-optin-sequences; code [sequences.h:22-25](../../src/melodee/shell/sequences.h#L22)).
- Sequence links (a sequence keeps a pattern per track, picks kept in the sequence in hand), SEQ + STOP off, per-sequence mutes, sequence copy: built 2026-11-22/25 (mem:melodee-sequence-links-proposal).
- Kerem said "making a scene unclear", noted for a later pass (mem:melodee-seq-hold-flow, hubs plan).
- 64-pad layouts for sequencing were rejected: "Design for the 16 pads only; never split them or use them as a clip grid" (mem:melodee-seq-hold-flow, reimagine round 1).
- Song-timeline audio (F3 first version) was built, then rejected as confusing and rebuilt pattern-based (mem:melodee-freeze-proposal, "F3 audio tracks").

### Inferences
- With Sequences Off the model is already simple: tracks × patterns, launched one track at a time, then Song. The remaining overlap is in ordering and capture: chains, follow actions and sequence chains all give "patterns in order without Song", and jam capture plus Record-into-song both turn live launches into Song clips.
- Sequences On adds a second "what is playing" layer (sequence in hand, ≠ marks, OFF tracks, kept mutes). That is the stock MPC model, so stock users must find Settings first; the "coming from the stock MPC" guide says so ([coming-from-the-stock-mpc-sample.md](../../docs/guide/coming-from-the-stock-mpc-sample.md), "Tap SEQ for sequences … set Settings > SEQ > Sequences to On first").
- The Looper is a parallel arrangement world (its own lengths, quantize, mixer strips) with no path into Song; audio tracks cover pattern-based audio. For a simplification pass these are two answers to "record audio in time".
- Candidate simplifications:
  - Treat chains as the one Song-free order tool and keep follow actions for generative use; document which to use when. Doc-level. Status: not proposed; chains built 56ff8af (round 2 seq-sheet2 B), follow actions roadmap P5.
  - Jam capture and Record-into-song: present one ("play, then TAKE") and keep the other as an advanced option. Status: not proposed.
  - Looper → Song or Looper → audio track pattern (COMMIT to an audio track's pattern rather than a kit pad) would reuse audio track takes. Status: not proposed; check with the sampling researcher's notes before raising.
  - Do not reintroduce clip-grid or 8+8 pad splits (rejected).

### Gaps
- Song model limits (256 clips, 16 markers, 64 tempo points) are from a memory note and song.md, not re-read in `core/src/melodee/model/` source.
- Whether chains and follow actions can run together on one track was not traced (chain_jobs.cpp says follow actions wait while a chain plays: [scene_jobs.cpp:9-11](../../src/melodee/shell/scene_jobs.cpp#L9)).

## 3. Swing, groove, quantize and time-correct controls

### Takeaway
In the Melodee profile there are two independent swing values that stack: the project swing (Patterns K3, SEQ held K3, Tempo K2, Sequences K3 in Basic) and each pattern's feel swing (Time Correct K3 only, silent at strength 0). Both cards read "SWING"; the Patterns card sits beside per-pattern cards named "P20 LENGTH" and "P20 Q" but is project-wide. The pattern's Q is one value on four controls. Rec Quantize has two switches. Counting every timing-placement control there are about 14 across 8 places.

### Cited Findings
- Project swing `Project::swing` (50-75, 50 straight) — [project.h:471](../../core/src/melodee/model/project.h#L471). Bound on Patterns K3 and SEQ held K3 through `pattern_cards()` — [bindings.cpp:950-956](../../src/melodee/shell/bindings.cpp#L950); Tempo page K2 — [bindings.cpp:1427-1428](../../src/melodee/shell/bindings.cpp#L1427); Sequences page K3 in Basic — [bindings.cpp:1245-1246](../../src/melodee/shell/bindings.cpp#L1245). The engine applies it to the clock — [engine_host.cpp:1429](../../core/src/melodee/engine/engine_host.cpp#L1429), [engine_host.cpp:1506](../../core/src/melodee/engine/engine_host.cpp#L1506); Note Repeat and the arp swing with it — [note_repeat.h:9](../../src/melodee/shell/note_repeat.h#L9), [arp.h:37-43](../../core/src/melodee/engine/arp.h#L37).
- Pattern feel swing `Feel::swing`, "with strength, every second step … that late"; strength default 0 — [pattern.h:188-190](../../core/src/melodee/model/pattern.h#L188). Only on Time Correct K3 — [bindings.cpp:1319-1321](../../src/melodee/shell/bindings.cpp#L1319), [bindings.cpp:319-323](../../src/melodee/shell/bindings.cpp#L319); drawn dim at strength 0 — [common.cpp:196](../../src/melodee/pages/common.cpp#L196).
- Card labels: both "SWING" ([common.cpp:305](../../src/melodee/pages/common.cpp#L305), [common.cpp:485](../../src/melodee/pages/common.cpp#L485)); Patterns' K1/K2 carry the pattern ("P20 LENGTH", "P20 Q") — [common.cpp:435-459](../../src/melodee/pages/common.cpp#L435).
- Docs disagree on its scope: the guide says SEQ held K1-K3 "set the length, grid and swing of the selected track's pattern" ([sequencing.md:181-182](../../docs/guide/sequencing.md#L181)), as does the code comment [seq_layer.h:20](../../src/melodee/shell/seq_layer.h#L20); QUICKSTART says "K3 sets the swing of the project" ([QUICKSTART.md:175-177](../../docs/QUICKSTART.md#L175)).
- Stock-profile swings (TcSwing, RtSwing "RT SWING") exist only when the app profile is the stock sequencer (Purist) — [stock_seq.h:73](../../src/melodee/shell/stock_seq.h#L73), [stock_seq.h:91](../../src/melodee/shell/stock_seq.h#L91), [app_profile.h:119](../../src/melodee/shell/app_profile.h#L119), [app_profile.h:172](../../src/melodee/shell/app_profile.h#L172).
- Pattern Q (`Pattern::division`, [pattern.h:270](../../core/src/melodee/model/pattern.h#L270)) on: Patterns K2 and SEQ held K2 ([bindings.cpp:954](../../src/melodee/shell/bindings.cpp#L954)), Step Edit SHIFT + K2 ([bindings.cpp:1020](../../src/melodee/shell/bindings.cpp#L1020), [bindings.cpp:1038](../../src/melodee/shell/bindings.cpp#L1038)), Time Correct K1 ([bindings.cpp:1321](../../src/melodee/shell/bindings.cpp#L1321)). Q also sets Rec Quantize's grid, the editors' steps, mute quantize's step and track direction's step — [sequencing.md:218-221](../../docs/guide/sequencing.md#L218), [basics.md:235-239](../../docs/guide/basics.md#L235), [tracks.md:62](../../docs/guide/tracks.md#L62).
- Rec Quantize (destructive at record time): SHIFT + Pad 10 and Settings > SEQ > Rec quantize, default On — [settings.h:52](../../src/melodee/shell/settings.h#L52), [settings_page.cpp:60](../../src/melodee/pages/settings_page.cpp#L60). Shown only in the Patterns header, and dropped when there is no room — [patterns_page.cpp:144-145](../../src/melodee/pages/patterns_page.cpp#L144).
- Time Correct (SHIFT + Pad 14), non-destructive until APPLY: K1 Q, K2 strength, K3 swing, SHIFT + K1 humanize, SHIFT + K2 velocity humanize, SHIFT + K3 groove amount, B2 held GROOVE source from any pattern, SHIFT + B2 ALL, B3 compare, B1 APPLY — [time_correct_page.cpp:3-16](../../src/melodee/pages/time_correct_page.cpp#L3), [sequencing.md:635-673](../../docs/guide/sequencing.md#L635).
- Capture quantize (As played / 1/16 / 1/8) for Recall only — [settings.h:62-65](../../src/melodee/shell/settings.h#L62), [settings.h:274](../../src/melodee/shell/settings.h#L274).
- Roll: ERASE + wheel pulls marked notes toward the grid — [roll_edit.cpp:84](../../src/melodee/shell/roll_edit.cpp#L84).
- Other timing quantizers: Mute quantize ([settings.h:114](../../src/melodee/shell/settings.h#L114)), Launch Pattern end / Next bar ([settings.h:121](../../src/melodee/shell/settings.h#L121)), Looper quantize Bar/Beat/Off on SHIFT + K2 ([looper.md:27-28](../../docs/guide/looper.md#L27)), Pad FX QUANTIZE and snap ([punch_page.cpp:8-12](../../src/melodee/pages/punch_page.cpp#L8)).
- Tally (Melodee profile): swing values 2 (on 5 controls); Q 1 (on 4 controls); Rec Quantize 1 (on 2 controls); Time Correct 6 feel values + APPLY + ALL + compare; Capture quantize 1; Roll grid pull 1; mute/launch/looper/Pad FX quantize 4.
- History: round-2 audit found "two different SWING values" and "the key can be set on four pages" (mem:melodee-round2-picks); the 2026-11-18 audit found "three SWING cards still" (mem:melodee-ux-audit-2026-11-15). Neither was picked or built; Time Correct B (GROOVE held) was built face3a4 (mem:melodee-time-correct-redesign).

### Inferences
- A player who turns Patterns K3 and later Time Correct K3 changes two different things, both labelled SWING, which stack. The Patterns card's place beside "P20" cards suggests it is the pattern's.
- Rec Quantize On (default) writes notes on the grid, after which Time Correct's GROOVE from that pattern gives "accents only" ([sequencing.md:672-673](../../docs/guide/sequencing.md#L672)): the default makes later groove work weaker.
- Candidate simplifications:
  - Label the scopes: "SWING" on Tempo/Patterns as the project's (e.g. a card label naming it global, as P20 names the pattern). Reuses `common.cpp` card labels. Status: issue raised in two audits, no pick.
  - One swing: let Patterns/SEQ held K3 set the pattern's feel swing (strength handled for the player), keep Tempo K2 for the project; or drop one. Behaviour change; needs Kerem's pick. Status: not proposed as a design.
  - Show Rec Quantize where recording happens (the record header or SEQ RECORD's armed chip) rather than only on Patterns when room allows. Status: the "crowded out" leftover is in mem:melodee-seq-hold-flow (patterns-in-seq); no fix proposed.

### Gaps
- How the two swings combine at the audio thread for a given pattern (clock swing vs feel offsets) was not traced past [engine_host.cpp:1506](../../core/src/melodee/engine/engine_host.cpp#L1506) and [pattern.cpp:376](../../core/src/melodee/model/pattern.cpp#L376).
- Whether Recall's Capture quantize uses the pattern's Q or its own grid only was read from settings text, not traced.

## 4. Track types that behave differently for the same action

### Takeaway
Launch, copy and Song placement work the same on every track type. Record, erase, freeze, 16 Levels, the editors' pad modes and several Step Edit features differ by type, mostly kit vs instrument vs audio. Audio tracks are the largest outlier: a take is one pass of the pattern that replaces the old take, not an overdub, and Free length does not apply.

### Cited Findings
| Action | Kit | Keygroup | Plug-in | MIDI | Audio |
| --- | --- | --- | --- | --- | --- |
| SEQ RECORD (pattern) | notes overdub, Free grows, Rec Quantize | same | same | same | one pass from the pattern's top, replaces the take, stops by itself |
| SEQ RECORD on Song | launches become clips | same | same | same | new clip at the cursor, grows a bar at a time |
| ERASE + SEQ RECORD | erase the selected pad's notes | — | — | — | — |
| SAMPLE RECORD | Record page | PRINT sheet | PRINT sheet | PRINT sheet ("MIDI TRACKS Later") | Stage INPUT |
| 16 LEVELS | spreads the last pad; Chords = first 16 chords on the pad's sample | last note | last note | last note | — |
| Roll | a lane per pad | piano roll | piano roll | piano roll | — |
| Step Edit STEPS | the last pad's lane | the last note | the last note | the last note | — |
| Step Edit SOUND cards | yes | yes | no | no | — |
| EUCLID, lane length | kit (and Drums layout) | no | Drums layout only | — | — |
| VARY octave up/down | no | yes | yes | yes | — |
| Track direction REV/RND | yes | yes | yes | yes | forward only |

- Record branches: notes path with `start_free` and an undo "Take" — [context.cpp:2905-2910](../../src/melodee/shell/context.cpp#L2905); audio path with `record_audio` / `record_song_audio` — [context.cpp:2886-2899](../../src/melodee/shell/context.cpp#L2886); [audio_jobs.cpp:136-155](../../src/melodee/shell/audio_jobs.cpp#L136) (no Free handling there; Song audio sets `free = false` and grows, [audio_jobs.cpp:179-180](../../src/melodee/shell/audio_jobs.cpp#L179)); audio guide [audio-tracks.md:45-62](../../docs/guide/audio-tracks.md#L45), [song.md:96-113](../../docs/guide/song.md#L96). An audio take needs a saved project ("Audio: save the project first") — [audio_jobs.cpp:140](../../src/melodee/shell/audio_jobs.cpp#L140).
- ERASE + SEQ RECORD — [shell.cpp:587](../../src/melodee/shell/shell.cpp#L587), [sequencing.md:223-224](../../docs/guide/sequencing.md#L223).
- SAMPLE RECORD by type — [shell.cpp:561-567](../../src/melodee/shell/shell.cpp#L561); MIDI tracks cannot be frozen — [tracks.md:156](../../docs/guide/tracks.md#L156).
- 16 Levels — [kits-and-sampling.md:765-795](../../docs/guide/kits-and-sampling.md#L765). Roll — [sequencing.md:278](../../docs/guide/sequencing.md#L278), [sequencing.md:300-301](../../docs/guide/sequencing.md#L300). Step Edit STEPS, SOUND, EUCLID, lanes — [sequencing.md:399-402](../../docs/guide/sequencing.md#L399), [sequencing.md:420-423](../../docs/guide/sequencing.md#L420), [sequencing.md:443-445](../../docs/guide/sequencing.md#L443), [sequencing.md:592-620](../../docs/guide/sequencing.md#L592). VARY octave — [sequencing.md:145-146](../../docs/guide/sequencing.md#L145). Arp as notes not on kit pads — [sequencing.md:334-335](../../docs/guide/sequencing.md#L334). Direction — [tracks.md:71](../../docs/guide/tracks.md#L71).
- ERASE + pad on the editors: a kit pad's notes, or a synth key's notes (asks) — [erase_copy.h](../../src/melodee/shell/erase_copy.h) (comment block, "Erase + pad where the pads play a synth's keys"); on Patterns ERASE + pad clears the pattern — [seq_layer.cpp:129-133](../../src/melodee/shell/seq_layer.cpp#L129). Clearing an audio pattern clears its audio since 0.13.2 — [CHANGELOG.md:24](../../CHANGELOG.md#L24).
- Pattern copy to another track type: allowed; the notes "may play other sounds", told only in the notice — [seq_layer.cpp:229-235](../../src/melodee/shell/seq_layer.cpp#L229).
- Launch is type-blind: `launch()` sets `Track::pattern` and sends one command — [context.cpp:1849-1860](../../src/melodee/shell/context.cpp#L1849).
- A frozen track asks "Unfreeze track N?" before a take — [context.cpp:2923](../../src/melodee/shell/context.cpp#L2923).
- A MIDI track sends its pads, patterns and arp to an external port; Stage B3 EDIT is its way into Edit — [instrument-and-midi-tracks.md:343-365](../../docs/guide/instrument-and-midi-tracks.md#L343).

### Inferences
- The kit/instrument split mostly follows what a pad is (a sound vs a note) and reads as consistent. The audio track is the real exception for the most common action (SEQ RECORD): different take length rule, replace instead of overdub, a saved project required. The player has to know the type before pressing SEQ RECORD.
- SAMPLE RECORD changes job by type (record / freeze / input). The freeze proposal picked this on purpose ("door A Sample Record by kind", mem:melodee-freeze-proposal); it is a known trade-off, not an accident.
- Candidate simplifications:
  - On an audio track, show the take rule where the take is armed (e.g. the armed chip says "1 PASS" or the length), reusing the header armed flag ([common.cpp:65](../../src/melodee/pages/common.cpp#L65)). Status: not proposed.
  - Let an audio track's empty pattern use Free length as notes do, reusing `start_free`/`end_free`. Behaviour change. Status: not proposed; Song audio takes already grow (b444b4e).

### Gaps
- Keygroup and MIDI tracks' Step Edit SOUND / EUCLID availability was read from the guide's wording ("on a kit or keygroup", "on a kit or Drums lane"), not from the binding code for each engine.
- Whether VARY's Thinner/Busier treat ratchets, locks or audio patterns specially was not checked.

## 5. Where state is unclear

### Takeaway
The biggest source of doubt is "which pattern": a launch sets the edited pattern at once, while with the default Launch = Pattern end the old one keeps playing; the editors, cards and Seq Record follow the new one, the place bar follows the old one, and Song names patterns "B4" where the editors say "P20". Next are the pads' job (seven meanings across the SEQ pages, and the same pad taps give one launch on Patterns but a chain with SEQ held) and hidden latched modes. Code reading also found two small mismatches: SEQ + STOP names a sequence when Sequences are Off, and a new take with SEQ held waits for the pattern end although the docs say next bar.

### Cited Findings

**Edited vs playing pattern**
- `launch()` sets `tr.pattern = p` at once — [context.cpp:1855](../../src/melodee/shell/context.cpp#L1855); the engine waits for the pattern end (default) — [launch_at.cpp:3-9](../../src/melodee/shell/launch_at.cpp#L3), [launch_at.cpp:26-29](../../src/melodee/shell/launch_at.cpp#L26).
- The editors' chip shows the edited pattern, amber while another plays — [common.cpp:117-121](../../src/melodee/pages/common.cpp#L117), used by Roll, Motion and Step Edit — [roll_page.cpp:84](../../src/melodee/pages/roll_page.cpp#L84), [motion_page.cpp:51](../../src/melodee/pages/motion_page.cpp#L51), [step_edit_page.cpp:357](../../src/melodee/pages/step_edit_page.cpp#L357). Cards: "P20 LENGTH", "P20 Q" — [common.cpp:435-459](../../src/melodee/pages/common.cpp#L435).
- The place bar shows "the bars of the pattern playing on the track in view" — [place_bar.h:3-11](../../src/melodee/shell/place_bar.h#L3). Patterns cells: ▶ for the live pattern, NEXT + blink for the queued one — [patterns_page.cpp:52-62](../../src/melodee/pages/patterns_page.cpp#L52), [patterns_page.cpp:71-72](../../src/melodee/pages/patterns_page.cpp#L71).
- A take starts on `track().pattern` — [context.cpp:2907](../../src/melodee/shell/context.cpp#L2907).
- No way to open a pattern in an editor without launching it was found: every edit path takes `track().pattern` ([context.h:105](../../src/melodee/shell/context.h#L105)); opening a Song clip launches it ([sequencing.md:64-65](../../docs/guide/sequencing.md#L64)).
- Two naming schemes: "P" + absolute number (1-128) on the editor chip, cards, Patterns cells and notices — [common.cpp:121](../../src/melodee/pages/common.cpp#L121), [patterns_page.cpp:68](../../src/melodee/pages/patterns_page.cpp#L68); bank letter + number (A1-H16) on Song clips, Song's K2 card and prints — [print.cpp:110-113](../../core/src/melodee/model/print.cpp#L110), [song_page.cpp:111-114](../../src/melodee/pages/song_page.cpp#L111), [common.cpp:558-563](../../src/melodee/pages/common.cpp#L558). Time Correct names a groove source "A3" / "T2 A3" — [time_correct_page.cpp:29](../../src/melodee/pages/time_correct_page.cpp#L29). A memory note already flagged "The Q card still reads 'P1 Q' while the header says A1" (mem:melodee-time-correct-redesign).
- History: "edited vs playing pattern not told apart after a launch" was audit item 2 on 2026-11-15; Kerem picked 2B (one chip, amber when not playing, cards name the pattern), built 540b76e (mem:melodee-ux-audit-2026-11-15). That predates Launch = Pattern end (0.12.0), which made the gap longer (a whole pattern pass instead of under a bar).

**What the pads do**
- Seven pad meanings on SEQ-related pages (see section 1 defaults). The header pads chip names the job — [pad_job.h:21-36](../../src/melodee/shell/pad_job.h#L21).
- SEQ held: the first pad tap launches, later taps in the same hold build a chain; on Patterns (SEQ not held) each tap launches — [seq_layer.cpp:114-124](../../src/melodee/shell/seq_layer.cpp#L114), [seq_layer.cpp:97](../../src/melodee/shell/seq_layer.cpp#L97). A pattern pad acts on release, not press — [seq_layer.cpp:114-117](../../src/melodee/shell/seq_layer.cpp#L114). (Issue #107 fixed a related queue bug in 0.12.0 — [CHANGELOG.md:86](../../CHANGELOG.md#L86).)
- With Sequences On, SHIFT + pad on Patterns is a sequence launch, and Settings > Seq + pad swaps pad and SHIFT + pad only while SEQ is held — [sequences.h:27-30](../../src/melodee/shell/sequences.h#L27).

**Hidden or latched modes**
- Patterns K1-K3 latch into SEQUENCE (tempo, colour) or FOLLOW cards with SHIFT + B1 / B2 and stay there until B1 or VARY resets them — [bindings.cpp:1229-1238](../../src/melodee/shell/bindings.cpp#L1229), [patterns_page.cpp:215-225](../../src/melodee/pages/patterns_page.cpp#L215). The soft key shows the amber tint only while SHIFT is held — [patterns_page.cpp:157-158](../../src/melodee/pages/patterns_page.cpp#L157).
- Sequences page K1-K3: follow action in Full, length/Q/swing in Basic — [bindings.cpp:1245-1251](../../src/melodee/shell/bindings.cpp#L1245).
- LOOP: tap loops the last pad; on Roll/Step Edit loops the bars in view; on Song sets the loop range; held = Looper pad grid; with 16 LEVELS opens the Looper; SHIFT + tap = reverse (pad, notes, or track direction on Patterns); SHIFT held 0.5 s = Looper on/off — [looper_jobs.cpp:144-164](../../src/melodee/shell/looper_jobs.cpp#L144), [shortcut-tables.md:18](../../docs/guide/shortcut-tables.md#L18).
- Any knob turned on any page while SEQ RECORD is on records Motion; MUTE + pad on a kit records a MUTE lane — [motion_page.cpp:3-4](../../src/melodee/pages/motion_page.cpp#L3), [sequencing.md:505-539](../../docs/guide/sequencing.md#L505). A user report of mutes "coming back" was traced to a recorded MUTE lane, and Motion layout B lists every lane so a stray one shows (mem:melodee-motion-lanes-b).

**Armed track, count-in, length**
- Armed: SEQ RECORD LED blinks while armed and during count-in, bright while recording — [lights.cpp:674-675](../../src/melodee/shell/lights.cpp#L674), [lights.cpp:721-722](../../src/melodee/shell/lights.cpp#L721); header armed flag — [common.cpp:65](../../src/melodee/pages/common.cpp#L65); count-in amber metronome chip — [common.cpp:82-83](../../src/melodee/pages/common.cpp#L82). A take goes to the selected track; there is no per-track arm.
- Rec Quantize state: Patterns header only, when there is room — [patterns_page.cpp:144-145](../../src/melodee/pages/patterns_page.cpp#L144).
- Pattern length: K1 card ("Free", "P1 FREE n bars") on Patterns and SEQ held — [bindings.cpp:896-903](../../src/melodee/shell/bindings.cpp#L896), [common.cpp:435-438](../../src/melodee/pages/common.cpp#L435); bar blocks on Step Edit — [step_edit_page.cpp:20](../../src/melodee/pages/step_edit_page.cpp#L20), [step_edit_page.cpp:196](../../src/melodee/pages/step_edit_page.cpp#L196); place bar segments — [place_bar.h:3-11](../../src/melodee/shell/place_bar.h#L3). A Free take's length depends on the other tracks' patterns — [free_length.h:8-13](../../core/src/melodee/shell/free_length.h#L8).
- Key: project root/scale settable on Keys (SAMPLE held), 16 Levels Scale (held), Tempo SHIFT + K1/K2, Pads SHIFT + K1/K2 — [bindings.cpp:889-893](../../src/melodee/shell/bindings.cpp#L889), [bindings.cpp:921-924](../../src/melodee/shell/bindings.cpp#L921), [bindings.cpp:1100](../../src/melodee/shell/bindings.cpp#L1100), [bindings.cpp:1179](../../src/melodee/shell/bindings.cpp#L1179); a separate per-track progression key (ProgKey) on Keys Prog and 16 Levels Chords — [bindings.cpp:917-919](../../src/melodee/shell/bindings.cpp#L917), [bindings.cpp:1177](../../src/melodee/shell/bindings.cpp#L1177). Two voicing lists: Stage CHORD (Close, Open, Drop 2, Spread) and Prog (File, Close, Open, Spread) — [instrument-and-midi-tracks.md:58-60](../../docs/guide/instrument-and-midi-tracks.md#L58), [instrument-and-midi-tracks.md:313](../../docs/guide/instrument-and-midi-tracks.md#L313).

**Two code/doc mismatches found by reading (not checked on the MPC)**
- SEQ + STOP with Sequences Off: `seq_button` does not check `sequences_on`; it still turns the track off and the notice reads "T1 off in SEQ 1" — [seq_layer.cpp:176-189](../../src/melodee/shell/seq_layer.cpp#L176). With Sequences Off there is no sequence in hand — [sequences.h:22-25](../../src/melodee/shell/sequences.h#L22). The guide lists SEQ + STOP under "for Sequences on" ([sequencing.md:21-35](../../docs/guide/sequencing.md#L21)) and again under Hold SEQ without that condition ([sequencing.md:179-180](../../docs/guide/sequencing.md#L179)).
- New take (SEQ held + SEQ RECORD): `new_take` → `launch_one` → `pick(t, p)` → `hand_launch(false)` = Pattern end — [seq_layer.cpp:50-61](../../src/melodee/shell/seq_layer.cpp#L50), [seq_layer.cpp:40](../../src/melodee/shell/seq_layer.cpp#L40), [scene_jobs.cpp:47](../../src/melodee/shell/scene_jobs.cpp#L47); then `seq_record()` starts recording at once while playing — [seq_layer.cpp:57-58](../../src/melodee/shell/seq_layer.cpp#L57). The guide and the launch_at comment say a new take starts at the next bar — [sequencing.md:64-65](../../docs/guide/sequencing.md#L64), [launch_at.cpp:8-9](../../src/melodee/shell/launch_at.cpp#L8). VARY, Recall, undo and the off-track take do pass `LaunchAt::NextBar` — [generator_jobs.cpp:53](../../src/melodee/shell/generator_jobs.cpp#L53), [capture_jobs.cpp:74](../../src/melodee/shell/capture_jobs.cpp#L74), [context.cpp:2169](../../src/melodee/shell/context.cpp#L2169), [context.cpp:2929](../../src/melodee/shell/context.cpp#L2929).

**Stale text**
- QUICKSTART "Record a beat" assumes the Sequences page and pads that play — [QUICKSTART.md:171-192](../../docs/QUICKSTART.md#L171).
- Code comments still name a "Steps" page and "SCENE" keys (removed or renamed 2026-11-13/15) — [erase_copy.h:13](../../src/melodee/shell/erase_copy.h#L13), [erase_copy.h:25](../../src/melodee/shell/erase_copy.h#L25), [patterns_page.cpp:13-15](../../src/melodee/pages/patterns_page.cpp#L13); the screen shows SEQUENCE ([patterns_page.cpp:156](../../src/melodee/pages/patterns_page.cpp#L156)).
- Settings' SEQ door also holds Autosave — [settings_page.cpp:60-61](../../src/melodee/pages/settings_page.cpp#L60).

### Inferences
- Pattern end launch plus "edit = launch" means a player can only edit the next pattern by queuing it, and for up to a whole pattern pass the screen edits one pattern while the speakers play another. The amber chip is the only sign on the editors; the place bar points at the other one.
- One naming scheme for patterns everywhere (P20 or B4) would remove a translation step between Patterns/editors and Song.
- Same pads, different result (launch vs chain) depending on whether SEQ is held is easy to trip over when launching two patterns in a row in one hold.
- Candidate simplifications (with rule checks):
  - Header while a launch waits: name both, e.g. the chip "P5" amber plus "▶P1" (reuses `edit_pattern_chip` and `playing_patterns`). Fits "one job per page"; no new keys. Status: extends built pick 2B; not proposed.
  - Pick one pattern name (A1-H16 matches the bank LEDs and Song; P1-128 matches cells). Display-only. Status: leftover noted in mem:melodee-time-correct-redesign; not proposed.
  - SEQ + STOP with Sequences Off: drop "in SEQ n" from the notice (one-line). Status: not proposed.
  - New take: pass `LaunchAt::NextBar` as VARY and Recall do, or update the guide to say Pattern end. Status: not proposed; needs a device check of where notes played during the wait land.
  - Chains: only build a chain when the first pad is still held (hold + taps), so plain taps in one SEQ hold each launch. Behaviour change to a picked feature (round 2 seq-sheet2 B, 56ff8af); needs Kerem's pick.
  - Key in fewer places: keep Keys (SAMPLE held) as the one place for the project key and have 16 Levels Scale and Tempo show it read-only, or the reverse. Status: "the key can be set on four pages" flagged in round-2 audit, not picked.
  - Rules to respect: printed keys first (Half/Double Seq, Count-In, Rec Q, Song, Time Correct, Recall stay on their printed SHIFT + pads, mem:melodee-seq-hold-flow); SEQ hub keeps B1-B3 PATTERNS/ROLL/MOTION; one-press toggles; no push-and-turn; keys, not list sheets; no 64-pad grids (rejected); no auto-repeat audition (a pad on Roll that only plays would need to stay a single hit).

### Gaps
- Not checked on the MPC: what the player sees and hears while a new take waits for the pattern end, and whether the take lands in the old or new pattern (engine record target not traced).
- Whether `patterns_cards` is reset when leaving Patterns by another route (e.g. SEQ tap to Roll) was only checked by grep for assignments ([patterns_page.cpp:220](../../src/melodee/pages/patterns_page.cpp#L220), [patterns_page.cpp:224](../../src/melodee/pages/patterns_page.cpp#L224)); no other reset was found.
- No usage-log data (Settings > USAGE LOG, mem:melodee-ux-audit-2026-11-15) was read, so which of these points users actually hit is not known.
