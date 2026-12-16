# Cut Melodee's second paths, not its features

Melodee does not need fewer features or shorter key paths. On most of the 15 tasks, its shortest path is as short as the stock MPC Sample 1.4's. On loading, live recording and muting it is shorter. The cost to the player is elsewhere. The same job is reached in two to four places, with different keys, knob orders and words. Two latched modes take keys that the hub rule keeps for the page. Defaults and docs disagree. Many screens print one fact two or three times. **Simplify in three passes.** (a) Fix 17 likely defects. Most were read from code and none was checked on the MPC. Two can lose work: LOAD with Autosave on does not save first, and plug-in preset loads have no undo. Four are rule breaks visible in the renders: History drawn over the knob cards, Sequences names cut to four letters, "PAD FX PAD FX", and clipped carousel words. Extend the preview audit so these stay fixed. (b) Remove second paths inside designs Kerem already picked. Give kit tracks the same Stage key roles as the other engines (pick S-B), with one FILTER page and the pad's FX chain on Stage. Retire the old sampler page map once its second-row values are on Stage. Give every chain door the mixer's FX map. Put the same idea on the same knob. Light the pad a job will fill before it acts. Cut notices to a glyph and 1-3 words. (c) Bring Kerem a short list of decisions that reopen picks: one swing, one home for the key, one pattern name, one confirmation rule, and save in place with Autosave on. The other devices show why this order is right. Move, the SP-404 MKII and the Digitakt II are short because one grammar and one knob position hold everywhere, and because they remove steps (autosave, autoload with undo, a blinking destination pad). Melodee already has most of those removed steps, so what it gains next is consistency.

All Melodee facts below come from code and docs at HEAD bca57ccb (2026-12-09) and from preview renders dated 2026-12-06. Those renders match HEAD for every in-scope drawing file. Nothing was run on the MPC.

## Short paths everywhere except six deep spots

The table compares the shortest path for each task. **The counting rules differ by column, so compare with care.** For Melodee and the stock MPC, a chord (SHIFT + key, or a held key + press) counts as 1 press. The Move, Push, Digitakt II and SP-404 notes count a modifier chord as 2 presses, so their numbers run about one higher per chord. P = press, T = turn of the encoder or a knob. The Melodee figures are tallies from code and docs, with Full mode and default settings, starting on Stage of a used kit track. The stock figures are inferred by counting the steps in Akai's guide, which is still the v1.3.0 manual, plus the 1.4.0 release notes ([Akai guide](https://www.akaipro.com/guides/mpc-sample/index.htm); [1.4.0 notes](https://cdn.inmusicbrands.com/akai/sample/MPC%20Sample%201.4.0%20Release%20Notes.pdf)). The Move and Push figures are inferred from the manuals for Move 2.1.5 and Push 2.4.16 ([Move manual](https://www.ableton.com/en/move/manual/); [Push manual](https://www.ableton.com/en/push/manual/)). The Digitakt II figures come from the OS 1.01 manual, while the current OS is 1.17 ([DT2 manual](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)). The SP-404 figures come from the v5 reference ([SP v5 manual](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)). In those two columns, "derived" means counted from numbered manual steps and "inferred" means some steps were filled in by the researcher.

| Task | Melodee (tally) | Stock MPC Sample 1.4 (inferred) | Move; Push 3 where different (inferred, chord = 2) | Digitakt II (chord = 2) | SP-404 MKII (chord = 2) |
|---|---|---|---|---|---|
| T1 new / open project | New 3 P; after NEW, +2 P 2 T to make track 1. Open 4 P + 1+ T; +2 from an empty track (MENU route) | New ≈3 P + 1 T (+1 confirm); load ≈4-5 P + 2-3 T | New 2 from power-on, 4 inside a Set; open 3. Push 2 | New ≈4 P + scroll (inferred) | Open 3 (derived); no "new" command |
| T2 load sample to pad | 3-4 P + 1+ T; next pad 2 P, or Shift + pad 1 | ≈5 P + 2 T | ≈3 P + turns (autoload); next pad ≈1 + turns | ≈14 P + browse in OS 1.01 (derived); OS 1.10 direct load not counted | ≈9 P + turns from SD (derived) |
| T3 record to pad | 3 P (+0-3 T); Recall 1 | ≈3 P; Recall 1 | 2-3 | ≈6 P + turns (derived) | 4 (derived); skip-back 3 |
| T4 chop to pads | 3 P + 1-3 T; Manual 4 + 1 per slice | ≈3 P (16-slice cap) | ≈4 P + turns (equal slices only) | OS 1.15 Slice machine not counted | ≈8 P + 1 per slice by tap (derived); ≈13 auto mark (inferred) |
| T5 trim / tune / reverse | Trim 1-2 P + 2 T; tune 3 P + 1 T (2 in Basic); reverse 1; AMP ENV up to 4 P | Trim ≈2 P + 2 T; tune ≈3 P + 1 T; reverse 1 | Pad tap + turns; reverse ≈4 P | 1 page key + 1 turn per value | Reverse 2; trim and tune: mode key + pad + turns |
| T6 step-program drums | STEPS: 2 to enter + 1 per sound + 1 per step (3 sounds × 4 steps = 17 P) | No step grid; ≈5 P + 4 T for 4 kicks, inferred only and not confirmed by the guide | 1 per step + 1 pad (Push same) | ≈8 P for a 4-kick bar (derived) | ≈12 P for a 4-kick bar (inferred) |
| T7 live record, quantized | 3 P + hits (Rec Quantize on by default); after the fact Recall 1 | ≈5 P | 2, or Capture 1 | RECORD + PLAY to start, PLAY to leave (not tallied) | ≈6 P + settings (derived) |
| T8 melodic part | ≈6 P + 2-3 T on a plug-in track; new plug-in track 3 P + 2+ T | 16 Levels Tune 2-4 P; no keygroups or chords | Keys & Scales 2 + wheel; no chord mode | KEYBOARD 1; setup 2 + turns | CHROMATIC Shift + pad 4 = 2; no chord mode |
| T9 edit notes | Open Roll 1 (SEQ held + B2); delete 1; move a note 3 | ≈2 P + 2 T (list Step Edit) | Hold step + one control | Hold step + knob | Microscope in TR-REC (not tallied) |
| T10 add effect | Track chain 4 P + turns; via Mixer ≈7-8; kit pad chain ≈8 P + turns | Knob FX ≈4 P + 1 T, one effect | ≈2 P + turns (2 fixed slots); Push ≈3 | FX page key + turn | 1 (dedicated FX key) |
| T11 level / mute / solo | Level 1 chord + 1 T; mute 1 chord; solo MUTE + Shift + pad | Pad level ≈3 P + 1 T; mute 2; no solo found | Mute/solo 2-3; level = hold + Volume | Mute 2; no solo in the 1.01 manual | Pad mute = 3-key chord; no solo outside TR-REC |
| T12 variation | Copy pattern 2; empty pattern 1; VARY 4-5; Sequences on ≈5 via Settings | New / launch sequence 1; Double Seq 1 | Duplicate clip 1 | Copy pattern ≈5 (derived) | Copy 4 |
| T13 arrange | Song by hand ≈4-5 per clip (16 clips ≈65-80); jam TAKE 3-4 after playing | 2 per song step (8 steps ≈17-18) | No song mode | Song rows, not tallied | No song mode; chains of up to 16 |
| T14 undo | 1 (512 steps) | 1 (depth not documented) | 1 | No general undo | Only in pattern recording and the looper |
| T15 save / export | Save 0 (autosave); in place 4 with Autosave on, 2 with it off; mixdown ≈5 + turns + name; freeze 2-3; resample 2 | Background autosave; Save Project ≈3 P + 1 T + name (turn + push per letter); mixdown 3 + name, stereo only | Save 0; export only from the web Move Manager. Push Save 1 | Save 2 | No save step; per-pad stems via Shift + pad 14 |

