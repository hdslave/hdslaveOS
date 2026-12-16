# Navigation and controls: how a player moves around Melodee (MPC Sample)

Code and docs read at HEAD bca57ccb (main, 2026-12-09). Link paths are relative to the repo root `.`; `file:line` points at the line read. "controls.tsv" means `build/melodee-preview/controls.tsv`, the controls audit written by the last preview run (file dated 2026-12-06 14:46; 437 rows of B1-B3 / K1-K3 labels as drawn per preview). Four commits after it touch pages or bindings (bca57ccb, 199661dc, 5a009941, dc6c1076, c4e60dfb per `git log --since=2026-12-06`); none of their subjects is a soft-key or card label change, but the TSV is not proof of HEAD labels. Memory notes (`~/.claude/projects/-Users-kerem-code-personal-melodee-sample/memory/`) are design history and are marked as such. Nothing here was run on the MPC.

Panel facts used throughout: printed buttons SAMPLE, SEQ, PAD FX, KNOB FX, PAD BANK, ERASE, NOTE REPEAT, CHOP, MUTE, LOOP, 16 LEVELS, SAMPLE SELECT, TAP TEMPO, SAMPLE RECORD, SEQ RECORD, STOP, PLAY, SHIFT, − / +; three unlabelled soft keys B1-B3 above the screen; three absolute pots K1-K3 under it; an encoder (turn and push); a fader; 16 pads with printed Shift + pad jobs ([docs/guide/shortcut-tables.md:5-43](docs/guide/shortcut-tables.md)).

## 1. Page inventory and hub structure

### Takeaway
Melodee has 53 page ids (3 of them aliases) plus about 20 overlays/sheets, reached through three hubs (SAMPLE = Stage, SEQ = Patterns/Roll/Motion, PAD FX + KNOB FX = Mixer) and about 20 "tools" opened by printed keys, Shift + pads, two-button chords and holds. Hubs remember a page per track, so where a key lands depends on history; Back is Shift + encoder push over a 16-deep stack with grouped pages.

### Cited Findings

**Counts and registry**
- `PageId` has 53 entries ([src/melodee/shell/ui_state.h:22-34](src/melodee/shell/ui_state.h)). `Tracks` and `Sends` open the Mixer ([src/melodee/pages/pages.cpp:70](src/melodee/pages/pages.cpp), [src/melodee/shell/context.cpp:394](src/melodee/shell/context.cpp)); `Trim` opens Stage on a kit's TRIM ([src/melodee/shell/context.cpp:387-390](src/melodee/shell/context.cpp)); `Scenes` (Sequences) is redirected to Patterns when Settings > SEQ > Sequences is Off ([src/melodee/shell/context.cpp:375](src/melodee/shell/context.cpp)), and Off is the default ([src/melodee/shell/settings.h:126](src/melodee/shell/settings.h)).
- Each page is a `PageSpec` of draw, pad, wheel, push, soft (B1-B3) and nudge (− / +) handlers; pots go through bindings ([src/melodee/pages/page.h:8-20](src/melodee/pages/page.h)).
- Overlays drawn over any page: track move/copy, SEQ sheet, Note Repeat keys, Shift layer, Exit sheet, 16 Levels chords/sheet, colour sheet, lesson, key list, MENU, undo list, loading sheet, Ask sheet, notice, fader header, Name sheet, sampler map, place bar ([src/melodee/pages/page.h:28-50](src/melodee/pages/page.h)). The controls audit treats as "overlay" any of: Shift, an ask, MENU, Exit, sheet, map, picker, scene capture, SAMPLE/SEQ/LOOP/16 LEVELS/PAD BANK/ERASE/NOTE REPEAT held, copying, Name, loading, lesson ([src/melodee/shell/controls_rules.h:33-38](src/melodee/shell/controls_rules.h)).
- At least 26 page files define their own `push()` (grep of `src/melodee/pages/*.cpp`); the 2026-11-15 audit measured "52 pages, 18 pad jobs, Push has its own job on about 25 pages, about 60 Shift + K rows, ~330 guide control-table rows" (memory `melodee-ux-audit-2026-11-15.md:34`). Today `PadContext` has 19 values ([src/melodee/shell/pad_context.h:16-36](src/melodee/shell/pad_context.h)).

**Back stack**
- Opening a page pushes the previous one unless both are in the same group; groups: 1 Stage/Keys/Pads, 2 StepEdit/Patterns/Scenes/Roll/Motion/Mod, 3 Mixer/Rack/Bus/Master/PadFx, 4 the eleven sampler pages, 5 Punch ([src/melodee/shell/page_stack.cpp:10-34](src/melodee/shell/page_stack.cpp)). Capacity 16 ([src/melodee/shell/ui_state.h:99](src/melodee/shell/ui_state.h)). Back goes to the stack top, or Stage when empty ([src/melodee/shell/page_stack.cpp:36](src/melodee/shell/page_stack.cpp)); Back first closes a sheet/map/picker/effect page ([src/melodee/shell/context.cpp:433-439](src/melodee/shell/context.cpp)).
- Back is Shift + encoder push, except: on Song it adds a marker, on the Project list it goes up a folder, on the Mixer (tracks row, used track) it opens the Name sheet ([src/melodee/shell/shell.cpp:638-646](src/melodee/shell/shell.cpp); [src/melodee/pages/pages.h:9-10](src/melodee/pages/pages.h) calls Song "the one place Shift + Push is not Back", but the code shows two more).

