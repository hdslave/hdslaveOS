# Sound room (SAMPLE): design

Status: draft for Kerem's approval. Step 1 of the redesign build ("adapt these for our screens", Kerem 2026-12-09;
"Yes, Sound room first"). Source of the redesign: the Design canvas (slug cafe8ed5), boards Main, Key and Moved, and
`build/redesign/` (mocks, `moved_data.py`).

## 1. What and why

Today SAMPLE opens Stage. Stage keeps the track's quick pages in three cycles: B1, B2 and B3 each step through up to
five pages, the soft keys name the page with dots, and most pages hide a second row of values under Shift + K1-K3.
Finding one value takes counting presses ("B1 four times to AMP ENV, hold Shift, K2") and remembering which values
sit under Shift.

The Sound room replaces the cycles with one list of rows:

- The wheel walks the rows. A rail at the left of the picture names them, the row in hand marked.
- K1-K3 set the three values of the row in hand. Every Shift + K row becomes a row of its own ("Amp 2").
- B1-B3 are verbs of the row: jobs that are done, not values. An on/off switch is a verb with a ring (off) or a dot
  (on), toggled in one press.

Goal of the whole redesign: fewer structures to learn. This step builds it for the SAMPLE key only.

## 2. Goals, non-goals, anti-goals

Goals

- SAMPLE opens the Sound room for the track in hand: kit, keygroup, plug-in, MIDI and audio tracks.
- Every value and job Stage has today is reachable in the room. Nothing is dropped; only the B-key navigation goes.
- One press for every on/off switch that today sits on a pot as On/Off.
- Each row keeps today's values on today's pots, so the cards, ranges, undo and motion recording do not change.

Non-goals (later steps of the build order)

- The Notes room (SEQ, Roll, Step Edit, Motion), the Mix room, the Map on Push held, the new-track 4x4 pick, the
  Hold overlays, no-header frame, the National Park font, the guide pages and screenshots.
- Mod, Mod 2 and Macro rows: MOD and MACRO stay under SEQ's Motion key until the Notes room takes that cycle apart.
- Keys and Keys 2 rows: Keys stays the SAMPLE-held page until the Hold step.
- Menu HERE on Stage stays as it is until the Map step.

Anti-goals (a failure even if it works)

- A value that is no longer reachable, or is reachable only through more presses than today.
- Purist (sample-purist) changed in any way: it replicates the stock app's Sample mode, whose B keys are pages.
- A second Stage beside the first, or a Settings switch between old and new: the room replaces Stage for Melodee.
- New look work in this step (colours, fonts, header). The room is drawn in today's palette and fonts.

## 3. Constraints

- Purist sets `app_profile().stage_groups` and `stock_sample_mode` (and `stock_controls`). With either of the first
  two set, Stage keeps today's B-key cycles exactly; all of today's cycle code and the `StageGroups` tables stay.
- Basic mode (`shell/features.h stage_skip`) leaves kinds of page out; the rows of those kinds leave the rail.
- Plug-in screens drawn by the plug-in (Sample Plugin SDK) keep the size the SDK gives them; the rail never draws
  over one.
- 11 px text floor.
- Another session (step 9 refactor) has uncommitted edits in `pages/stage_page.cpp`, `pages/chop_page.cpp`,
  `pages/samples_page.cpp`, `pages/instrument_map.cpp` and `ui/chrome.*` at the time of writing. Code work starts
  only after those are committed. Commits stage named files only, through a private index.