Sources for the Melodee column: [navigation_and_controls.md](../research_notes/Melodee%20music%20workflow%20simplification/navigation_and_controls.md) §3, [sequencing_and_arrangement.md](../research_notes/Melodee%20music%20workflow%20simplification/sequencing_and_arrangement.md) §1 and [mix_plugins_projects.md](../research_notes/Melodee%20music%20workflow%20simplification/mix_plugins_projects.md) Q1. Each of those cites the code line for every step.

Against the stock app, Melodee is equal or shorter on T1-T5, T7, T9, T11, T14 and T15 save. Several of those paths are the stock paths, because Melodee keeps every printed key and every printed Shift + pad job, except that Pad 8 opens Settings ([coming-from-the-stock-mpc-sample.md](../docs/guide/coming-from-the-stock-mpc-sample.md)). Melodee also has most of the removed steps that make Move short. Autosave writes 3 s after the last control ([autosave.h:6-33](../src/melodee/shell/autosave.h)). Note Recall (Shift + SEQ RECORD) does what Move's Capture does ([capture_jobs.cpp:3-12](../src/melodee/shell/capture_jobs.cpp)). Audio Recall puts the last phrase on a pad with one chord. A take goes to the selected track with no arm step. Undo keeps 512 steps with a list. The Digitakt II and the SP-404 have no general undo, and neither Akai nor Ableton documents an undo depth.

**Six spots are deep**, and each one is depth that Melodee added. (1) A kit pad's own effect chain is four presses of Shift + KNOB FX (Rack, Bus, Master, then PadFx), about 8 presses before an effect is on, and kit Stage has no FX page ([mix_hub.h:18-44](../src/melodee/shell/mix_hub.h)). (2) Step programming needs Shift + SEQ, then Shift + B1 for STEPS, then a SAMPLE-held pick for each sound ([step_edit_page.cpp:576-581](../src/melodee/pages/step_edit_page.cpp)). Move and the Digitakt II need one press per step plus a pad. (3) Placing Song clips by hand costs 4-5 actions a clip, because PLACE does not move the cursor ([song_page.cpp:438-452](../src/melodee/pages/song_page.cpp)). (4) With Autosave on, a forced save in place goes through the project list (4 presses), because B1 is SAVE AS ([project_page.cpp:101-111, 385-386](../src/melodee/pages/project_page.cpp)). (5) Turning Sequences on takes a Settings door and a row ([settings_page.cpp:57-61](../src/melodee/pages/settings_page.cpp)). (6) From a new empty project, Shift + Pad 16 and Shift + Pad 8 are locked until track 1 exists, so Project and Settings are reached through the MENU ([shell.cpp:370, 859](../src/melodee/shell/shell.cpp)). Save As and Song export also add a Name sheet.

## The cost sits in second paths, latched modes and doubled screens

### Navigation: three hub grammars and two latched modes

Melodee has 53 page ids (three of them aliases) and about 20 overlays and sheets ([ui_state.h:22-34](../src/melodee/shell/ui_state.h); [page.h:28-50](../src/melodee/pages/page.h)). The three hubs do not share one grammar. SAMPLE (Stage) changes B1-B3 per engine, so there are five tables. SEQ has one fixed row. The mix hub has two rows: SENDS / EQ / COMP on the Mixer, and MIXER / – / FX on the chain pages ([engine_info.cpp:137-158](../core/src/melodee/engine/engine_info.cpp); [controls_rules.h:14-46](../src/melodee/shell/controls_rules.h)). The same idea sits on different keys per engine. FILTER is under B3 on a kit but B1 on a keygroup. ARP and CHORD are absent on kits. Track FX is Stage B3 on keygroup, plug-in and audio tracks and absent on kits. Kerem's 2026-11-13 pick S-B was "same key roles on every track" ([memory: melodee-seq-hold-flow.md](local-memory/melodee-seq-hold-flow.md)). The kit table does not follow it yet.

Hubs remember a page per track, so one key press gives different screens depending on history. Back is Shift + encoder push over a 16-deep stack. It does a different job on Song (adds a marker), on the Project list (goes up a folder) and on the Mixer tracks row (opens the Name sheet) ([shell.cpp:638-646](../src/melodee/shell/shell.cpp)). Push has about 13 meanings by page. Mixer, Looper, track select and track colour have no printed key. They are reached by PAD FX + KNOB FX, LOOP + 16 LEVELS, PAD BANK held + pad (stock uses that gesture to jump banks), and MENU HERE only ([menu.h:173](../src/melodee/shell/menu.h)).