**Tree: key -> page -> sub-pages / sheets** (Full mode, non-stock profile)
```
POWER short ............ Exit sheet: B1 STAY | B2 POWER OFF | B3 MPC APP              shell.cpp:495-514
Encoder held 300 ms .... MENU: B1 BACK | B2 HERE (page jobs as cards) | B3 GO (16 places) menu.h:26, menu.cpp:123-167
   GO pads: 1 Stage 2 Browser 3 Record 4 Chop 5 SEQUENCE 6 Roll 7 Step Edit 8 Motion
            9 Mixer 10 (empty) 11 Effects 12 Looper 13 Song 14 Project 15 Settings 16 LEARN (4 lessons)
                                                                                     menu.h:52-59, menu.cpp:29-77, basics.md:84-115
SHIFT + − held 400 ms .. undo list: B1 BACK | B3 UNDO n / REDO n, −/+ or wheel rows   history_list.h:17, history_jobs.cpp:42-55

SAMPLE tap ............. Stage of the selected track, on the page last used there;      sample_mode.cpp:25-30, stage_map.h:68-78
                         on Stage: B1's first page ("home")
  Kit       B1 TRIM > LAYERS > TUNE > AMP ENV
            B2 PLAY > COLOUR > FOLLOW > CLOUD
            B3 MIX > SENDS > FILTER > FILT ENV > KIT FILT                           engine_info.cpp:137-141
            Shift+B on TRIM: LOOP LOCK | NORMALIZE | STEMS sheet; on TUNE: B1 tune-to-note;
            on LAYERS: B1 LOAD (opens Samples) | B2 CLEAR                            stage_page.cpp:1275-1290
  Keygroup  B1 TRIM(ZONES) > TUNE > AMP ENV > FILTER > FILT ENV | B2 PLAY > ARP > CHORD | B3 FX
  Plug-in   B1 [PANEL] > PRESETS > EDIT | B2 ARP > CHORD | B3 FX
            Shift+B1 PLUG-INS (picker) | Shift+B2 PRESETS (list page) | Shift+B3 TRANSPORT
  MIDI      B1 DEVICE > PROGRAM > CC | B2 ARP > CHORD | B3 EDIT -> Edit page (DEVICE, PROGRAM,
            SLOTS 1-8, PADS, EXPRESS, AUDIO, SYSEX; B2 MAP)                          engine_info.cpp:67-86, 145-151
  Audio     B1 CLIP > FADES > WARP | B2 INPUT | B3 FX                                engine_info.cpp:114-119
            (MIX is skipped on every engine, SENDS on all but kits)                  features.h:59-66
  Empty     carousel Drum / Keygroup / Plugin / MIDI / Audio -> sources; B1 BACK/CANCEL;
            other buttons wait until the track is made                               new_track.h:5-16, shell.cpp:370, tracks.md:76-121
  Push      next card (kit/keygroup), Sounds (Preset), presets list (PRESETS), FX slot or picker (FX) stage_page.cpp:1337-1372
SAMPLE held ............ Pads (kit) or Keys (instrument) sheet over the page after 300 ms; pad = pick kit pad
                         silently; B1-B3 open Stage sections; K1-K3 PITCH/VOLUME/PAN or ROOT/SCALE/LAYOUT
                                                                                     sample_mode.cpp:33-78, sample_mode.h:21
  Pads page Push -> PadMix with sampler map; Keys page Push -> Edit                  pads_page.cpp:70-71, keys_page.cpp:265
SHIFT + SAMPLE ......... Input Config (again: closes)                                sample_mode.cpp:36-41
SAMPLE SELECT .......... Samples browser (kit, keygroup) / plug-in picker (plug-in) / Sounds (MIDI); again closes
                         Samples: B1 BACK(up)/CANCEL | B2 INTERNAL/CARD | B3 PREVIEW; Shift+B3 STAR;
                         K1 JUMP, K2/K3 trim view; LOAD KIT and SAVE BANK card sheets      shell.cpp:540-556, samples_page.cpp:470-560
SHIFT + SAMPLE SELECT .. Save Sample (kit) / Save Bank (on browser) / Save sound / star (Sounds) shell.cpp:541-546
SAMPLE RECORD .......... Record (kit): B1 MONITOR | B2 INPUT -> Input Config | B3 PRINT -> PRINT sheet
                         PRINT sheet (keygroup, plug-in, MIDI): B1 CANCEL | B2 ALL | B3 FREEZE
                         Stage INPUT (audio)                                         shell.cpp:557-569, record_page.cpp:136-141, print_page.cpp:152-163
SHIFT + SAMPLE RECORD .. Audio Recall                                               shell.cpp:558
CHOP ................... Chop on last pad: B1 CANCEL | B2 PREVIEW (Auto: CLEAN) | B3 TO PADS sheet;
                         Shift row EXTRACT | SPLIT | MERGE; CHOP again -> Trim       sample_mode.cpp:105-133, chop_page.cpp:407-445
SEQ tap ................ the SEQ page last open on the track (Patterns / Roll / Motion / Sequences);
                         inside the hub: home (Patterns, or Sequences when On)       seq_layer.cpp:81-113, page_stack.cpp:38-57
  Row B1 PATTERNS (SEQUENCES) | B2 ROLL | B3 MOTION > MOD > MACRO                    common.cpp:1186-1190, controls_rules.h:17
  Patterns: Shift+B1 SEQUENCE cards | Shift+B2 FOLLOW cards | Shift+B3 VARY sheet; Push launches the sequence
                                                                                     patterns_page.cpp:187-229
  Sequences (only with Sequences On): B1 -> Patterns; Shift+B2 CAPTURE; Shift+B3 FOLLOW TO ALL; Push names
                                                                                     scenes_page.cpp:159-170
  Roll: B2 again -> TRIG cards; Push -> note card sheet                              roll_page.cpp:312-327
SEQ held ............... SEQ sheet after 300 ms: pads = patterns, B1-B3 open hub pages, K1-K3 LENGTH/Q/SWING,
                         wheel tempo, STOP track off in sequence, SEQ RECORD new take, SAMPLE RECORD freeze
                                                                                     seq_layer.cpp:115-214, seq_layer.h:28
SHIFT + SEQ ............ Step Edit (again: back to the editor): B1 NOTE > LOCK > TRIG > SOUND > EUCLID |
                         B2 REST | B3 BACKSPACE; Shift+B1 PADS (PLAY/STEPS) | Shift+B2 TIE | Shift+B3 INSERT;
                         Push -> back to editor                                      seq_layer.cpp:64-71, step_edit_page.cpp:569-594
PAD FX ................. Punch page (Pad FX); SHIFT + PAD FX: Flex Beat              shell.cpp:418-430, 517-520
KNOB FX ................ Knob FX mode on (opens Knob FX page: B1 A | B2 B | B3 BYPASS) / off (back)
                                                                                     knob_fx.cpp:27-49
SHIFT + KNOB FX ........ effect chains: track (Rack) > Bus > Master > Pad chain (kit); on Mixer the channel's
                         chain; on Looper the loop's chain; chain pages B1 MIXER | - | B3 FX (next)
                                                                                     shell.cpp:521-539, mix_hub.h:18-44
PAD FX + KNOB FX ....... Mixer: B1 SENDS > FX | B2 EQ (3 groups) | B3 COMP; hold + card, hold − strips;
                         PAD BANK: submixes/buses/input/master row                   mix_hub.h:46-65, mixer_page.cpp:545-601
PAD BANK tap / held .... bank step (context dependent) / tracks on pads: B1 TRACKS (Mixer) | B2 MOVE | B3 COPY,
                         K1-K3 LEVEL / PAN / SEND A                                  pad_bank.h:6-61, shortcut-tables.md:13
LOOP + 16 LEVELS ....... Looper (Full): B1 LOOPS | B2 MIX | B3 MORE (loop sheet)     shell.cpp:432-450, controls.tsv Looper rows
LOOP held .............. loop grid on pads (any page)                                shell.cpp:460, pad_context.h:52
16 LEVELS held ......... its cards; B1 SCALE | B2 CHORDS (Chords: B2 FILE | B3 SET sheets) kits-and-sampling.md:800-822
TAP TEMPO held ......... tempo on encoder; held alone: Tempo page (B1 HALF | B2 CLICK | B3 DOUBLE) shell.cpp:786-790, tap_hold.h
SHIFT + pad ............ 1 Full Level, 2 Half Seq, 3 Double Seq, 4 Count-In, 5 Compressor, 6 Half Speed,
                         7 Double Speed, 8 Settings (8 doors; MIDI Config is one), 9 Fader, 10 Rec Quantize,
                         11 Resample / AUTO SAMPLE, 12 Song, 13 Trim Sample -> Trim, 14 Time Correct,
                         15 Warp mode, 16 Project                                    shift_pads.cpp:17-88, settings_page.cpp:3-21
  Song: B1 EXPORT (sheet: CANCEL | MIXDOWN/STEMS/MIDI FILE/LIVE SET/MPC 3 | PATTERN) | B2 MUTE | B3 PLACE/DUPLICATE;
        Shift: JAMS | MOTION | OWN PATTERN                                           song_page.cpp:505-537, song.md:160-176
  Project tiles: SAVE AS (SAVE) | OPEN | NEW; list: BACK | INTERNAL | OPEN; row -> card sheet; NEW asks CANCEL | KIT | NEW
                                                                                     project_page.cpp:376-414, ask.cpp:63-67
```

**Hub model as planned and as built**
- HUBS_PLAN (picks 2026-11-13): hubs keep B1-B3 as sections, Shift + B1-B3 are actions, holding the hub button puts its list on the pads; tools have B1-B3 as actions; a tool's opener closes it (T-a) ([docs/HUBS_PLAN.md:22-71](docs/HUBS_PLAN.md)). Steps 1-6 built; then Patterns moved into SEQ as B1, Scenes folded into Patterns, and the ARRANGE hub removed (Shift + Pad 12 = Song) ([docs/HUBS_PLAN.md:4-5](docs/HUBS_PLAN.md)). Line 6 of the same file still says "Nothing built." ([docs/HUBS_PLAN.md:6](docs/HUBS_PLAN.md)).
- The MIX hub opener became PAD FX + KNOB FX together (Kerem, after step 3) ([docs/HUBS_PLAN.md:62](docs/HUBS_PLAN.md)); the separate Tracks/Sends pages are gone into one Mixer ([src/melodee/shell/context.cpp:394](src/melodee/shell/context.cpp)).
- The preview controls audit enforces: BACK only on B1; sends cards SEND, BUS, RETURN from K1; SEQ hub row B1 SEQUENCES/PATTERNS, B2 ROLL, B3 MOTION/MOD/MACRO; MIX hub row B1 MIXER, B2 empty, B3 FX — but only on the chain pages Rack/Bus/Master/PadFx, not on the Mixer itself ([src/melodee/shell/controls_rules.h:14-46](src/melodee/shell/controls_rules.h)).
- Tools that close on their opener: Shift + Pad 5/9/12/14 (`open_tool`), Shift + Pad 8 and 16, SAMPLE SELECT, Shift + SAMPLE, Shift + SEQ, Knob FX, Tap Tempo held, SAMPLE RECORD on the PRINT sheet ([src/melodee/shell/shift_pads.cpp:21-83](src/melodee/shell/shift_pads.cpp); [src/melodee/shell/shell.cpp:552,560](src/melodee/shell/shell.cpp); [docs/guide/basics.md:45](docs/guide/basics.md)). CHOP again goes to Trim, not back ([src/melodee/shell/sample_mode.cpp:108-111](src/melodee/shell/sample_mode.cpp)); SAMPLE RECORD again on Record ends/starts a take ([src/melodee/shell/shell.cpp:567-568](src/melodee/shell/shell.cpp)); PAD FX again re-opens Punch ([src/melodee/shell/shell.cpp:519](src/melodee/shell/shell.cpp)).