- Checks are local: host tests (`tests/melodee.cpp`, built with the Mac's c++) and the Mac JUCE render of the page to
  PNG. No Docker run without asking. The MPC check is owed and is said so.

## 4. Approaches

A. Rows over today's pages (picked). A row is a Stage page and a half: the page's own cards, or its Shift cards. Each
   engine gets a row table in `engine/engine_info.cpp` beside its `StageGroups`. Cards come from today's
   `stage_bindings(project, ui, pattern, shift_row)` with `shift_row` set by the row's half, plus small changes where
   a switch leaves a pot (section 6). Pictures are today's. Melodee's Stage page switches on the row table; Purist's
   profile keeps the cycle path. Reuses almost all of `stage_page.cpp`, `bindings.cpp` and the tests.

B. A new Room page with its own row model, cards and pictures. Rewrites working code that has months of device
   checks behind it, and Purist would still need the old Stage. Rejected: reuse first, no rewrites.

C. Keep the cycles and add only the rail as a view. Leaves B1-B3 as page keys and Shift rows hidden: the two things
   the redesign removes. Rejected.

## 5. Controls in the Sound room

| Control | Job |
|---|---|
| SAMPLE | Opens the room on the row the track was on. Pressed in the room: the first row, as today. |
| Wheel | The next or previous row. Stops at the first and the last row. |
| K1-K3 | The row's three values. Shift + K1-K3: the same values, except on Trim (zoom, below). |
| B1-B3 | The row's verbs (section 6). Blank where the row has none. |
| Shift + B1-B3 | Where a row has second verbs. Today only a frozen track's B3 DEEP FREEZE. |
| Shift + wheel | Fine edit of the pot turned last on this row, through the row's own card (never a Shift card): on a zoomed Trim, the handle at the zoomed scale. No pot turned on this row yet: K1. It never moves rows. |
| Push | Opens the thing in hand: FX row the effect, Preset row the preset list, Panel row the plug-in's own screen. On a row with nothing to open: the fine-edit focus moves to the next card, as today. |
| Shift + Push | Back, as today. |
| Minus / Plus | As today: kit bank, synth octave; on the FX rows the effect before or after; on a plug-in's parameter rows the plug-in's page before or after. Plug-in Preset row: OPEN, see section 12. |
| SAMPLE held + B1-B3 | The row of today's B1, B2 or B3 section's first page: kit Trim, Voice, Level; keygroup Trim, Voice, FX; plug-in Preset (Panel when it shows first), Arp, FX; MIDI Device, Arp, Slot 1; audio Clip, Input, FX. The Pads and Keys pages' B1-B3 labels name those rows. |
| Printed keys | Unchanged (Shift + Chop Note On, Shift + Loop reverse, Mute, Erase on FX, and the rest). |

The row in hand is kept per track (today `stage_group` / `stage_sub`). Moving to another row clears the pot turned last,
so Shift + wheel cannot change a value of the row that was left.

## 6. Rows

Each row names today's page it comes from. "Same" means today's K1-K3 for that page; "Shift" means today's
Shift + K1-K3 cards on that page. Values keep their pots, except where an on/off switch leaves a pot for a verb: then
the values after it move one pot left. A card that is only On or Off (a `Format::Switch` parameter or a two-state binding) becomes a verb of its row
by the same rule, on every track type; plug-in parameter rows excepted (the plug-in page draws them). A row with no
cards for the track and no picture is left out. Groups are separated by a short gap in the rail.

### Kit (last pad hit)

Source

| Row | K1-K3 | B1-B3 | From |
|---|---|---|---|
| Trim | start, end, loop point (Shift + K: zoom at each, as today) | LOCK LOOP (switch), NORMALIZE, STEMS (pad with a sample) | TRIM; Shift + B1-B3 |
| Zones (instrument pad, in place of Trim) | zone, tune, level | none | TRIM as ZONES |
| Layers (not on an instrument pad) | same | LOAD, CLEAR | LAYERS; Shift + B1-B2 |
| Layers 2 | Shift: how a hit picks, layer tune, layer level | LOAD, CLEAR | LAYERS Shift |
| Tune | semitones, cents, warp | TUNE + note (pad tuner) | TUNE; Shift + B1 |
| Tune 2 | K3 # beats | TUNE + note | TUNE Shift + K3 |

Shape

| Row | K1-K3 | B1-B3 | From |
|---|---|---|---|
| Amp | attack, decay or release, velocity sensitivity | FROM END (switch) | AMP ENV |
| Amp 2 | sustain, the other of decay and release | FROM END | AMP ENV Shift (decay from leaves K2) |
| Filter | cutoff, resonance, type | none | FILTER |
| Kit filter (Full only) | kit cutoff, resonance, type | none | FILTER Shift (F4-B) |
| Filt env | attack, decay or release, depth | FROM END (switch) | FILT ENV |
| Filt env 2 | sustain, the other of decay and release | FROM END | FILT ENV Shift |
| Voice | mono or poly, mute group, offset | NOTE ON, REVERSE, LOOP (switches) | PLAY; PlayPage row 2 |
| Voice 2 | K2 pad link, K3 loop crossfade | NOTE ON, REVERSE, LOOP | PLAY Shift |
| Cloud | position, size, density | CLOUD (switch) | CLOUD |
| Cloud 2 | scan, spread | CLOUD | CLOUD Shift (on/off leaves K3) |
| Follow | how (beats, tones, tape), pitch how | FOLLOW (switch) | FOLLOW (on/off leaves K1) |

Out

| Row | K1-K3 | B1-B3 | From |
|---|---|---|---|
| Level | pad level, kit level, pan | none | MIX |
| Sends | the pad's send into the bus in hand, bus A-D, the bus's return | none | SENDS |
| Sends 2 | K2 pad output (kit, sub 1-8) | none | SENDS Shift + K2 |
| FX | the effect in hand's first row | FLATTEN (pad with a sample: the chain page's Shift + B1 job, tail asked first) | FX (the pad's chain) |
| FX 2 | the effect's second row | FLATTEN | FX Shift |
| Colour | pad colour | none | COLOUR |

NOTE ON and REVERSE also stay on their printed keys (Shift + Chop, Shift + Loop). They are verbs here too because the
ring or dot shows the pad's state on the row where its sound is shaped.

### Keygroup (its one sound)

Source: Trim or Zones, Tune. Shape: Amp, Amp 2, Filter, Filt env, Filt env 2, Voice, Arp, Arp 2, Chord.
Out: FX, FX 2. Rows as on a kit, with the keygroup's cards from today's bindings (no Layers, no Tune 2, no Voice 2,
no Kit filter: a keygroup has no Shift cards there today). Verbs only where today's job works on a keygroup: FROM
END, ARP, LATCH, CHORD and the switch rule. Trim's, Tune's and Voice's jobs check for a kit today, so those keys stay
blank on a keygroup; making them work on its sound is a follow-up.

### Plug-in track

| Row | K1-K3 | B1-B3 | From |
|---|---|---|---|
| Preset ("Plug-in" when it has no presets: its face) | the three performance knobs | PLUG-IN, LIST (dim with no presets), TRANSPORT (switch) | PRESETS; Shift + B1-B3 |
| Panel (only when the plug-in draws its own screen) | the three its screen names | PLUG-IN, LIST, TRANSPORT | PANEL |
| The plug-in's parameter rows, one rail row per row of three, named by its page ("Osc", "Osc 2") | that row | PLUG-IN, LIST, TRANSPORT | EDIT (rows on the wheel, pages on Minus / Plus) |
| Arp | mode, rate, octaves | ARP (switch), LATCH (switch) | ARP |
| Arp 2 | gate | ARP, LATCH | ARP Shift (on and hold leave K2, K3) |
| Chord | type, voicing, inversion | CHORD (switch), LATCH (switch) | CHORD; its Shift row empties, so no Chord 2 |
| FX, FX 2 | the effect in hand's rows | none | FX |

Groups: Source (Preset, Panel, parameter rows), Plays (Arp, Arp 2, Chord), Out (FX, FX 2).

Panel row: the plug-in's screen is drawn at its SDK size with no rail over it. Push enters it: the wheel, Push and
Minus / Plus then go to the plug-in as on today's PANEL, and Shift + Push comes back to the rows.

Parameter rows: drawn by `draw_plugin_page` exactly as today's EDIT (the maker's skin page, or Melodee's page of
arcs), full size, no rail and no header. Skins are a public SDK feature and cannot be narrowed. The wheel walks these
rows as it walks EDIT's rows today, and walks on into Arp after the last one.