Two latched modes cut across "hub keeps B1-B3". **Knob FX on** owns K1-K3 on every page. The stock app does the same ("while it is engaged K1–K3 do nothing else", [Akai Knob FX](https://www.akaipro.com/guides/mpc-sample/knob_fx.htm)), so that stays. **Note Repeat latched** is the surprising one. `repeat_keys()` is true on every page except Song and Looper (on Stage only while held), and B1-B3 then set repeat rates ([note_repeat.h:21-25](../src/melodee/shell/note_repeat.h); [note_repeat.cpp:31-38](../src/melodee/shell/note_repeat.cpp)). By that code, BACK on Samples, Project and Settings stops being BACK. The controls audit only counts `repeat_held`, so it does not flag this ([controls_rules.h:36](../src/melodee/shell/controls_rules.h)).

Undo is the one control that behaves the same everywhere: Shift + −, 512 steps, held for a list. Confirmation has no single rule. Emptying a kit pad with ERASE + pad does not ask. Erasing that pad's notes with ERASE + SEQ RECORD does ask. Project delete uses press-twice, the browsers use the Ask sheet, and Song clip erase acts on press with no question ([shell.cpp:480-485, 885](../src/melodee/shell/shell.cpp); [basics.md:161-196](../docs/guide/basics.md)). Kerem did not choose that mix; it was set during the Erase/Copy build ([memory: melodee-erase-copy-contextual.md](local-memory/melodee-erase-copy-contextual.md)).

### Sampling: two page sets, two trims, and targets the player cannot see

The printed-key jobs are short: CHOP, SAMPLE RECORD, Audio Recall, Shift + LOOP for reverse. The rest has these costs:

- **Stage's B keys step forward only.** In Full, LAYERS sits between TRIM and TUNE. TUNE costs 3 presses and AMP ENV costs 4 ([stage_map.h:101-115](../src/melodee/shell/stage_map.h)).
- **Two trims use different knob maps.** The browser's trim view is K1 JUMP, K2 START, K3 END. TRIM is K1 start, K2 end, K3 loop ([browse_trim.h:44-53](../src/melodee/shell/browse_trim.h); [bindings.cpp:656-675](../src/melodee/shell/bindings.cpp)).
- **Two navigation sets cover the same pad pages.** Stage has 4/4/5 pages with COLOUR and SENDS, and Shift + K for second values. The older sampler map has 11 pages in 4/3/4, with second values on the wheel ([sampler_map.h:14-19](../src/melodee/shell/sampler_map.h); [sampler_common.cpp:221-224](../src/melodee/pages/sampler_common.cpp)).
- **Record and Input Config share K1-K3 and B1 MONITOR.** Input Config adds only B2 INPUT FX ([input_config_page.cpp:3-13](../src/melodee/pages/input_config_page.cpp)).
- **Five region-to-file jobs** each have their own key, folder and naming. Save Sample alone always opens the Name sheet ([context.cpp:1476-1491](../src/melodee/shell/context.cpp)).
- **Tempo fit has two controls in two vocabularies.** The FOLLOW page and Shift + Pad 15 set the same `FollowHow` value ([sample_mode.cpp:362-373](../src/melodee/shell/sample_mode.cpp)).
- **STEMS names two features:** source separation and Song export.
- **Shift + SAMPLE SELECT** has four jobs by context ([shell.cpp:541-546](../src/melodee/shell/shell.cpp)).

At least seven rules pick the target pad: last pad, tapped pad, next empty after the last pad, first empty from A01, first empty from a chosen bank, next empty after the source, and first empty track. Kerem said "no" to unifying them (audit pick 4, [memory: melodee-ux-audit-2026-11-15.md](local-memory/melodee-ux-audit-2026-11-15.md)). The open problem is that the player cannot see the target. The browser header shows only Push's target. With Shift held, the pads light the printed Shift jobs, not the pad Shift + pad will fill ([pad_lights.cpp:781-786](../src/melodee/shell/pad_lights.cpp)). Record shows the take's pad only once armed ([record_page.cpp:36](../src/melodee/pages/record_page.cpp)). Recall names its pad only afterwards, in a notice. Record and Resample onto a filled pad drop the pad's settings with no notice, while browser Push keeps them and says "settings kept" ([sample_files.cpp:215-240, 380-393](../src/melodee/shell/sample_files.cpp)).

### Sequencing: the pads change job, and the screen can edit a pattern the player does not hear

The pattern is the one unit of material, 128 per track. Six mechanisms reorder patterns: sequences, chains, sequence chains, follow actions, Song clips and jams. Two capture after the fact: note Recall and the jam log. Since 0.12.0, Sequences are off by default. That was decided on 2026-12-03 after users confused sequences and patterns, and built in 99ccaab9 ([sequences.h:22-25](../src/melodee/shell/sequences.h); [memory: melodee-optin-sequences.md](local-memory/melodee-optin-sequences.md)). With Sequences Off the model is already simple: tracks × patterns, then Song.

What remains costly:

- **The pads have seven meanings across the SEQ pages, and none of those pages only plays.** On Patterns the pads launch patterns ([pad_context.h:61-62](../src/melodee/shell/pad_context.h)). A Roll pad writes a note even when the player only wants to hear it ([roll_page.cpp:267-289](../src/melodee/pages/roll_page.cpp)).
- **The default launch timing hides which pattern is playing.** Launch = Pattern end is the default, and `launch()` makes the new pattern the edited one at once ([context.cpp:1855](../src/melodee/shell/context.cpp); [launch_at.cpp:3-9](../src/melodee/shell/launch_at.cpp)). For up to a whole pattern pass, the screen edits one pattern while the speakers play another. The amber chip (pick 2B, 540b76e) is the only sign, and the place bar follows the other pattern. Pick 2B predates Launch = Pattern end, which made the gap longer.
- **Two swings stack under one label.** The project swing (Patterns K3, SEQ held K3, Tempo K2) and the pattern's feel swing (Time Correct K3, silent at the default strength 0) both read SWING ([bindings.cpp:950-956, 1319-1321](../src/melodee/shell/bindings.cpp); [pattern.h:188-190](../core/src/melodee/model/pattern.h)). The guide calls the Patterns card the pattern's swing, and the QUICKSTART calls it the project's ([sequencing.md:181-182](../docs/guide/sequencing.md); [QUICKSTART.md:175-177](../docs/QUICKSTART.md)).
- **Q is one value on four controls.** It is K2 on Patterns and K1 on Time Correct.
- **The project key can be set on four pages.**
- **A pattern has two names:** P1-128 on the editors and Patterns, A1-H16 on Song and Time Correct ([common.cpp:121](../src/melodee/pages/common.cpp); [print.cpp:110-113](../core/src/melodee/model/print.cpp)). About 14 timing controls sit in 8 places.
- **Arrangement has overlapping routes.** There are three ways to write Song clips and three Song-free ways to play patterns in order. The jam TAKE is the cheapest route to a Song (3-4 actions after playing).
- **Audio tracks break the usual take rule.** A take replaces the old one in one pass, ignores Free length, and needs a saved project ([audio_jobs.cpp:136-155](../src/melodee/shell/audio_jobs.cpp)).

### Mixing, plug-ins and projects: four doors to one chain, and saves the player cannot see

The one-channel Mixer is the hub, built as picked on 2026-11-24. The same track chain has four doors: the Mixer FX block, Shift + KNOB FX, Stage B3 FX on non-kit tracks, and MENU GO 11. These use three control maps. On the Mixer block, −/+ steps effects and a MUTE tap bypasses. On the chain page, −/+ steps parameter rows and MUTE has no job. On Stage FX, Push steps slots. Each door also returns the player to a different place after a pick ([mixer_page.cpp:586-600](../src/melodee/pages/mixer_page.cpp); [chain_page.cpp:230-352](../src/melodee/pages/chain_page.cpp); [context.cpp:1703-1707](../src/melodee/shell/context.cpp)). After changing −/+ on the Mixer, Kerem's own rule was "if −/+ change for FX, change for everything" ([memory: melodee-mixer-focus.md](local-memory/melodee-mixer-focus.md)). The chain page has not followed.

Effects are processed in 13 places. Three compressors use three K orders. The strip COMP is AMOUNT / RATIO / SPEED. The insert is THRESH / RATIO / MAKEUP. The master is ATTACK / RELEASE / AMOUNT ([bindings.cpp:461-485](../src/melodee/shell/bindings.cpp); [effect_info.cpp:70](../core/src/melodee/engine/effect_info.cpp)). Pan moves between Shift + K1, K2 and K3 by page. Knob FX uses MPC names ("Reverb Small"), while the chain picker uses Melodee names ("Room"). A track, submix or bus strip has no knob for Trim or Width, although MIXER_PLAN says Width is in the Menu ([MIXER_PLAN.md:229](../docs/MIXER_PLAN.md); [menu.h:123-181](../src/melodee/shell/menu.h)).

Settings has 8 doors and about 85 controls. Three takeover rows appear twice under two names, Autosave sits in the SEQ door, File sharing in AUDIO, and Reset factory settings in MIDI ([settings_page.cpp:53-74](../src/melodee/pages/settings_page.cpp); [midi_config_rows.h:18-30, 60-62](../src/melodee/shell/midi_config_rows.h)).

Saving has three problems. UNSAVED shows only on the Project page and on Exit ([project_page.cpp:94-116](../src/melodee/pages/project_page.cpp); [common.cpp:60-95](../src/melodee/pages/common.cpp)). Autosave never writes while the sequencer plays or the Looper is armed ([autosave.h:13-33](../src/melodee/shell/autosave.h)). Plug-in preset loads and plug-in parameter turns have no undo ([plugin_jobs.cpp:235-241](../src/melodee/shell/plugin_jobs.cpp); [undo_scope.cpp:60-97](../src/melodee/shell/undo_scope.cpp)).

### Screens: the frame is consistent, the pictures say things twice

The frame passes the rules everywhere. Every in-scope page uses the same soft-key row, header and three-card strip, and the card anatomy matches the FM-1 design doc. The 11 px floor holds because `Paint::fit` never shrinks text below it ([tokens.h:58-74](../src/melodee/ui/tokens.h); [knobs.cpp:18-75](../src/melodee/ui/knobs.cpp)). Fader, Card access, Motion, the Looper rings, the Compressor's gain-reduction graph, Trim's coloured flags, Input Config's socket row, the tuner and the Stems tiles are the calm examples to copy.

The load is in the pictures, in four forms:

- **Doubling.** "A09 Brk 5" repeats the raised pad. Trim and Chop print END − START as a number. FOLLOW shows three times (key, pill, card). Sequences prints the follow action beside the cards that already show it. The Seq sheet's NOW / NEXT / AFTER column repeats the cell marks.
- **Notices written as sentences.** One count finds 415 `notice()` strings, 193 of four words or more. Another finds 316 distinct prefixes, 86 of five words or more. A long notice wraps to three lines over the picture ([chrome.cpp:181-190](../src/melodee/ui/chrome.cpp)). The 2026-11-15 audit and round 3 both flagged this, and it is still open.
- **Colour roles.** Amber has about ten meanings in 127 uses. Red frames asks that lose nothing ("Start a new project?"). The LCD palette sets every state colour to one ink, so on LCD only shapes tell states apart ([palettes.h:64-68](../src/melodee/ui/palettes.h)).
- **Duplicated drawing code.** There are 17 hand-drawn 4 × 4 pad grids, three copies of a fact block and three list-row styles. `wide_sheet` has one caller (Vary), and `ui::sheet` has none.

## The other four devices are short by grammar and removed steps

**Move** has four gesture shapes: press a target; hold a target and turn one control; hold a verb and press a target; Shift + a printed step. It also removes whole steps. There is no save, because Sets auto-save. There is no load confirm: the browser autoloads while scrolling, and Undo is the way back. Selecting a track arms it, launches wait for the next bar, and there are no scene buttons ([Move manual](https://www.ableton.com/en/move/manual/)). Its longest flows are the Shift + wheel-press lists for slice, reverse and input source. Those are the parts reviewers found slower. On Melodee they would break "no push-and-turn" and "keys not list sheets". Move has no song mode, and Ableton keeps four tracks on purpose ([MusicRadar, 21 Nov 2024](https://www.musicradar.com/music-tech/no-we-do-not-intend-to-add-four-more-instrument-tracks-to-move-ableton-responds-to-critics-of-moves-limited-track-count); [Sound On Sound](https://www.soundonsound.com/node/4932613)). So Move is not the model for T13.

**The SP-404 MKII** is the closest hardware: 16 pads, three CTRL knobs plus VALUE, and a small screen. Its best idea is that empty pads blink red and the press that picks one also starts or commits the job. That makes sampling 4 presses and skip-back 3 ([SP v5 manual p.33-39](https://static.roland.com/assets/media/pdf/SP-404MK2_v5_reference_eng03_W.pdf)). Reverse, loop, gate and BPM sync are lit per-sample toggle keys. Holding REMAIN while turning applies an edit to the whole bank. Users criticise its 3-key chords and modifiers whose meaning changes by screen ([MusicRadar](https://www.musicradar.com/reviews/roland-sp-404mkii)).

**The Digitakt II** is short because of one grammar. A scope key plus RECORD / STOP / PLAY does copy, paste and clear at every scope. Repeating the paste undoes it. Holding a step and turning any knob sets a lock. Knob positions are fixed: the manual can say "knob H is COND" ([DT2 manual p.19, 47-48, 86-88](https://www.analoguehaven.com/elektron/digitakt-ii/manual.pdf)). The steps reviewers attacked were the extra stages around the main controls: the pool-then-track sample load (about 14 presses in OS 1.01, removed in OS 1.10) and a long modulation list ([SOS review](https://www.soundonsound.com/reviews/elektron-digitakt-ii); [DT2 release notes](https://www.elektron.se/en/digitakt-ii-os-release-notes)).

**The stock MPC Sample** is shortest where one printed key does the whole job (Chop, Recall, Reverse, Double Seq, Resample). It is longest where the encoder walks a list: the browser, Project, FX Select, name entry one letter at a time, and Step Edit. Reviewers praise "barely any menu dives". They criticise a primitive Step Edit, a one-track sequencer, the 16-slice cap, a weak Song mode and a single Knob FX ([Sound On Sound](https://www.soundonsound.com/reviews/akai-mpc-sample); [KVR](https://www.kvraudio.com/forum/viewtopic.php?p=9221619)).

Three lessons transfer to 16 pads, three pots and three soft keys without breaking Melodee's rules:

- **Show the destination on the pads before acting** (SP-404). This does not need one unified target rule.
- **Keep one knob position for one idea, and enforce it** (Digitakt II).
- **Make undo the reason not to ask** (Move). Melodee's 512-step undo with a list can carry this.

These do not transfer: Move's 32-pad split and scene swipe, Push's 64-pad Loop Selector (64-pad ideas are rejected), Shift + wheel-press option lists, and 3-key chords.

## Seventeen likely defects to fix first

None of these was checked on the MPC. "Render" means it was seen in the 2026-12-06 preview, which matches HEAD for that file. "Code" means it was read from code only.

| # | Defect | Source | Evidence | Fix |
|---|---|---|---|---|
| 1 | LOAD of another project with Autosave on does not save first. Edits from the last 3 s, or made while playing, can be lost, and the LOAD card shows no "CHANGES LOST". NEW does save first. | Code | [project_page.cpp:278-280](../src/melodee/pages/project_page.cpp) → [project_store.cpp:1017-1024](../src/melodee/shell/project_store.cpp); [project_jobs.cpp:31](../src/melodee/shell/project_jobs.cpp) | Save first on LOAD, as `start_new_project` does |
| 2 | Plug-in preset loads (a PRESETS turn loads when the turn stops) and plug-in parameter turns have no undo and no question; autosave writes them 3 s later | Code | [plugin_jobs.cpp:235-241](../src/melodee/shell/plugin_jobs.cpp); [undo_scope.cpp:60-97, 114-121](../src/melodee/shell/undo_scope.cpp) | One undo step per preset load holding the state blob (reuse `PluginSwap`, 5902e3c). For parameter turns, measure the blob cost against the 64 MB budget first |
| 3 | Note Repeat latched takes B1-B3 on every page except Song and Looper, including BACK on Samples, Project and Settings | Code | [note_repeat.h:21-25](../src/melodee/shell/note_repeat.h); [note_repeat.cpp:31-38](../src/melodee/shell/note_repeat.cpp) | Limit `repeat_keys()` to pages whose pads play notes (Stage, Roll, Step Edit PLAY), or to while NOTE REPEAT is held; add the case to the controls audit |
| 4 | History (undo list) is drawn over the knob cards: rows reach y 236, and the knob zone starts at 188 | Render | [history.png](../build/melodee-preview/history.png); [history_sheet.cpp:38-69](../src/melodee/pages/history_sheet.cpp) | Use a `frame()` without cards, or six rows |
| 5 | Sequences cells cut names to fit ("BREA", "VERS") | Render | [scenes 2x.png](../build/melodee-preview/scenes%402x.png); [scenes_page.cpp:97-101](../src/melodee/pages/scenes_page.cpp) | Show the number in the cell and the full name in the right column, or wrap to two lines |
| 6 | Pads grid abbreviates names ("Break 5" → "Brk 5"); open since round 3 (2026-11-12) | Render | [pads.png](../build/melodee-preview/pads.png); [common.cpp:1219-1224](../src/melodee/pages/common.cpp) | Drop `short_form`; give long names two lines |
| 7 | Empty-track carousel neighbours are clipped mid-word ("Keygrou", "Plugir") | Render | [stageemptytypes.png](../build/melodee-preview/stageemptytypes.png) | Show neighbours as glyphs only, or fade them before the edge |
| 8 | Pad FX header reads "PAD FX PAD FX" | Render | [punch.png](../build/melodee-preview/punch.png); [punch_page.cpp:49](../src/melodee/pages/punch_page.cpp) | Drop the page pill |
| 9 | The ERASE + kit pad ask is titled "Erase Events", not a question; every other ask follows confirm2 B | Render | [erasepad.png](../build/melodee-preview/erasepad.png); [ask_sheet.cpp:45-46](../src/melodee/pages/ask_sheet.cpp) | Use a question title in Melodee ("Erase pad A01?"); keep the stock words for Purist |
| 10 | Compressor: the B3 BYPASS LED is lit when bypassed, and the header LED is lit when active | Render | [compressoroff.png](../build/melodee-preview/compressoroff.png) | A lit LED means "on" on both |
| 11 | QUICKSTART "Record a beat" says SEQ opens Sequences and then "play the pads". Under the Sequences Off default, SEQ opens Patterns, where the pads launch patterns. The guide and QUICKSTART also disagree on the scope of K3 SWING | Docs | [QUICKSTART.md:171-192](../docs/QUICKSTART.md); [page_stack.cpp:38](../src/melodee/shell/page_stack.cpp); [pad_context.h:61-62](../src/melodee/shell/pad_context.h) | Rewrite the steps: SEQ for length and Q, then SAMPLE before playing |
| 12 | SEQ + STOP with Sequences Off still turns the track off, and the notice reads "T1 off in SEQ 1" | Code | [seq_layer.cpp:176-189](../src/melodee/shell/seq_layer.cpp); [sequencing.md:179-180](../docs/guide/sequencing.md) | Drop "in SEQ n" when Off; fix the guide line |
| 13 | A new take (SEQ held + SEQ RECORD) launches at Pattern end, while recording starts at once. The guide and the `launch_at` comment say next bar | Code | [seq_layer.cpp:50-61](../src/melodee/shell/seq_layer.cpp); [launch_at.cpp:8-9](../src/melodee/shell/launch_at.cpp) | Pass `LaunchAt::NextBar` as VARY and Recall do, or change the guide. Check on the MPC where notes played during the wait land |
| 14 | CHOP on an empty pad or a non-kit track returns with no notice; the MENU comment says Chop "says why not" | Code | [sample_mode.cpp:115](../src/melodee/shell/sample_mode.cpp); [menu.cpp:50](../src/melodee/shell/menu.cpp) | Use `kit_pad()`, which already gives "Chop: no sample" |
| 15 | Chop's B1 is labelled CANCEL but goes back; cuts already made stay and are written into the WAV | Code | [chop_page.cpp:140, 446](../src/melodee/pages/chop_page.cpp); [sample_mode.cpp:119](../src/melodee/shell/sample_mode.cpp) | Relabel it BACK (a real cancel is decision 14 below) |
| 16 | No knob sets Trim or Width on a track, submix or bus strip, although the engine, Motion and the guide have them; MIXER_PLAN says "Width is in the Menu", which has no such item | Code | [bindings.cpp:456-488](../src/melodee/shell/bindings.cpp); [MIXER_PLAN.md:229](../docs/MIXER_PLAN.md) | Add them to the Mixer's Shift row or to MENU HERE |
| 17 | On a Note On kit pad, Stage cannot set sustain or the second of decay/release, for either envelope; these values are bound only on the standalone sampler pages | Code | [bindings.cpp:125-132, 704-714, 795-808](../src/melodee/shell/bindings.cpp) | Bind them on Stage's AMP ENV and FILT ENV Shift + K (Shift + K1 and K3 are free) |

Smaller items read from the renders or code: Settings and MIDI card labels fall back to mixed case or wrap onto two lines ("CV/sync division"). On the Drums layout, the Keys cards still show ROOT and SCALE. With Chromatic, the header says "D Chromatic" while SCALE says "Dorian" ([keysdrums.png](../build/melodee-preview/keysdrums.png); [keysprogstore.png](../build/melodee-preview/keysprogstore.png)). The Record page and `render.cpp` use a literal 44100 where `dsp::model_rate` exists, which goes against the no-hard-coded-rate rule ([record_page.cpp:56, 59](../src/melodee/pages/record_page.cpp); [dsp.h:23](../core/src/melodee/engine/dsp.h)). Comments and plans are stale in several places: [HUBS_PLAN.md:6](../docs/HUBS_PLAN.md) says "Nothing built.", [chain_page.cpp:8](../src/melodee/pages/chain_page.cpp) names the old B row, [stage_map.h:135](../src/melodee/shell/stage_map.h) describes empty-track doors, and [pads_page.cpp:69](../src/melodee/pages/pads_page.cpp) says "ten" pages.

### The sampler-page disagreement, and what settles it

Two notes disagree. [sampling_and_sound_prep.md](../research_notes/Melodee%20music%20workflow%20simplification/sampling_and_sound_prep.md) Q3 says the standalone sampler pages are unreachable at runtime: Pads' Push is their only opener, and Pads is never the open page. [design_audit_sound_screens.md](../research_notes/Melodee%20music%20workflow%20simplification/design_audit_sound_screens.md) Q4 says Push on Pads opens PadMix with the 11-page map. Both describe the same code ([pads_page.cpp:69-74](../src/melodee/pages/pads_page.cpp)). They differ on whether that code can run.

For this report, a grep at HEAD found these facts:

- The only runtime `open(PageId::PadMix)` is in `pads_page.cpp:71`.
- No call opens `PageId::Pads` outside `tools.cpp`.
- SAMPLE opens Stage ([sample_mode.cpp:26-30](../src/melodee/shell/sample_mode.cpp)).
- SAMPLE held makes Pads only the source of K1-K3 and an overlay ([sample_mode.h:32-38](../src/melodee/shell/sample_mode.h)).
- An encoder tap runs `page_spec(ui.page).push`, the push of the page underneath ([shell.cpp:355-360](../src/melodee/shell/shell.cpp)).

That supports the sampling note. It is a grep, not a trace of every `open()` that takes a page variable (MENU GO, page-stack restore).

**One test settles it.** On the MPC or in the Mac host build, hold SAMPLE on a kit track, tap the encoder, and see whether the 11-page map appears. If the pages are unreachable, defect 17 is a full reachability gap, because no path sets sustain on a Note On pad. The fix in step 5 below then also removes dead code. If they are reachable, the same step removes a second navigation set. Either way, check what Purist needs (`stock_kit_cards`, [bindings.cpp:799-803](../src/melodee/shell/bindings.cpp)) before deleting anything.

One MPC session covers most of the open checks:

- the PadMix test above;
- edit, then LOAD within 3 s with Autosave on;
- browse PRESETS on an edited plug-in, then undo;
- latch Note Repeat, open Samples, press B1;
- SEQ held + SEQ RECORD while playing;
- SEQ + STOP with Sequences Off.

## Then remove second paths inside the picked designs

These changes keep every recorded pick and reuse existing code. The order puts first what protects the fixes, then the most frequent tasks, then the biggest second-path costs, then reading load.

| Order | Change | Pick it keeps or implements | Reuses | Why |
|---|---|---|---|---|
| 1 | Extend the preview audit to flag overlapping text boxes, text cut by a clip or the screen edge, strings shortened in a loop, and text in a box shorter than its size. Add a controls rule for latched Note Repeat | The 11 px, nothing-cut and hub rules | `audit_text` in [paint.h](../src/melodee/ui/paint.h); [controls_rules.h](../src/melodee/shell/controls_rules.h) | Defects 3-7 pass today's audit. The FM-1 lint already checks overlaps and ellipsised labels |
| 2 | Light the pad a placing job will fill before it acts: Shift held on the browser, Record idle, Recall. Notify when Record or Resample replaces a filled pad's settings | Pick 4 "no" to one target rule: the rules stay, only shown | The `resample_look` pulse ([pad_lights.cpp:680-686](../src/melodee/shell/pad_lights.cpp)) | T2 and T3 happen every session. This is the SP-404's blinking pad without a new screen |
| 3 | Let printed Shift + Pad 16 and Shift + Pad 8 work on an empty track | Printed keys first | [shell.cpp:859](../src/melodee/shell/shell.cpp) | T1 open from a new project: −2 presses, no MENU detour |
| 4 | Give kit Stage the other engines' roles. Merge FILTER and KIT FILT into one FILTER page (the pad's on K1-K3, the kit's on Shift + K, both curves drawn). Add the last pad's FX chain page to kit B3 | S-B "same key roles on every track" (2026-11-13); the "B3 where it goes" rule ([stage_page.cpp:7-8](../src/melodee/pages/stage_page.cpp)) | `PageId::PadFx`; `KnobCard::shift` The kit pad chain moves from four Shift + KNOB FX presses to a Stage B3 page, and kit B3 stays at five pages or fewer. Whether filters sit under B1 or B3 needs a mock of both and Kerem's pick |
| 5 | Bind every second-row value on Stage (defect 17), then point Pads' Push at Stage and keep the sampler map for Purist only | One kit page set; the mock-info-loss rule | Stage's Shift + K row (as CLOUD already uses it) | Removes a second cycle (4/3/4 vs 4/4/5) and second-value model; settle the disagreement first |
| 6 | Give the chain page the Mixer FX block's map: −/+ = effect, MUTE tap = bypass, Push = edit. Return to the opening door after the picker | Kerem's 2026-11-24 rule "if −/+ change for FX, change for everything" | [mixer_page.cpp:586-600](../src/melodee/pages/mixer_page.cpp) | Four doors, one behaviour (T10) |
| 7 | Same idea, same knob, written into `controls_rules.h`: START K1 / END K2 on the audio clip; Q on K2 on Time Correct; one K order for the strip COMP and the Compressor insert (the master stays stock); RATIO as "4:1"; CUTOFF / RESO / TYPE with one type vocabulary; PREVIEW on one key; one word each for LEVEL/VOLUME and SOURCE | Picks unchanged; the existing card anatomy | `controls_rules.h` audit | The Digitakt II's fixed positions. Removes re-learning per page |
| 8 | Merge near-duplicates: Record + Input Config as one page with two pictures (sockets while SOURCE turns, the take frame otherwise; both printed keys still land on it); Sounds uses Samples' Star/Recent rows; takeover rows only in Settings > KNOBS; Autosave moved beside Project; File sharing and Reset factory moved to SYSTEM | Printed keys first; Samples rows (9a3c247) | Existing pages and settings tables | Fewer pages and rows with the same jobs |
| 9 | Screens: notices become a glyph + 1-3 words, with ongoing state in header slots. Numbers derived from other numbers on screen are not drawn. On/off words move to soft-key LEDs. Drop text columns that restate cells or cards (Seq sheet NOW / NEXT / AFTER, Sequences follow lines, Print column → bars). Move Vary to `card_sheet`, then delete `wide_sheet` and `ui::sheet`. Add `ui::pad_grid` for the 17 grids. Amber means only "waiting". Red means only a loss. Every colour-only state also gets a shape for LCD | Readable-text and calm-screen rules; confirm2 B | `SoftKeys::toggles`, `card_sheet`, `load_colour` | The notice problem has been open since 2026-11-15. This is the largest reading cut |
| 10 | Sequencing display: while a launch waits, name both patterns (amber "P5" plus "▶P1"). Show the audio take rule and Rec Quantize on the armed chip. Label the two swings by scope without merging them | Extends pick 2B (540b76e) | `edit_pattern_chip`, header armed flag ([common.cpp:65, 117-121](../src/melodee/pages/common.cpp)) | Lets the player see which pattern is heard under Pattern end |
| 11 | Song: B3 PLACE moves the cursor to the clip's end, as duplicate already does. Document jam TAKE as the main way to arrange, chains as the Song-free order tool, and follow actions as the generative one | DAW-arrange picks 1a/2a/3a unchanged | [song_page.cpp:445-452](../src/melodee/pages/song_page.cpp) | T13 by hand drops by one action a clip |
| 12 | Project list Delete, Revert and Load use the Ask sheet instead of PRESS AGAIN | confirm2 B | [ask_sheet.cpp](../src/melodee/pages/ask_sheet.cpp) | One confirm style |

Each change was checked against the standing rules: printed keys first, hub keeps B1-B3, one-press toggles, no push-and-turn, keys not list sheets, the 11 px floor, calm screens and the no-new-page bias. The others hold too. Warp stays: step 7 renames words and does not touch Warp or Follow behaviour. No step adds auto-repeat audition. No step clamps or hides third-party plug-in settings: defect 2's fix only makes preset loads undoable. No step uses more than 16 pads.

## Decisions for Kerem: changes that touch earlier picks

| # | Decision | Options | What it touches | Evidence |
|---|---|---|---|---|
| 1 | One confirmation rule | Ask only before losses undo cannot restore (files, Looper audio, project) and act-plus-notice elsewhere; or ask for every delete, including a kit pad | The guide line "When an action deletes something, Melodee asks first" ([basics.md:182-184](../docs/guide/basics.md)); confirm2 B | Today a kit pad empties without a question while its notes ask; ClearTrack, ClearPattern, Rechop and ReplacePlugin ask although undo restores them |
| 2 | Swing | One swing (Patterns K3 sets the pattern's feel swing, Tempo keeps the project's), or two values with two names | Round-3 and 2026-11-18 audit items, never picked | [project.h:471](../core/src/melodee/model/project.h); [pattern.h:188-190](../core/src/melodee/model/pattern.h) |
| 3 | Home for the project key | Keys (SAMPLE held) only, with the key shown read-only elsewhere; or 16 Levels Scale as the home | Round 3: "the key can be set on four pages" | [bindings.cpp:1100, 1179](../src/melodee/shell/bindings.cpp) |
| 4 | One pattern name | A1-H16 (matches bank LEDs and Song) or P1-128 (matches cells and cards) | Display only; known Time Correct mismatch | [common.cpp:121](../src/melodee/pages/common.cpp); [print.cpp:110-113](../core/src/melodee/model/print.cpp) |
| 5 | Save in place with Autosave on | Project B1 SAVE and Shift + B1 SAVE AS, as with Autosave off (4 → 2 presses) | project2 A tiles; the 2026-11-11 proposal "Save on B3" was not picked | [project_page.cpp:101-104, 385-386](../src/melodee/pages/project_page.cpp) |
| 6 | Unsaved mark outside Project | A dot in the common header, or on MENU GO's Project tile | Found 2026-11-15, not picked | [common.cpp:60-95](../src/melodee/pages/common.cpp) |
| 7 | Chain gesture | A chain only while the first pad stays held, so plain taps in one SEQ hold each launch | seq-sheet2 B (56ff8af) | [seq_layer.cpp:114-124](../src/melodee/shell/seq_layer.cpp) |
| 8 | Step Edit on kits | Remember STEPS between visits (one Shift + B1 less) | Pick E-a (PLAY/STEPS on Shift + B1) | [ui_state.h:491](../src/melodee/shell/ui_state.h) |
| 9 | Browser trim knobs | START K1 / END K2 like TRIM, with JUMP moved off K1 while the trim view is up | K1 JUMP on every list | [browse_trim.h:44-53](../src/melodee/shell/browse_trim.h) |
| 10 | Fewer sheets in sampling | Save Sample auto-names like Trim Sample; LOAD KIT skips its sheet on an empty kit; TO PADS lays with the last choice on B3 | LOAD KIT was asked for (9f4fdc2); bank pick request (ec9c2a3); keys not list sheets | [context.cpp:1476-1491](../src/melodee/shell/context.cpp); [project_jobs.cpp:46-71](../src/melodee/shell/project_jobs.cpp) |
| 11 | Tiles that repeat B-row words, and MENU shortcut lines | Tiles show facts only on Project, Exit and the Looper sheet; review MENU's shortcut lines against the later calm-screen note | Round-2 picks (project2 A, Looper sheet), overhaul pick 1 (5262e8f) | [project.png](../build/melodee-preview/project.png); [menugo 2x.png](../build/melodee-preview/menugo%402x.png) |
| 12 | Knob FX names | Chain picker names, or both names | Stock parity and Purist | [effect_info.cpp:115-128](../core/src/melodee/engine/effect_info.cpp) |
| 13 | Audio paths | Looper COMMIT into an audio track's pattern; Free length for an empty audio pattern | Not proposed before; behaviour changes | [looper.md:60-65](../docs/guide/looper.md); [audio_jobs.cpp:136-155](../src/melodee/shell/audio_jobs.cpp) |
| 14 | Chop B1 | A real cancel that restores the slices on entry, instead of relabelling it BACK | Data rules: slices are written into the WAV | [kits-and-sampling.md:643-653](../docs/guide/kits-and-sampling.md) |

**Rejected ideas, not proposed again:**

- a unified target-pad rule (pick 4);
- likely-tile + MORE list sheets ("janky");
- turn-Push-turn-Push value editing;
- 64-pad, split-pad or clip-grid layouts;
- SHIFT + KNOB FX as the Mixer opener;
- automatic opt-in sequences (replaced by the toggle);
- a B2 TAP key for Manual chop;
- the first Song-timeline audio version;
- an overview strip on detail pages;
- a Shift overlay;
- the busy 2026-11-24 mixer mocks;
- "Chop starts on Auto" (Kerem kept the remembered mode).

**Proposed, not picked, and not raised again here as new:**

- the Map (an area's pages on the pads);
- "pads pick, knobs set, keys act";
- the no-job chip;
- a Chop lesson;
- browser K1 picking the target pad;
- "Save on B3";
- project templates and versions. These have no code.

## Conclusion

The comparison changes what "simplify" should mean for Melodee. Its press counts are already competitive. The things the other devices do better are invariants: one gesture shape, one knob position, one confirm rule, one visible destination. Melodee already has a tool for invariants, the controls audit in `controls_rules.h`, which fails the build on rule breaks. It only covers BACK on B1, hub rows and send order. Writing the picks above into it turns each consistency fix from a one-time cleanup into a rule that cannot drift back. That matters more for a sole developer than any single page change. The same holds for the text audit, which today misses overlaps, clipping and names shortened in a loop.

Two things are not known and would reorder the middle of the list. First, nobody knows which hidden gestures players actually miss. The opt-in usage log records "nojob" presses and page opens ([usage_log.h:17](../src/melodee/shell/usage_log.h)), but no tester log was read for this study, and one would rank steps 2-8 by use rather than by reading. Second, several built items in this area still owe an MPC check: the Sequences toggle, Launch at pattern end, per-slice reverse, multi-bank save and the tuner. Their device results should be in hand before step 10 builds on Pattern end behaviour.