### Inferences
- Three "hubs" are not alike: SAMPLE's B1-B3 change per engine (five different tables), SEQ's row is fixed, and the "MIX hub" has two key rows (Mixer: SENDS/EQ/COMP; chain pages: MIXER/–/FX). A player learns three grammars, not one.
- Because SAMPLE and SEQ land on the page last used per track, the same key press gives different screens depending on history; press counts below are therefore ranges.
- Many first-class places (Mixer, Looper, Song, Project, Settings, Step Edit) are reached only by chords, Shift + pad or Shift + key; the MENU's GO grid is the one place that lists them all.

### Gaps
- PageIds reachable only through Stage (the eleven sampler pages are drawn by Stage: [src/melodee/pages/stage_page.cpp:1387-1397](src/melodee/pages/stage_page.cpp)) were not each traced; whether any is still opened directly besides PadMix (Pads Push) was not exhaustively checked.
- UsbDevice and System are opened from Settings doors; their exact door rows were not traced.

## 2. How keys are bound, and where the same key means different things

### Takeaway
Dispatch is layered: sheets and held keys win over the page, and the page's own handlers come last. The same printed key (Push, − / +, PAD BANK, ERASE + pad, MUTE + pad) and the same soft key slot change meaning by page, track type and modal state; Knob FX on takes K1-K3 on every page and a latched Note Repeat takes B1-B3 on most pages.

### Cited Findings