### MIDI track

Rows: every row of three of the Edit page, in its order, named by page (Device, Program, Program 2, Slot 1, Slot 1 2,
... Slot 8 2, Express, Pads, Audio in, SysEx), then Arp, Arp 2, Chord. The Edit page holds every value of Stage's
DEVICE, PROGRAM and CC and more (Device's DELAY on K3, Program's second row with the pattern's own program, the
slots' controller numbers), so Stage's three MIDI pages are not repeated as rows. On/Off cards (AUDIO MONITOR, SYSEX
ON LOAD) become verbs by the switch rule. SysEx: B1 SEND, the Edit page's send job. B3 EDIT goes: the Edit page's
pages are rows. Groups: Device and Program rows | Slots | Express, Pads, Audio in, SysEx | Arp, Arp 2, Chord.

### Audio track

Rows: Clip, Fades, Warp, Warp 2 (K3 fine, as today's Shift + K3) | Input | FX, FX 2. Fades: K1 fade in, K2 fade out, B1 REVERSE (switch;
leaves K3).

### Kept as today

- Empty track: today's chooser (SYNTH, KIT, MIDI and the carousel), no rail. The 4x4 pick is a later step.
- Frozen track: today's frozen picture, with the rail; Shift + B3 DEEP FREEZE.
- Mix and Sends of a non-kit track stay left out (the mixer has them since step 6).
- Purist and any app profile with `stage_groups` or `stock_sample_mode`: today's Stage, B-key cycles and all.

## 7. Drawing

- Rail: the left 70 px of the picture area (mock: names at x 16, the picture from x 76). One name per row in sentence
  case, 11 px; the row in hand in the ink colour and bold with a 3 px bar in the track colour; others in the second
  colour. Up to 8 names shown around the row in hand; a small chevron at the top or bottom when more rows lie there.
  Groups: 5 px gap. Mock: `build/redesign/lib.py rail()`.
- Pictures: today's, moved right and narrowed to the space beside the rail (`px`, `pw` in `stage_page.cpp`, and the
  pictures that place themselves). A "2" row draws its page's picture. Plug-in screens: their SDK size, no rail.