**Dispatch order (buttons)** — `Shell::press`: Shift; Shift + − release (undo); Sample release; encoder release (Push acts on release, held = MENU); Ask sheet; 16 Levels FILE/SET sheet; TRACK COLOUR sheet; empty-track lock; Name sheet; MENU; undo list; SEQ press and SEQ-held keys; SAMPLE-held B1-B3; PAD BANK; MUTE; NOTE REPEAT; SAMPLE; PAD FX/KNOB FX chord; LOOP/16 LEVELS chord; ERASE; Exit sheet; then the per-button switch ([src/melodee/shell/shell.cpp:335-651](src/melodee/shell/shell.cpp)). For B1-B3 inside that switch: 16 Levels held keys, then PAD BANK-held track keys, then Note Repeat rates, then the page's `soft()` ([src/melodee/shell/shell.cpp:625-636](src/melodee/shell/shell.cpp)).
- **Note Repeat latched takes B1-B3:** `repeat_keys()` is true whenever the track's repeat is on and the page is not Song or Looper (on Stage only while the button is held) ([src/melodee/shell/note_repeat.h:21-25](src/melodee/shell/note_repeat.h)); `repeat_soft()` then sets a rate instead of the page's key ([src/melodee/shell/note_repeat.cpp:31-38](src/melodee/shell/note_repeat.cpp)). Latching sets `t.repeat` on press ([src/melodee/shell/note_repeat.cpp:14-18](src/melodee/shell/note_repeat.cpp)). By this code path, with Note Repeat latched, B1-B3 on Patterns, Roll, Mixer, Samples, Project or Settings are repeat rates (the audit's overlay rule counts only `repeat_held`, [src/melodee/shell/controls_rules.h:36](src/melodee/shell/controls_rules.h), so the audit would not flag it).
- **Pads priority:** card access, sheet/MENU, colour sheet, tracks (PAD BANK held), Name, Loop held, pattern copy, SEQ held, record keys, mute mode, SAMPLE held (kit), Looper Shift + 9-12, Shift + pad, Patterns, Sequences, resample pick, pad copy, key copy, step copy, Erase on kit, Erase on keys, page ([src/melodee/shell/pad_context.h:46-77](src/melodee/shell/pad_context.h)).
- **Pots priority:** Knob FX on owns K1-K3 on every page unless SEQ / PAD BANK / SAMPLE is held or 16 Levels SET is open ([src/melodee/shell/bindings.cpp:1114-1118](src/melodee/shell/bindings.cpp)); Shift swaps in each page's second row ([src/melodee/shell/bindings.cpp:1122-1125](src/melodee/shell/bindings.cpp)). Shift + wheel fine-edits the last pot except on Patterns, Roll, Chop, Sequences, Motion drawing and a plug-in's own page ([src/melodee/shell/shell.cpp:798-816](src/melodee/shell/shell.cpp)).

**Holds and chords** (thresholds): encoder 300 ms MENU ([src/melodee/shell/menu.h:26](src/melodee/shell/menu.h)); SAMPLE 300 ms sheet ([src/melodee/shell/sample_mode.h:21](src/melodee/shell/sample_mode.h)); SEQ 300 ms sheet ([src/melodee/shell/seq_layer.h:28](src/melodee/shell/seq_layer.h)); 16 LEVELS 300 ms ([src/melodee/shell/sample_mode.h:60](src/melodee/shell/sample_mode.h)); PAD BANK 400 ms ([src/melodee/shell/pad_bank.h:16](src/melodee/shell/pad_bank.h)); Shift + − 400 ms undo list ([src/melodee/shell/history_list.h:17](src/melodee/shell/history_list.h)); MUTE and NOTE REPEAT tap latch / hold momentary; PLAY held while playing = Fill; Shift + LOOP held 0.5 s = Looper on/off; TAP TEMPO held ([docs/guide/shortcut-tables.md:15-27](docs/guide/shortcut-tables.md)); Time Correct B2 GROOVE held + pad ([src/melodee/shell/shell.cpp:337](src/melodee/shell/shell.cpp)). Two-button chords: PAD FX + KNOB FX = Mixer, LOOP + 16 LEVELS = Looper ([src/melodee/shell/mix_hub.h:46-65](src/melodee/shell/mix_hub.h); [src/melodee/shell/shell.cpp:432-450](src/melodee/shell/shell.cpp)).

**Same key, different meanings**
- Encoder Push: next card (Stage), load file (Samples), start/stop a take (Record), launch the sequence or name/follow by cards (Patterns), name the sequence (Sequences), open the note sheet (Roll), back to the editor (Step Edit), open clip or place one (Song), EQ/COMP on-off or edit effect (Mixer), open Edit (Keys), open PadMix map (Pads), remove a target (Mod), lay slices only with TO PADS open (Chop) ([src/melodee/pages/stage_page.cpp:1337](src/melodee/pages/stage_page.cpp), [samples_page.cpp:470](src/melodee/pages/samples_page.cpp), [record_page.cpp:141](src/melodee/pages/record_page.cpp), [patterns_page.cpp:187-194](src/melodee/pages/patterns_page.cpp), [scenes_page.cpp:159](src/melodee/pages/scenes_page.cpp), [roll_page.cpp:312-318](src/melodee/pages/roll_page.cpp), [step_edit_page.cpp:569-572](src/melodee/pages/step_edit_page.cpp), [song_page.cpp:505-512](src/melodee/pages/song_page.cpp), [mixer_page.cpp:548-567](src/melodee/pages/mixer_page.cpp), [keys_page.cpp:265](src/melodee/pages/keys_page.cpp), [pads_page.cpp:70-71](src/melodee/pages/pads_page.cpp), mod_page.cpp `push` = `mod_remove`, [chop_page.cpp:407-409](src/melodee/pages/chop_page.cpp)).
- − / +: octave, bank or list by default; select track on Patterns and Sequences; markers on Song; slice on Chop; octave/bank on Step Edit; block rows on Mixer (tap) and card/strips (hold); pattern bank on PRINT; launch prev/next pattern with SEQ held; jump banks with PAD BANK held; 16 Levels octave when held; light-show style with SAMPLE held ([src/melodee/shell/shell.cpp:603-622](src/melodee/shell/shell.cpp); [patterns_page.cpp:207](src/melodee/pages/patterns_page.cpp); [scenes_page.cpp:172](src/melodee/pages/scenes_page.cpp); [song_page.cpp:540-553](src/melodee/pages/song_page.cpp); [step_edit_page.cpp:597-602](src/melodee/pages/step_edit_page.cpp); [mixer_page.cpp:583-601](src/melodee/pages/mixer_page.cpp); [print_page.cpp:165-170](src/melodee/pages/print_page.cpp); [seq_layer.cpp:172-175](src/melodee/shell/seq_layer.cpp)).
- PAD BANK tap: next kit bank; pattern bank on Sequences/Patterns/SEQ held; other punch bank on Pad FX; next 16 slices on Chop; octave up on Roll of a synth; mixer second row; all lanes on Song ([docs/guide/shortcut-tables.md:13](docs/guide/shortcut-tables.md); [src/melodee/pages/pages.h:18](src/melodee/pages/pages.h)). On the stock app PAD BANK held + pads 1-8 jumps banks; in Melodee it selects tracks ([docs/guide/coming-from-the-stock-mpc-sample.md:57](docs/guide/coming-from-the-stock-mpc-sample.md)).
- ERASE + pad: kit stopped empties the pad (twice closes the gap); kit playing erases notes as passed; synth keys erase that key's notes (asks); SEQ held/Patterns clears the pattern (asks); PAD BANK held clears the track (asks); Chop takes the slice out; Step Edit PLAY erases the pad's events (asks), STEPS clears the step; on Record it is refused ([src/melodee/shell/shell.cpp:882-886](src/melodee/shell/shell.cpp); [src/melodee/shell/seq_layer.cpp:136-140](src/melodee/shell/seq_layer.cpp); [src/melodee/pages/record_page.cpp:132](src/melodee/pages/record_page.cpp); [docs/guide/basics.md:161-179](docs/guide/basics.md); [docs/guide/sequencing.md:390-391,410](docs/guide/sequencing.md); [docs/guide/kits-and-sampling.md:455-456](docs/guide/kits-and-sampling.md)).
- MUTE + pad mutes kit pads on a kit page and tracks on other pages; submixes/buses on the mixer's second row ([docs/guide/basics.md:223-231](docs/guide/basics.md)).
- CHOP: chop last pad; on Chop back to Trim; on Roll/Step Edit split notes; on Song split clip. NOTE REPEAT: repeat; on Roll ratchet marked notes; on Song repeat clip. LOOP: loop pad; on Roll/Step Edit loop bars in view; on Song set loop range ([docs/guide/shortcut-tables.md:15-18](docs/guide/shortcut-tables.md)).
- The fader drives the page's own job (mix level, send, Knob FX A-B, compressor amount, Flex Beat mix, browser preview level) else the target learned from the last pot or picked on the Fader page ([src/melodee/shell/fader.h:3-20](src/melodee/shell/fader.h); [docs/guide/kits-and-sampling.md:169](docs/guide/kits-and-sampling.md)).

**B1-B3 rows (from controls.tsv, non-overlay rows)**
- Stage per engine: kit `TRIM | PLAY | MIX`, keygroup `TRIM | PLAY | FX`, plug-in `PRESETS/EDIT | ARP | FX`, MIDI `DEVICE | ARP | EDIT`, audio `CLIP | INPUT | FX` (labels show the current sub-page of each section).
- Same idea on different keys per engine: FILTER is kit B3 but keygroup B1; TUNE is kit B1 page 3 but keygroup B1 page 2; ARP/CHORD are B2 on keygroup/plug-in/MIDI and absent on kits; track FX is Stage B3 on keygroup/plug-in/audio and absent on kits (kit B3 is the pad's MIX/SENDS/filters) ([core/src/melodee/engine/engine_info.cpp:137-158](core/src/melodee/engine/engine_info.cpp), [src/melodee/shell/features.h:59-66](src/melodee/shell/features.h)). HUBS_PLAN option B was "same role on every track" ([docs/HUBS_PLAN.md:41-47,60](docs/HUBS_PLAN.md)).
- B1 is BACK/CANCEL on Samples, Plugins, PluginPresets, Settings, MidiConfig, System, UsbDevice, AutoSample, Stems, Print, Chop, CardAccess; B1 is an action on Compressor (SIDECHAIN), Fader (LOCK), Time Correct (APPLY), Tempo (HALF), Knob FX (A), Punch (LATCH), Record and Input Config (MONITOR), Project (SAVE AS), Song (EXPORT), Mixer (SENDS), Step Edit (NOTE card set) (controls.tsv). The plan's T-b alternative (move those to Shift + B1) was not the pick ([docs/HUBS_PLAN.md:88-90](docs/HUBS_PLAN.md)).
- Mixer row `SENDS | EQ | COMP` vs chain pages `MIXER | | FX` (controls.tsv; [src/melodee/shell/controls_rules.h:18](src/melodee/shell/controls_rules.h)).

**K1-K3 orders for one idea**
- Sends: Stage kit SENDS `SEND A | BUS | RETURN`; Mixer SENDS `SEND A | SEND B | SEND C`; PAD BANK held and Looper MIX `LEVEL | PAN | SEND A` (controls.tsv). Rule: SEND, BUS, RETURN from K1 ([src/melodee/shell/controls_rules.h:15](src/melodee/shell/controls_rules.h)).
- Root/scale set in four places: Keys K1/K2, Shift + K on a kit's Pads, Shift + K on Tempo, 16 Levels held Scale K2/K3 (controls.tsv rows keys, shiftkit, shifttempo, levelsscale; [src/melodee/shell/bindings.cpp:1100](src/melodee/shell/bindings.cpp)). Round 3 (2026-11-12) already listed "the key can be set on four pages" (memory `melodee-round2-picks.md`, round 3 section).
- Three SWING cards bind three different kinds: `Swing` (SEQ held/Patterns K3, Tempo K2), `TcSwing` (Time Correct K3), `FeelSwing` ([src/melodee/pages/common.cpp:305,474,485](src/melodee/pages/common.cpp)); noted as "three SWING cards" in memory on 2026-11-15 and 2026-11-18 with no pick.

### Inferences
- The two global modal states (Knob FX on: pots; Note Repeat latched: soft keys) cut across the hub rule "a page inside a hub keeps the hub's B1-B3 row" (memory `use-dedicated-keys.md`, "hub-keys-stay"). Note Repeat latched is the more surprising one, because the screen's own labels change and BACK on B1 stops being BACK on list pages.
- Push has no shared meaning; the 2026-11-11 "pads pick, knobs set, keys act" model (Push = one job) was proposed but not adopted (memory `use-dedicated-keys.md`, "melodee-no-push-and-turn").

### Gaps
- Note Repeat latched taking B1-B3 on Settings/Samples/Project is from code reading only; not seen in a preview or on the MPC.
- Shift + K second rows per page were not tabulated (the 2026-11-15 count was ~60).

## 3. Press counts for the standard tasks

### Takeaway
From Stage on a used kit track, most single jobs take 1-4 presses plus knob/encoder turns; the costly ones are those that cross hubs or sit behind Shift layers, list sheets or Settings rows: the kit pad's own effect chain (4 presses of Shift + KNOB FX), turning Sequences on (Settings door + row), naming exports, opening a project from a fresh empty project (Shift + Pad 16 is locked; MENU only), and step programming (Step Edit, then Shift + B1, then SAMPLE held + pad per sound).

### Cited Findings
Assumptions: Full mode; Settings defaults (Sequences Off [settings.h:126](src/melodee/shell/settings.h), Rec Quantize On [settings.h:52](src/melodee/shell/settings.h)); start on Stage of a used kit track; a chord (two buttons together, or hold + press) counts as one press; turns of K/encoder are listed separately. "P" = presses, "T" = turns.

| Task | Shortest path today | P | T | Notes and sources |
| --- | --- | --- | --- | --- |
| T1 new project | Shift+Pad 16, B3 NEW, B3 NEW (or B2 KIT for the factory kit) | 3 | 0 | [project_page.cpp:383-389](src/melodee/pages/project_page.cpp), [ask.cpp:63-67](src/melodee/shell/ask.cpp). Then track 1 is empty: carousel turn + Push (Drum) + turn + Push (source) = +2 P, 2 T ([tracks.md:78-106](docs/guide/tracks.md)). |
| T1 open project | Shift+Pad 16, B2 OPEN, turn to row, Push (card sheet), Push (Load) | 4 | 1+ | [project_page.cpp:376-387, 358-372](src/melodee/pages/project_page.cpp). From an empty track in hand Shift + pad is locked: encoder hold, B3 GO, pad 14 first (+2) ([tracks.md:115-118](docs/guide/tracks.md), [shell.cpp:370,859](src/melodee/shell/shell.cpp)). |
| T2 load sample onto pad | hit target pad, SAMPLE SELECT, (Push per folder), Push | 3 | 1+ | Push loads onto the last pad hit; Shift + pad loads onto next empty pad; K2/K3 pre-trim; with the trim view open a pad becomes the target (HEAD) ([samples_page.cpp:470-503,544-560](src/melodee/pages/samples_page.cpp); [kits-and-sampling.md:153-205](docs/guide/kits-and-sampling.md)). Close: SAMPLE SELECT again. |
| T3 record sample onto pad | SAMPLE RECORD, tap pad (arms; threshold starts), tap pad/STOP/Push to stop | 3 | 0-3 | K1 source, K2 length, K3 threshold; SAMPLE RECORD instead of stop opens TRIM ([kits-and-sampling.md:659-675](docs/guide/kits-and-sampling.md); [record_page.cpp:130-141](src/melodee/pages/record_page.cpp)). |
| T4 chop to pads | CHOP, B3 TO PADS, Push | 3 | 1-3 | K3 type, Shift + K3 amount, encoder POLY/MONO/THRU/KIT on the sheet ([kits-and-sampling.md:430-604](docs/guide/kits-and-sampling.md)). |
| T5 trim | SAMPLE (if not on Stage), SAMPLE again (home = TRIM) | 1-2 | 2 | K1 start, K2 end ([sample_mode.cpp:25-30](src/melodee/shell/sample_mode.cpp)). |
| T5 tune | from TRIM: B1 (LAYERS), B1 (TUNE) | 3 incl. SAMPLE | 1 | Basic skips LAYERS: 2 ([engine_info.cpp:138](core/src/melodee/engine/engine_info.cpp), [features.h:48-49](src/melodee/shell/features.h)). Shift + B1 on TUNE tunes to the detected note ([stage_page.cpp:1282-1285](src/melodee/pages/stage_page.cpp)). |
| T5 reverse | Shift + LOOP (any page, last pad) | 1 | 0 | Also PLAY page Shift + K2 (row 2 REVERSE) ([bindings.cpp:701-703](src/melodee/shell/bindings.cpp); [shortcut-tables.md:18](docs/guide/shortcut-tables.md)). |
| T6 step-program a drum pattern | Shift+SEQ (Step Edit), Shift+B1 (PADS -> STEPS), per sound: SAMPLE held + pad, then one pad per step | 2 + 1/sound + 1/step | 0 | e.g. kick/snare/hat x 4 steps = 2 + 3 + 12 = 17 P ([step_edit_page.cpp:576-581](src/melodee/pages/step_edit_page.cpp); [sequencing.md:395-401](docs/guide/sequencing.md); QUICKSTART.md:207-210). Bars: encoder moves the caret's bar ([sequencing.md:385](docs/guide/sequencing.md)). |
| T7 record live, quantized | SEQ RECORD (arm), PLAY, play, SEQ RECORD | 3 | 0-1 | Rec Quantize already on; Q = SEQ held + K2 ([sequencing.md:199-225](docs/guide/sequencing.md)). Count-in Shift+Pad 4; metronome Shift+TAP TEMPO. A new pattern starts Free ([sequencing.md:226-233](docs/guide/sequencing.md)). |
| T8 melodic part with plug-in | PAD BANK held + empty pad, turn to Plugin, Push, turn in picker, Push | 3 | 2+ | [tracks.md:78-96](docs/guide/tracks.md). Scale: SAMPLE held + K1/K2/K3 (1 hold, 1-3 T). Chords: 16 LEVELS held + B2 CHORDS (1), progression: 16 LEVELS held + encoder. Arp: SAMPLE, B2 (2). Record as T7. ([instrument-and-midi-tracks.md:264-293](docs/guide/instrument-and-midi-tracks.md)) |
| T9 edit notes | SEQ held + B2 (Roll) | 1 | 1+ | or SEQ (lands on last editor) then B2 (1-2 P); Step Edit: Shift+SEQ ([seq_layer.cpp:165-170](src/melodee/shell/seq_layer.cpp); [page_stack.cpp:42-57](src/melodee/shell/page_stack.cpp)). Roll note values via Push -> card sheet ([roll_page.cpp:312-318](src/melodee/pages/roll_page.cpp)). |
| T10 effect on a track | Shift+KNOB FX, Push on "+", turn, Push/B3 ADD | 3 | 1+ | [shell.cpp:521-539](src/melodee/shell/shell.cpp); controls.tsv Rack fxpick `BACK | | ADD`. Non-kit alternative: SAMPLE, B3 FX, Push (picker), ADD = 4 ([stage_page.cpp:1343-1354](src/melodee/pages/stage_page.cpp)). |
| T10 kit pad's own chain | Shift+KNOB FX x4 (Rack > Bus > Master > Pad) | 4 | 0 | [mix_hub.h:18-44](src/melodee/shell/mix_hub.h). No Stage key on kits. |
| T10 send | track: PAD BANK held + pad + K3 (send A only) or Mixer chord + K1-K3; kit pad: SAMPLE, B3, B3 (SENDS) | 1 / 3 | 1 | controls.tsv padbankheld, mixer, stagekitsends. |
| T11 levels | PAD BANK held + pad + K1 (any page) or PAD FX+KNOB FX, pad, fader | 1-2 | 1 | [tracks.md:5-21](docs/guide/tracks.md); [mixer-and-effects.md:38-89](docs/guide/mixer-and-effects.md). |
| T11 mute / solo | MUTE (latch), pad; solo: Shift + pad; unmute all Shift+MUTE | 2 | 0 | On a kit page the pads mute kit pads, not tracks ([basics.md:221-231](docs/guide/basics.md)). |
| T12 variation (copy pattern) | SEQ held + hold source pad + tap target pad; launch: SEQ held + tap target | 2 | 0 | Copy does not launch ([seq_layer.cpp:148-153](src/melodee/shell/seq_layer.cpp)). New empty pattern: SEQ held + empty pad (1). VARY: SEQ, Shift+B3, B3 DO IT (3, 1 T) ([patterns_page.cpp:209-221](src/melodee/pages/patterns_page.cpp)). |
| T12 sequences / scenes | first turn on: Shift+Pad 8, turn to SEQ door, B3/Push, turn to row, K1 | 2 | 3 | [settings_page.cpp:3-24](src/melodee/pages/settings_page.cpp); then SEQ (Sequences page) and pads launch; Shift+B2 CAPTURE ([scenes_page.cpp:161-170](src/melodee/pages/scenes_page.cpp)). Launch timing: Settings > SEQ > Launch ([coming-from-the-stock-mpc-sample.md:89-91](docs/guide/coming-from-the-stock-mpc-sample.md)). |
| T13 arrange | Shift+Pad 12, pad (lane), B3 PLACE; next clip: encoder to bar, B3 | 3 + 1/clip | 2+/clip | K2 pattern, K3 length ([song.md:5-30](docs/guide/song.md)). Alternatives: SEQ RECORD while the song plays records launches; Shift+B1 JAMS ([sequencing.md:261-262](docs/guide/sequencing.md); [song.md:115](docs/guide/song.md)). |
| T14 undo | Shift + − | 1 | 0 | Hold for the list, turn, Push ([basics.md:140-157](docs/guide/basics.md)). |
| T15 save | none (autosave 3 s after last control, not while playing) | 0 | 0 | Save As: Shift+Pad 16, B1, type, B3 (3 + typing) ([QUICKSTART.md:262-277](docs/QUICKSTART.md)). |
| T15 freeze/print | synth: SAMPLE RECORD, B3 FREEZE; kit: SAMPLE RECORD, B3 PRINT, B3 FREEZE | 2 / 3 | 0-2 | [tracks.md:123-144](docs/guide/tracks.md). |
| T15 resample / bounce pattern | Shift+Pad 11, target pad | 2 | 0 | [kits-and-sampling.md:718-724](docs/guide/kits-and-sampling.md). |
| T15 song mixdown / stems | Shift+Pad 12, B1 EXPORT, turn to MIXDOWN/STEMS, B2, type name, B3 SAVE | 4 + typing | 1+ | [song.md:160-176](docs/guide/song.md); controls.tsv songexport, mixdownname. |
| T15 sample stems (separation) | (pad on TRIM) SAMPLE, Shift+B3 STEMS, B3 SEPARATE | 3 | 0 | [kits-and-sampling.md:730-747](docs/guide/kits-and-sampling.md). |

**Jobs reachable only through a sheet, list or Settings row (no key of their own)**
- TRACK COLOUR: MENU HERE only ([src/melodee/shell/menu.h:173](src/melodee/shell/menu.h) "issue 69: only here").
- Turning Sequences on, Launch timing, Mute quantize, Capture bars, Seq + pad swap, KNOBS takeover, Fader lock alternative: Settings door rows ([src/melodee/pages/settings_page.cpp:3-24](src/melodee/pages/settings_page.cpp); [docs/guide/basics.md:233-245](docs/guide/basics.md)).
- Export type (MIXDOWN/STEMS/MIDI FILE/MPC 3/LIVE SET): encoder on the export sheet, then B2 ([docs/guide/song.md:162-169](docs/guide/song.md)).
- New track type and source: carousel (wheel + Push) ([src/melodee/shell/new_track.h:5-16](src/melodee/shell/new_track.h)).
- Opening a project, effect add, plug-in pick, progression FILE: lists + Push.
- Roll note flags (accent, slide, tie, delete...): Push -> card sheet ([src/melodee/pages/roll_page.cpp:53, 302-318](src/melodee/pages/roll_page.cpp)).

### Inferences
- Counts are lowest for "printed MPC" jobs (Chop, Record, Sample Select, Shift + pad toggles, undo) and highest where Melodee added depth: per-pad effect chain, sequences, export naming, Step Edit STEPS mode.
- The step-programming path (T6) is the most press-heavy everyday task: STEPS mode is a Shift layer on a page that is itself behind Shift + SEQ, and each sound needs a SAMPLE-held pick.
- A fresh project cannot reach Project or Settings by their printed Shift + pads until track 1 is made; the new-project start state routes the player through the MENU.

### Gaps
- Whether `ui.step_pads` (STEPS mode) persists between visits to Step Edit was not checked; if it persists, T6 drops by one after the first time.
- Turns are counted as "1+" where a list length decides the real number; no usage-log data was read (usage logs live on the card: [src/melodee/shell/usage_log.h:17](src/melodee/shell/usage_log.h)).
- Default selected export type on the export sheet was not checked.

## 4. Undo / History, Erase / Copy and Ask by page

### Takeaway
Undo is global and uniform (Shift + − / + on every page, 512 steps, a held list), but Erase and confirmations are not: an Erase tap acts on release on most pages and on press on Song (and on Motion while playing); losses are confirmed by three different styles (Ask sheet, press-twice arming, or none with undo), and which style a loss gets varies by page and track type.

### Cited Findings

**Undo / History**
- Shift + − undo, Shift + + redo on every page; a tap of Shift + − undoes on release, held 400 ms opens the list ([src/melodee/shell/shell.cpp:345-348, 601-622](src/melodee/shell/shell.cpp); [src/melodee/shell/history_list.h:17](src/melodee/shell/history_list.h)).
- Each page press is one undo step unless the page kept an edit of its own; Shift and undo/redo are not steps ([src/melodee/shell/shell.cpp:305-333](src/melodee/shell/shell.cpp)). A knob turn is one step per control; mute, solo and transport are not steps; loading or creating a project clears history; 512 steps kept ([docs/guide/basics.md:140-157](docs/guide/basics.md)).
- The list: B1 BACK, B2 nothing, B3 UNDO n / REDO n, − / + and wheel move, Push goes there; any other button closes it and does its own job ([src/melodee/shell/history_jobs.cpp:42-55](src/melodee/shell/history_jobs.cpp)). Multi-step undo stops at a step that waits or asks (a frozen track) ([src/melodee/shell/history_jobs.cpp:26-40](src/melodee/shell/history_jobs.cpp)). Pots are ignored while the MENU or list is up ([src/melodee/shell/shell.cpp:670](src/melodee/shell/shell.cpp)).
- Plug-in replace gained undo on 2026-11-18 (5902e3c, memory `melodee-ux-audit-2026-11-15.md`, 11-18 section).

**Erase tap (Erase alone)**
- Acts on release, and only if nothing else was pressed or turned while it was down ([src/melodee/shell/shell.cpp:322, 462-468](src/melodee/shell/shell.cpp)); on Song it deletes the clip on press; on Motion while playing it erases the lane in hand's points as the playhead passes, on press ([src/melodee/shell/shell.cpp:480-485](src/melodee/shell/shell.cpp)).
- Pages with an Erase-tap job: Roll, Step Edit, Patterns, Sequences, Looper, Rack/Bus/Master/PadFx, Chop, Layers, Mod, Motion, Samples, Plugins, Project list, Mixer with its FX block lit, a plug-in page that takes it; no job elsewhere (Stage, Keys, Pads, Record, Settings, ...) ([src/melodee/shell/erase_copy.h:68-80](src/melodee/shell/erase_copy.h)). Per-page targets are tabled in [docs/guide/basics.md:180-196](docs/guide/basics.md).

**Copy (Shift + ERASE)**
- Targets by context: PAD BANK held -> tracks; SEQ held -> patterns; Patterns; Sequences; Step Edit (steps or keys); Roll (keys or marked notes); Song (clip, or loop bars); Project; Mixer FX/chain effect; Chop slice; else kit pads or synth keys ([src/melodee/shell/erase_copy.h:35-64](src/melodee/shell/erase_copy.h)). Some arm a source-then-target pick, others copy at once ([src/melodee/shell/erase_copy.h:31-33](src/melodee/shell/erase_copy.h)). Shift + ERASE again or ERASE alone ends a copy ([src/melodee/shell/shell.cpp:471-479](src/melodee/shell/shell.cpp)).
- Design choices made without asking Kerem (memory `melodee-erase-copy-contextual.md`): tap on release; page focus beats kit pads for Copy on Patterns and chain pages; key/step copy replace the target; synth Erase + pad asks, kit erases while playing without asking; no copy on Looper, Sequences(at the time), Motion, Layers.

**Erase + knob / fader**
- Erase + pot resets: Knob FX card to the effect's initial; lock card's lane lock out; Step Edit SOUND card to PAD; engine param / plug-in param / pad value / browse trim end / Time Correct to defaults ([src/melodee/shell/shell.cpp:702-755](src/melodee/shell/shell.cpp)).
- Erase + pot on Motion removes that card's lane at once, one undo, "no question" ([src/melodee/shell/shell.cpp:707-718](src/melodee/shell/shell.cpp)); Erase + fader asks first ([src/melodee/shell/fader.h:9-10](src/melodee/shell/fader.h); [docs/guide/basics.md:179](docs/guide/basics.md)).

**Ask (confirmation)**
- One sheet: B1 CANCEL, B3 the verb, wheel picks CANCEL or the verb and Push presses it; Play/Stop still work; other buttons wait; NewProject also has B2 KIT ([src/melodee/shell/ask.cpp:41-80](src/melodee/shell/ask.cpp)). 19 kinds besides None, incl. EraseKeyEvents, EraseLane, ClearPattern, ClearTrack, ClearLoop, DeleteFile, NewProject, Unfreeze, ReplacePlugin, Rechop, InstallUpdate ([src/melodee/shell/ui_state.h:568](src/melodee/shell/ui_state.h)).
- Press-twice arming instead of a sheet: Project delete ("press twice", [docs/guide/basics.md:194](docs/guide/basics.md)); closing a gap of kit pads (second ERASE + pad, [docs/guide/basics.md:163-168](docs/guide/basics.md)).
- No confirmation (undo only): kit pad emptied with ERASE + pad when stopped ([src/melodee/shell/shell.cpp:885](src/melodee/shell/shell.cpp)); Song clip erase on press ([src/melodee/shell/shell.cpp:480-482](src/melodee/shell/shell.cpp)); Motion lane by Erase + pot; Roll/Step Edit note erase ([docs/guide/basics.md:184-185](docs/guide/basics.md)).
- Asked first: ERASE + SEQ RECORD (pad's notes), ERASE + synth pad, pattern clear, track clear, Looper loop, file delete ([docs/guide/basics.md:171-176,187-196](docs/guide/basics.md)); an edit of a frozen track asks Unfreeze ([docs/guide/tracks.md:163-166](docs/guide/tracks.md)).

### Inferences
- Undo is the one control that behaves the same everywhere; it already covers most erases, so the Ask sheet is mostly a second safety net and its use is not driven by a single rule (recoverable vs not). Example: a kit pad's notes erased by ERASE + SEQ RECORD ask; a kit pad itself (sample reference and settings) emptied by ERASE + pad does not.
- The release-vs-press split (Song, Motion) means the same ERASE tap feels different on Song than on Roll; both are undoable.

### Gaps
- Which erases are undoable was taken from the guide's statements and code comments, not tested.
- Whether Shift + ERASE on Motion, Looper or Layers falls through to a kit pad copy (copy_here's default branch) was not traced.

## 5. Hard-to-discover and duplicated features, and candidate simplifications

### Takeaway
The panel's printed jobs are kept, but many Melodee-only places hang off unprinted gestures (two-button chords, holds, Shift layers on soft keys, MENU-only jobs, Settings rows); the MENU (HERE + GO) and the 1.2 s key list are the built answers. Several jobs have two to four paths and several words name two different jobs (STEMS, CHORD/CHORDS, PAD FX, SEQUENCE), which raises the learning cost more than the path count does.

### Cited Findings

**Unprinted or hidden (only in shortcut tables, holds, Shift layers, MENU or Settings)**
- Mixer: PAD FX + KNOB FX together, or MENU GO 9, or PAD BANK held + B1 TRACKS ([src/melodee/shell/shell.cpp:418-422](src/melodee/shell/shell.cpp); [src/melodee/shell/menu.cpp:59](src/melodee/shell/menu.cpp); [src/melodee/shell/pad_bank.h:40-49](src/melodee/shell/pad_bank.h)). Looper: LOOP + 16 LEVELS or GO 12 ([src/melodee/shell/shell.cpp:446-450](src/melodee/shell/shell.cpp)).
- Track select: PAD BANK held + pad, unlike stock ([docs/guide/coming-from-the-stock-mpc-sample.md:57,76-78](docs/guide/coming-from-the-stock-mpc-sample.md)).
- Step Edit STEPS mode on Shift + B1 ([src/melodee/pages/step_edit_page.cpp:578](src/melodee/pages/step_edit_page.cpp)); Roll TRIG cards on B2 again ([src/melodee/pages/roll_page.cpp:325](src/melodee/pages/roll_page.cpp)); MOD/MACRO on B3 again ([src/melodee/shell/controls_rules.h:17](src/melodee/shell/controls_rules.h)).
- Scale/root: SAMPLE held + K; chords: 16 LEVELS held + B2; pattern copy: SEQ held + hold pad + tap pad; per-pattern freeze: SEQ held + SAMPLE RECORD; Recall: Shift + SEQ RECORD; Fill: PLAY held ([docs/guide/sequencing.md:152-197](docs/guide/sequencing.md); [docs/guide/instrument-and-midi-tracks.md:264-293](docs/guide/instrument-and-midi-tracks.md); [docs/guide/shortcut-tables.md:25-27](docs/guide/shortcut-tables.md)).
- Track colour: MENU HERE only ([src/melodee/shell/menu.h:173](src/melodee/shell/menu.h)).
- Sequences: off by default and turned on in Settings > SEQ ([src/melodee/shell/settings.h:126](src/melodee/shell/settings.h)); MENU GO tile 5 is labelled SEQUENCE but opens Patterns while Off ([src/melodee/shell/menu.h:54](src/melodee/shell/menu.h); [src/melodee/shell/menu.cpp:51](src/melodee/shell/menu.cpp)).
- Back is Shift + encoder push (no key; BACK appears only on B1 of sheets/list pages) ([docs/guide/basics.md:44](docs/guide/basics.md); [src/melodee/shell/controls_rules.h:14](src/melodee/shell/controls_rules.h)).
- Built discovery aids: MENU HERE cards show each job's shortcut ([src/melodee/shell/menu.h:95-176](src/melodee/shell/menu.h); [docs/guide/basics.md:71-73](docs/guide/basics.md)); a soft key of several pages names them for 1.2 s after a press ([src/melodee/pages/page.h:36,41](src/melodee/pages/page.h); [src/melodee/shell/shell.cpp:632-634](src/melodee/shell/shell.cpp)); pads chip in the header names what the pads do ([docs/guide/basics.md:24-28](docs/guide/basics.md)); four lessons ([docs/guide/basics.md:104-131](docs/guide/basics.md)); usage log with "nojob" lines ([src/melodee/shell/usage_log.h:17](src/melodee/shell/usage_log.h)).

**Duplicated paths (same job, several ways)**
- Track effect chain: Stage B3 FX (non-kit), Shift + KNOB FX, Mixer B1 again (FX block), MENU GO 11 ([src/melodee/pages/stage_page.cpp:1343-1354](src/melodee/pages/stage_page.cpp); [src/melodee/shell/shell.cpp:521-539](src/melodee/shell/shell.cpp); [docs/guide/mixer-and-effects.md:109-124](docs/guide/mixer-and-effects.md); [src/melodee/shell/menu.cpp:60](src/melodee/shell/menu.cpp)).
- Track select: PAD BANK held + pad, Mixer pads/wheel, Patterns and Sequences wheel and − / +, Song lane pads ([docs/guide/tracks.md:5-14](docs/guide/tracks.md); [src/melodee/pages/patterns_page.cpp:197-207](src/melodee/pages/patterns_page.cpp); [docs/guide/song.md:16](docs/guide/song.md)).
- Reverse, Note On, Loop of a pad: printed Shift + LOOP / Shift + CHOP / LOOP and PLAY page row-2 cards ([src/melodee/shell/bindings.cpp:701-703](src/melodee/shell/bindings.cpp)).
- Chords: 16 LEVELS Chords, Keys Prog layout, MENU HERE CHORDS ([docs/guide/instrument-and-midi-tracks.md:285-298](docs/guide/instrument-and-midi-tracks.md)).
- 16 Levels type: Shift + 16 LEVELS or K1 while held ([docs/guide/kits-and-sampling.md:774-775](docs/guide/kits-and-sampling.md)).
- Root/scale: four places; swing: three cards (see section 2).
- Song: place a clip with B3 or Push; duplicate with B3 on a clip or Shift + ERASE ([docs/guide/song.md:20, 23, 28](docs/guide/song.md)).
- Pattern clear: SEQ held + ERASE + pad, ERASE tap on Patterns, MENU HERE CLEAR PATTERN; track move/copy/clear: PAD BANK held keys or MENU HERE ([src/melodee/shell/menu.h:139-173](src/melodee/shell/menu.h)).
- Sample-to-new-file jobs: Shift + SAMPLE SELECT (Save Sample), Shift + Pad 13 (Trim Sample), Chop Shift + B1 EXTRACT, Pad chain FLATTEN PAD ([docs/guide/kits-and-sampling.md:706-728](docs/guide/kits-and-sampling.md); [src/melodee/shell/menu.h:164](src/melodee/shell/menu.h)).
- Target pad rules differ per sample-placing job: browser Push = last pad hit; browser Shift + pad = next empty; Record Push = first empty, pad tap = that pad; Audio Recall = next empty; Resample = pick a pad; TO PADS = first empty from the bank; EXTRACT = next empty; Stems = next four empty after the pad; trim view open + pad = that pad ([docs/guide/kits-and-sampling.md:175, 191, 575-578, 667, 706-724, 753](docs/guide/kits-and-sampling.md)). This was audit item 4 on 2026-11-15 and Kerem answered "no" to unifying it (memory `melodee-ux-audit-2026-11-15.md:18-20`).

**One word, two jobs**
- STEMS: sample separation (Trim Shift + B3, MENU HERE) vs Song export STEMS (per-track WAVs) ([docs/guide/kits-and-sampling.md:730-760](docs/guide/kits-and-sampling.md); [docs/guide/song.md:166-196](docs/guide/song.md)).
- CHORD (Stage B2 chord generator, K TYPE / VOICING / INVERT) vs CHORDS (16 Levels progression) (controls.tsv stagechord vs levels rows).
- PAD FX: the printed key opens the Punch page; `PageId::PadFx` is the kit pad's effect chain in the FX cycle ([src/melodee/shell/shell.cpp:517-520](src/melodee/shell/shell.cpp); [src/melodee/shell/mix_hub.h:18-21](src/melodee/shell/mix_hub.h)).
- PRINT / FREEZE: Record's B3 PRINT opens a sheet whose B3 is FREEZE; MENU HERE calls it FREEZE ([src/melodee/pages/record_page.cpp:139](src/melodee/pages/record_page.cpp); [src/melodee/shell/menu.h:128-130](src/melodee/shell/menu.h)).
- Stage kit B3 "MIX" (the pad's volume/pan) vs the Mixer (controls.tsv stagekitmix).

**Docs out of step with code**
- QUICKSTART step 6 says SEQ opens Sequences and B1 SEQUENCES ([docs/QUICKSTART.md:171-173](docs/QUICKSTART.md)); with the default (Sequences Off) SEQ opens Patterns ([src/melodee/shell/settings.h:126](src/melodee/shell/settings.h); [docs/guide/shortcut-tables.md:10](docs/guide/shortcut-tables.md)).
- [docs/HUBS_PLAN.md:6](docs/HUBS_PLAN.md) says "Nothing built." under status lines that list six built steps.
- [src/melodee/shell/stage_map.h:135](src/melodee/shell/stage_map.h) describes empty-track doors on K1-K3 (synth/kit/MIDI); the empty track is now a five-type carousel ([src/melodee/shell/new_track.h:5-16](src/melodee/shell/new_track.h)) (code comment only).

**Design history relevant to these points (memory, status as recorded)**
- Built: hubs plan steps 1-6 then Patterns-in-SEQ (87c0cf8) and ARRANGE removed; MENU HERE/GO (5262e8f); lessons (eb7983f); Basic/Full (5d47673, Full default 6093208); pads chip (e0c4330); PAD BANK held cards (9693ff2); contextual Erase/Copy (75803d2); undo list (9cf3792); controls audit (4f7fa76); Sequences toggle default Off (99ccaab9); Rec Quantize as one-press toggle (e869ecb) (memory `melodee-ux-audit-2026-11-15.md`, `use-dedicated-keys.md`, `melodee-seq-hold-flow.md`, `melodee-optin-sequences.md`).
- Proposed, not picked or not built: "no-job" chip and a Chop lesson (2026-11-18, not picked); the Map (Push puts an area's pages on the pads) and "pads pick, knobs set, keys act" (2026-11-11); project templates, project versions, web Project/Panel tabs (2026-11-19 roadmap); hold pad + K1-K3 = pad values (2026-11-15, clash noted). No code for templates was found (grep for `Melodee/Templates` / `TEMPLATE` in `src/melodee`: none).
- Rejected: 64-pad / split-pad sequencing layouts ("design for the 16 pads only"); likely-tile + MORE list sheets ("janky"); turn-Push-turn-Push value editing; a unified sample-placing pad rule (pick 4 "no"); SHIFT + KNOB FX as MIX opener (FX Select must not break); automatic opt-in sequences (replaced by the toggle) (memory `melodee-seq-hold-flow.md`, `use-dedicated-keys.md`, `melodee-ux-audit-2026-11-15.md`, `melodee-optin-sequences.md`).
- Standing rules to respect: printed keys first, hub keeps B1-B3, one-press printed toggles, no push-and-turn (wheel walking tiles + Push is fine on choice screens), keys not list sheets, 11 px text floor, one job per page (memory `use-dedicated-keys.md`, `melodee-readable-text.md`).

### Inferences
Candidate simplifications within the standing rules (each is an inference from the findings above; prior status noted):
1. **Keep the hub row under Note Repeat.** Limit `repeat_keys()` to pages whose pads play notes (Stage, Pads/Keys, Roll, Step Edit PLAY), or to while NOTE REPEAT is held, so B1-B3 keep hub sections and BACK on list pages. Fits "hub keeps B1-B3". Not found in memory.
2. **Same Stage role per key on every engine.** Give kits the same B3 end (track FX) as keygroup/plug-in/audio and put filters/ARP in matching places (HUBS_PLAN S-B "same role on every track" was the pick; the kit table still differs). Reuses `stage_groups` tables; no new page.
3. **One confirmation rule.** Ask only for losses undo cannot bring back (files, project, plug-in state without blob) and rely on undo + a notice elsewhere; or the reverse, but one rule for kit pad, Song clip, Motion lane, Project delete and close-gap. Status: the current mix was chosen without asking (erase/copy memory), so open to change.
4. **Unlock Project/Settings Shift + pads on an empty track** (printed keys first) instead of routing through MENU GO ([src/melodee/shell/shell.cpp:859](src/melodee/shell/shell.cpp)). Not found in memory.
5. **One home each for root/scale and swing.** Root/scale on SAMPLE held (Keys) and 16 LEVELS held only; one SWING card name per value or distinct names for the three kinds. Round 3 and 2026-11-18 flagged both; no pick recorded.
6. **Kit pad chain one press away.** A key in the FX cycle that starts on the pad chain when the page is a kit pad page, or a Stage B3 entry for it, instead of four Shift + KNOB FX presses.
7. **Fewer words for two jobs.** Rename one of each pair: STEMS (separation) vs STEMS (export), CHORD vs CHORDS, PAD FX page vs pad chain, PRINT vs FREEZE; MENU GO 5 label follows the Sequences setting.
8. **Fix the docs drift** (QUICKSTART step 6, HUBS_PLAN line 6) so the first-run guide matches SEQ's default.
9. **Step programming nearer the surface.** STEPS mode could be the remembered default for kit tracks in Step Edit (one Shift + B1 less per visit) — check against the 2026-11-13 E-a pick (PLAY/STEPS on Shift + B1) before proposing.
Not recommended (already rejected): unified target-pad rule, list sheets with MORE, splitting the 16 pads, moving the mixer opener to Shift + KNOB FX.

Cross-cutting friction for the other researchers: the many sample-to-pad/sample-to-file render jobs with different target rules (sound prep); Sequences vs Patterns model and its default (sequencing); four effect-chain entry points and two send card orders (mixing); export naming and STEMS collision (files).

### Gaps
- No device or usage-log evidence of which hidden gestures players actually miss; the usage log exists but its card files were not read.
- Kerem's round 2/3 per-screen picks live in artifact databases (memory `melodee-round2-picks.md`) and were not read; some friction above may already have a recorded pick there.
- The effect of Basic mode on each count (pages skipped, GO tiles hidden) was only partly traced ([src/melodee/shell/features.h:40-66](src/melodee/shell/features.h)).