- Knob cells: the row's cards. On Trim with Shift held: the zoom cards, as today.
- Soft keys: the row's verbs; a switch shows a ring when off and a dot when on (today's `SoftKeys` toggles and lit).
  No page names, no dots, no key list.
- Header: as today (pills, track tag). The no-header frame is a later step.
- Hardware B1-B3 lights: lit for a switch that is on, as other pages with switch verbs light them; the Stage section
  lights (`lights.cpp` `stage_bits`) go on Melodee's path.
- Pad lights: as today (the Sends row shows the pads' sends as the SENDS page does).

## 8. Code touched (for the plan)

- `core/src/melodee/engine/engine_info.{h,cpp}`: a row type (page kind, picture, params, half, group, name) and a
  row table per engine. `StageGroups` stays for the cycle path.
- `shell/stage_map.h`: the row in hand, rows shown (Basic, instrument pad, plug-in panel), wheel step, go-to-kind,
  group jump; the cycle functions stay for the stock path. Callers of `stage_go(ui, group, sub)` on Melodee's path
  (`sample_mode.cpp`, `menu.cpp`, `stage_jobs.cpp`, `shell.cpp`, `new_track.cpp`) go by kind.
- `shell/bindings.cpp` `stage_bindings`: half from the row; the switch moves of section 6.
- `pages/stage_page.cpp`: rail, picture area, soft keys, `soft`, `wheel`, `push`, Panel entry.
- `shell/button_jobs.cpp` (Shift lights), `shell/undo_scope.cpp` (Loop Lock and Normalize now plain B1, B2),
  `shell/lights.cpp`, `shell/sample_mode.cpp` (`sample_key` group jump), `shell/ui_state.h` (row per track).
- `tests/melodee.cpp`: today's Stage tests run under a stock profile; new room tests (section 9).
- `docs/MELODEE.md` Stage section and `CHANGELOG.md`. The guide and screenshots come in the docs step.

## 9. Checks

- Host tests: rows per engine (kit, kit on an instrument pad, kit in Basic, keygroup, plug-in with and without
  presets and panel, MIDI, audio, frozen); wheel walks and stops at the ends; each verb does today's job; each switch
  verb flips its value and shows it; Shift + wheel after a row change edits nothing; SAMPLE held + B jumps; go to a
  kind; the stock profile keeps today's cycles (today's tests unchanged under it).
- Mac JUCE render of each kit row and one row of each other track type to PNG, compared with the mocks and with
  today's page for lost information.
- MPC: owed, stated in the report.

## 10. Left to the builder

- Exact names of plug-in parameter rows and Edit page rows, from the data the panel and the Edit page have.
- The row type's fields and where the per-engine tables live, within `engine_info.cpp`.
- How the row in hand is stored (index or kind and half) so that a pad change (sample to instrument) keeps the user
  on the nearest row.
- Commit split. Suggested: row data and logic with tests; kit rows drawn and wired; the other track types; docs.

## 11. Calls made here that differ from the canvas

Kerem: check these while reading.

1. Rows keep today's pot positions and page names where the canvas renamed or re-split them: Voice and Voice 2 are
   today's PLAY (the canvas had Loop and Voice rows); Level is today's MIX with kit level on K2 (the canvas put send
   D on K3 and kit level in the Mix room); Sends keeps the bus pick (the canvas had sends A-C on K1-K3); pad output
   gets a Sends 2 row (the canvas had no place for it). Reason: nothing lost, nothing to relearn beyond the rail.
2. Trim's zoom stays on Shift + K1-K3 (the canvas: Shift + B1-B3 ZOOM S, E, L). Zoom is a view, not a value, and
   pressing then turning is a step more than turning with Shift held.
3. The kit filter is its own row, Kit filter (the canvas: B1 KIT FILTER swapping the pots).
4. Decay From stays a switch, but as a verb (FROM END) on Amp and Filt env, as the canvas has it.
5. SAMPLE held + B1-B3 keeps a quick jump to the rail's groups (the canvas leaves B1-B3 blank on holds).
6. Mod, Mod 2, Macro and Keys rows wait for the Notes room and Hold steps.
7. A plug-in's parameter rows keep today's full-size plug-in page, with no rail (the canvas drew rail, header and
   cards there; skins cannot be narrowed).
8. MIDI rows are the Edit page's rows; the canvas had CC and CC 2 beside Slot 1, which holds the same values.
9. A keygroup gets no Trim, Tune or Voice verbs in this step (their jobs work on kits only today).

## 12. Open

- Plug-in Preset row: what steps to the next or previous preset (today: the wheel, one preset a detent, loaded
  250 ms after the turning stops). Kerem's answer goes here.
