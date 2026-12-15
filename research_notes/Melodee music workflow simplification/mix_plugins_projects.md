# Mixing, effects, plug-ins and project/file workflow in Melodee (HEAD bca57ccb, 2026-12-09)

Scope: mixer, sends and outputs, Knob FX, Compressor, Fader, effect chains, plug-ins, print/flatten/freeze/stems/export, projects and saving, card access, Settings, MIDI/sync, the melodee.local web page. Read-only study of code and docs. Paths are relative to the repo root `` unless they start with `memory/` (= `local-memory/`). "Not found" means a search of the named files found nothing; nothing here was run on an MPC.

## Q0. What exists today: the functional map of mixing and finishing (objective)

### Takeaway
Mixing is split over about a dozen pages and modes. These are reached by one printed chord (PAD FX + KNOB FX opens the mixer), by printed Shift jobs (Shift + Knob FX for chains, Shift + Pad 5 Compressor, Shift + Pad 9 Fader, Shift + Pad 8 Settings, Shift + Pad 12 Song, Shift + Pad 16 Project), by held keys and by Stage pages. The one-channel mixer (approved and built 2026-11-24) is the hub. Effect chains, pad sends, Knob FX, Pad FX, the master Compressor and plug-in pages each keep their own page and their own control map.

### Cited Findings
**Signal flow and channels**
- Track: chain (6 slots), then strip (trim, 9-band EQ, compressor, width), then level/pan. Output goes to the master or one of 8 submixes, with sends to buses A-D. A submix is a channel like a track. Each bus has a chain, a strip and a return level. The master has a strip, a chain (6 slots), the master Compressor and MAIN VOLUME. A kit pad can have its own 4-slot chain and its own sends — [docs/guide/mixer-and-effects.md:7-18](docs/guide/mixer-and-effects.md)
- The strip comes after the chain, so a frozen track keeps EQ/COMP live (decision 1). A submix plays to the master only (decision 2) — [docs/MIXER_PLAN.md:417-433](docs/MIXER_PLAN.md)

**Mixer page** ([src/melodee/pages/mixer_page.cpp](src/melodee/pages/mixer_page.cpp))
- Opened by PAD FX + KNOB FX pressed together in either order. Alone, each key does its own job only when it is released — [src/melodee/shell/mix_hub.h:46-65](src/melodee/shell/mix_hub.h); [src/melodee/shell/shell.cpp:418-431](src/melodee/shell/shell.cpp). It is also MENU GO pad 9 — [src/melodee/shell/menu.h:56](src/melodee/shell/menu.h)
- The mixer opens on the "strips" view. Hold + for the card view and hold − for the strips again. The block (SENDS/EQ/COMP/FX) is drawn only in the card view: `if (f <= 0) { strips_view(p, s); return; }` — [src/melodee/pages/mixer_page.cpp:3-12, 515](src/melodee/pages/mixer_page.cpp)
- Pads select a channel without sound. The wheel picks the next channel. Push turns EQ or COMP on or off; on FX it opens the lit effect's page, and on + it opens the picker. Shift + Push names the track — [src/melodee/pages/mixer_page.cpp:527-569](src/melodee/pages/mixer_page.cpp)
- B1 SENDS, B1 again FX, B2 EQ (again: the next 3 bands), B3 COMP. In Basic only send A — [src/melodee/pages/mixer_page.cpp:571-582](src/melodee/pages/mixer_page.cpp); [src/melodee/shell/bindings.cpp:454](src/melodee/shell/bindings.cpp)
- K maps: SENDS K1-K3 = A/B/C, Shift = pan/output/D. EQ = the 3 bands of the group in hand. COMP K1 amount, K2 ratio, K3 speed, Shift = key/mix/gain. INPUT K1 trim, K2 monitor, K3 record. Master COMP K1 attack, K2 release, K3 amount, Shift+K3 In Boost — [src/melodee/shell/bindings.cpp:456-488](src/melodee/shell/bindings.cpp)
- PAD BANK toggles the second row: submixes on pads 1-8, buses 9-12, input 15, master 16 — [docs/guide/mixer-and-effects.md:157-171](docs/guide/mixer-and-effects.md)
- No knob found for strip Trim or Width on a track, submix or bus. Mixer bindings bind Trim only on the input; the master's fader is its trim — [src/melodee/shell/bindings.cpp:456-488](src/melodee/shell/bindings.cpp); [src/melodee/shell/fader_job.cpp:178](src/melodee/shell/fader_job.cpp). MIXER_PLAN says "Width is in the Menu" ([docs/MIXER_PLAN.md:229](docs/MIXER_PLAN.md)), but no Width item exists in [src/melodee/shell/menu.h:123-181](src/melodee/shell/menu.h). The 2026-11-24 memory lists "Left: Width + track trim card" — [memory/melodee-mixer-focus.md](memory/melodee-mixer-focus.md)

**Effect chains** ([src/melodee/pages/chain_page.cpp](src/melodee/pages/chain_page.cpp))
- One page shape (PageIds Rack, Bus, Master, PadFx). The wheel selects a slot. Push on an effect opens its sheet (change, presets, bypass, transport, move, remove), with Bypass lit. Push on + opens the picker (6 families, 41 effects, plus a Plug-ins family). −/+ select the parameter row. Shift + B3 opens the sheet. ERASE tap removes the effect; Shift + ERASE copies it (but not a plug-in) — [src/melodee/pages/chain_page.cpp:230-352, 356-395](src/melodee/pages/chain_page.cpp); [docs/guide/mixer-and-effects.md:298-323](docs/guide/mixer-and-effects.md)
- Chain page keys: B1 MIXER, B2 none, B3 FX steps Rack → Bus → Master → PadFx (PadFx on kits only). A submix chain only has B1 back to the mixer — [src/melodee/shell/mix_hub.h:18-44](src/melodee/shell/mix_hub.h); [src/melodee/pages/chain_page.cpp:315-324](src/melodee/pages/chain_page.cpp)
- A pad chain takes no plug-ins (`families()` drops one family on PadFx) — [src/melodee/pages/chain_page.cpp:50](src/melodee/pages/chain_page.cpp)
- The chain_page.cpp header still says "B1-B3 are the MIX hub's TRACKS, SENDS, FX", but the code gives B1 MIXER, B2 none — stale comment — [src/melodee/pages/chain_page.cpp:8](src/melodee/pages/chain_page.cpp) vs [src/melodee/shell/mix_hub.h:36-44](src/melodee/shell/mix_hub.h)

**Pad sends and pad outputs (kit only)**
- Kit Stage B3 cycles MIX → SENDS → FILTER → FILT ENV → KIT FILT. On SENDS: hit a pad, K1 its send to the bus shown, K2 the bus A-D, K3 the bus return; Shift + K2 OUTPUT (KIT / SUB 1-8) — [core/src/melodee/engine/engine_info.cpp:137-141](core/src/melodee/engine/engine_info.cpp); [docs/guide/kits-and-sampling.md:85-93](docs/guide/kits-and-sampling.md); [docs/guide/mixer-and-effects.md:261-278](docs/guide/mixer-and-effects.md)
- Stage MIX and SENDS are skipped on non-kit tracks. Track level, pan and sends live only on the mixer — [docs/MIXER_PLAN.md:241-246](docs/MIXER_PLAN.md); [docs/guide/instrument-and-midi-tracks.md:46](docs/guide/instrument-and-midi-tracks.md)
- A kit with pads routed to a submix cannot be frozen — [docs/guide/mixer-and-effects.md:277-278](docs/guide/mixer-and-effects.md)

**Knob FX** — KNOB FX toggles a mode. While it is on, K1-K3 belong to one global effect on every page, except the Name sheet, held keys and a plug-in's full page. Turning the mode on opens the Knob FX page. The wheel or −/+ walks a flat list of 43 entries (MPC's 28 first, then Melodee's 15); Push loads. B1/B2 = A/B settings, and the fader morphs A→B. B3 bypass. Pads pick the kit pads or tracks it applies to; Shift + B2 selects all — [src/melodee/shell/knob_fx.cpp:1-48](src/melodee/shell/knob_fx.cpp); [src/melodee/pages/knob_fx_page.cpp:77-96](src/melodee/pages/knob_fx_page.cpp); [src/melodee/shell/bindings.cpp:644-652, 1111-1118](src/melodee/shell/bindings.cpp); [core/src/melodee/engine/effect_info.cpp:115-128](core/src/melodee/engine/effect_info.cpp). While Knob FX owns the pots, its cards are drawn white and the header names its effect — [src/melodee/pages/common.cpp:183, 1081-1084](src/melodee/pages/common.cpp). Rec Input FX (Input Config B2) puts the Knob FX effect on the input — [src/melodee/shell/knob_fx.cpp:7-8](src/melodee/shell/knob_fx.cpp); [src/melodee/pages/input_config_page.cpp:3-9](src/melodee/pages/input_config_page.cpp)

**Pad FX / Flex Beat** — PAD FX: 47 punches in 3 banks. B1 LATCH. B2 target MASTER or TRACK. B3 KEEP records the last pass into the pattern. Shift + B3 quantize. Shift + PAD FX opens Flex Beat (15 time effects on the master) — [docs/guide/mixer-and-effects.md:365-398](docs/guide/mixer-and-effects.md); [src/melodee/pages/punch_page.cpp:9, 71](src/melodee/pages/punch_page.cpp)

**Compressor (master)** — Shift + Pad 5. K1 attack, K2 release, K3 amount, Shift + K3 In Boost. B1 SIDECHAIN (pads pick the key track; Push for one kit pad), B2 COLOR, B3 bypass. It is also the mixer master's B3 — [src/melodee/pages/compressor_page.cpp:3-12, 138-178](src/melodee/pages/compressor_page.cpp)

**Fader** — follows the last knob turned. On the mixer it is always the selected channel's level. Fader page (Shift + Pad 9): B1 LOCK (the last pad's volume on every page but the mixer; also a Settings KNOBS row), B2 PIN, B3 FADER on/off. The wheel walks fixed targets (Pad Volume … Kit Volume, Mod Wheel, Pitch Bend, Track Level, Pan, Sends A-D) — [src/melodee/pages/fader_page.cpp:3-15, 124-130](src/melodee/pages/fader_page.cpp); [core/src/melodee/model/fader.h:21, 41](core/src/melodee/model/fader.h). "Kit Volume" is the sampler's Level parameter, separate from the mixer's Track Level — [src/melodee/shell/fader_job.cpp:47, 63-66](src/melodee/shell/fader_job.cpp)

**Plug-ins**
- New instrument: select an empty track, turn the encoder to Plugin, Push, then the picker (opens on Melodee/Plugins, then where it was left). Stage opens on EDIT, or PANEL once a plug-in that draws its own screen is open — [docs/guide/plug-ins.md:85-115](docs/guide/plug-ins.md); [src/melodee/shell/plugin_jobs.cpp:83-92, 168-174](src/melodee/shell/plugin_jobs.cpp)
- Stage on a plug-in track: B1 PANEL / PRESETS / EDIT, B2 ARP / CHORD, B3 FX. Shift on the B1 pages: B1 PLUG-INS (picker), B2 PRESETS (list), B3 TRANSPORT. On PRESETS, K1-K3 are host macros FILTER/ECHO/SPACE — [docs/guide/instrument-and-midi-tracks.md:5-37](docs/guide/instrument-and-midi-tracks.md); [src/melodee/pages/stage_page.cpp:1066-1071, 1295-1297](src/melodee/pages/stage_page.cpp)
- Swap: SAMPLE SELECT or Shift + B1 opens the picker. Picking another plug-in over one in use asks "Replace X?" ("Its sound and settings go. Undo brings them back.") and pushes one undo step with the old plug-in state — [src/melodee/shell/plugin_jobs.cpp:113-147](src/melodee/shell/plugin_jobs.cpp); [src/melodee/shell/ask.cpp:138, 170](src/melodee/shell/ask.cpp)
- Presets: turning on PRESETS loads when the turn stops. Push or Shift + B2 opens the full list (folders, cache) — [docs/guide/plug-ins.md:157-180](docs/guide/plug-ins.md). Program change in (Off/Sequence/Plug-in), Send program change and Remote preset CC are on MIDI Config — [docs/guide/midi-and-sync.md:184-287](docs/guide/midi-and-sync.md)
- Plug-in effect: the chain picker's Plug-ins family opens the plug-in picker. Its slot sheet adds PRESETS and TRANSPORT. Knob FX and pad chains take no plug-ins — [docs/guide/plug-ins.md:194-210](docs/guide/plug-ins.md)
- A rebuilt plug-in file on the card reloads by itself ("Reloaded") — [docs/guide/plug-ins.md:77-83](docs/guide/plug-ins.md)

**Print / freeze / flatten / stems / export**
- PRINT sheet: SAMPLE RECORD on a plug-in, keygroup or MIDI track. On a kit: SAMPLE RECORD → B3 PRINT. Pads pick patterns, K1 TAP Post/Pre FX, K2 TAIL, B3 FREEZE, Shift + B3 DEEP FREEZE, Shift + B1 UNFREEZE. MIDI tracks: "Later" — [src/melodee/pages/print_page.cpp:3-16](src/melodee/pages/print_page.cpp); [src/melodee/pages/record_page.cpp:43](src/melodee/pages/record_page.cpp); [docs/guide/tracks.md:123-175](docs/guide/tracks.md)
- Flatten a kit pad: Shift + B1 on the pad chain page (PadFx) — [src/melodee/pages/chain_page.cpp:304-307](src/melodee/pages/chain_page.cpp)
- Song EXPORT: Shift + Pad 12 → B1 EXPORT → the wheel picks one of 7 kinds (MIXDOWN 32f/24/16, STEMS, MIDI FILE, MPC 3, LIVE SET) → B2 → Name sheet. Mixdown and Stems refuse an empty song ("Mixdown: the song is empty") — [src/melodee/shell/ui_state.h:67-69](src/melodee/shell/ui_state.h); [src/melodee/shell/song_export.cpp:59-66](src/melodee/shell/song_export.cpp); [src/melodee/pages/song_page.cpp:251-270, 489, 515, 530](src/melodee/pages/song_page.cpp). MPC 3 and Live export of plug-in tracks need a saved project ("save first, prints go beside the project") — [src/melodee/shell/song_export.cpp:78-79](src/melodee/shell/song_export.cpp)
- "STEMS" is also a sample's source separation (TRIM Shift + B3, 4 tiles DRUMS/BASS/MUSIC/VOCALS) — [src/melodee/pages/stems_page.cpp:3-12](src/melodee/pages/stems_page.cpp)

**Projects** — Project page (Shift + Pad 16): B1 SAVE AS (SAVE with Autosave off), B2 OPEN, B3 NEW. The list's sheet has Save, Save as new, Rename, Duplicate, Move to folder, New folder here, Open at start, Delete for the open project; Load and Load kit for another. K1 JUMP, K2 sort, B2 drive (card / INTERNAL) — [src/melodee/pages/project_page.cpp:3-23, 94-116, 266-298, 383-415](src/melodee/pages/project_page.cpp)

**Card and computer access** — SD card access is row 0 of the project list, and every mode but pads/Play/Stop waits while it is on — [src/melodee/pages/project_page.cpp:64, 128-134](src/melodee/pages/project_page.cpp); [src/melodee/pages/card_access_page.cpp:3-8](src/melodee/pages/card_access_page.cpp); [src/melodee/shell/bindings.cpp:1112-1113](src/melodee/shell/bindings.cpp). File sharing (SMB) is on by default and needs firmware 1.3.0.12 — [docs/guide/projects-and-files.md:197-220](docs/guide/projects-and-files.md). Web page routes: /status, /plugins, /mirror, /update, /plugin, /plugin/delete, /list, /file, /upload, /mkdir, /delete. It has no project, mix or export functions — [src/melodee/web/web_app.cpp:113-126](src/melodee/web/web_app.cpp); [docs/guide/projects-and-files.md:248-268](docs/guide/projects-and-files.md)

### Inferences
- The mixer is the documented hub. The kit pad chain is the one mix destination the mixer cannot show: the FX block shows the track chain only ([src/melodee/shell/context.cpp:1687-1701](src/melodee/shell/context.cpp)).
- Track Trim and Width exist in the engine, in Motion lanes and in the guide's signal flow, but a player cannot set them by hand.

### Gaps
- Hold times for + and − (card/strips) and how they feel on hardware: memory says 400 ms ([memory/melodee-mixer-focus.md](memory/melodee-mixer-focus.md)), not checked in code.
- Whether pressing PAD FX + KNOB FX again closes the mixer: MIXER_PLAN says "Again: closes it" ([docs/MIXER_PLAN.md:203](docs/MIXER_PLAN.md)), but the chord calls `context_.open(PageId::Mixer)` with no toggle found ([src/melodee/shell/shell.cpp:422](src/melodee/shell/shell.cpp); [src/melodee/shell/context.cpp:373-398](src/melodee/shell/context.cpp)). Not confirmed either way.

## Q1. Press sequences today for T1, T10, T11, T14, T15

### Takeaway
New/open, mute/solo and undo are short (1-4 presses). Adding an effect costs 4-8 presses plus turns and depends on where you start. A kit pad's own effect needs four Shift + Knob FX presses. A song mixdown or stems needs 5 presses plus turns and a non-empty song. With Autosave on there is no single "save now" key: the explicit save is 4 presses deep in the project list.

### Cited Findings
Counts: a chord (two keys together) counts as 1 press. "turn" = encoder turns, number depends on list position. Default settings (Full, Autosave On).

**T1 New project**
- SHIFT + Pad 16 → B3 NEW → ask sheet: B3 NEW (no tracks, track types open on track 1) or B2 KIT (factory kit on track 1), B1 cancel = **3 presses**. Then for NEW: turn + Push to make track 1 (+ turn + Push for Drum/MIDI sources) — [src/melodee/pages/project_page.cpp:383-388](src/melodee/pages/project_page.cpp); [src/melodee/pages/ask_sheet.cpp:110-119](src/melodee/pages/ask_sheet.cpp); [src/melodee/shell/project_jobs.cpp:30-44](src/melodee/shell/project_jobs.cpp); [docs/guide/tracks.md:76-121](docs/guide/tracks.md)
- The ask detail tells the player whether changes are saved first or lost — [src/melodee/shell/ask.cpp:176-177](src/melodee/shell/ask.cpp). NEW saves a dirty project that has a file, unless Autosave is off — [src/melodee/shell/project_jobs.cpp:31](src/melodee/shell/project_jobs.cpp)
- Other ways in: MENU (hold encoder) → GO pad 14 → B3 → B3 = 4 — [src/melodee/shell/menu.cpp:63-66](src/melodee/shell/menu.cpp)

**T1 Open project**
- SHIFT + Pad 16 → B2 OPEN → turn to the project (the list opens on the open project the first time, then where it was left; folders: Push/B3 in, B1 out) → Push (sheet, LOAD lit) → Push = **4 presses + turns** — [docs/guide/projects-and-files.md:57-80](docs/guide/projects-and-files.md); [src/melodee/pages/project_page.cpp:266-308](src/melodee/pages/project_page.cpp)
- With Autosave off and changes, LOAD needs a second Push ("PRESS AGAIN") — [src/melodee/pages/project_page.cpp:270-273, 233-235](src/melodee/pages/project_page.cpp). A stock .xpj with missing samples asks "N samples not found" — [src/melodee/shell/lights.cpp:266-268](src/melodee/shell/lights.cpp)
- Loading clears the undo history — [src/melodee/shell/context.cpp:219](src/melodee/shell/context.cpp)

**T10 Add an effect to a track's chain** (four entry points to the same chain)
- (a) Mixer: PAD FX + KNOB FX → pad (track) → B1 (SENDS) → B1 again (FX; skipped if the FX block was left lit, since "the block you pick stays") → [hold + to see the card; the block is not drawn on strips] → −/+ to the + (one per effect already there) → Push (picker: families) → turn → Push (family) → turn → Push (effect added, back to the mixer) = **≈7-8 presses + turns** — [src/melodee/pages/mixer_page.cpp:548-600, 515](src/melodee/pages/mixer_page.cpp); [src/melodee/pages/chain_page.cpp:211-228](src/melodee/pages/chain_page.cpp); [src/melodee/shell/context.cpp:1687-1707](src/melodee/shell/context.cpp)
- (b) SHIFT + KNOB FX (opens the selected track's chain from any page) → turn to + → Push → turn → Push → turn → Push = **4 presses + turns**. The player stays on the chain page afterwards; `picker_done()` returns only to the mixer — [src/melodee/shell/shell.cpp:521-538](src/melodee/shell/shell.cpp); [src/melodee/shell/context.cpp:1703-1707](src/melodee/shell/context.cpp)
- (c) Plug-in or keygroup track Stage: SAMPLE → B3 (FX) → Push steps to the next slot until + → Push on + opens the chain page's picker → family → effect. You land on the chain page, not back on Stage — [src/melodee/pages/stage_page.cpp:1343-1353](src/melodee/pages/stage_page.cpp); [core/src/melodee/engine/engine_info.cpp:150-156](core/src/melodee/engine/engine_info.cpp)
- (d) MENU GO pad 11 EFFECTS opens the track chain (Rack) — [src/melodee/shell/menu.h:57](src/melodee/shell/menu.h)
- Plug-in effect: the same path ends in the Plug-ins family → plug-in picker → turn → Push. Over a plug-in already in that slot: "Replace X?" → B3 — [src/melodee/pages/chain_page.cpp:211-217](src/melodee/pages/chain_page.cpp); [src/melodee/shell/plugin_jobs.cpp:113-121](src/melodee/shell/plugin_jobs.cpp)

**T10 Add an effect to a kit pad (own chain, 4 slots)**
- SHIFT + KNOB FX ×4 (Rack → Bus → Master → PadFx), or SHIFT + KNOB FX then B3 ×3 → hit the pad → turn to + → Push → family → effect = **≈8 presses + turns**. Kit Stage has no FX page (kit B3 = MIX/SENDS/FILTER/FILT ENV/KIT FILT) — [src/melodee/shell/mix_hub.h:18-21, 37-44](src/melodee/shell/mix_hub.h); [src/melodee/shell/shell.cpp:530-537](src/melodee/shell/shell.cpp); [core/src/melodee/engine/engine_info.cpp:137-141](core/src/melodee/engine/engine_info.cpp)

**T10 Add a send**
- Track send: mixer (chord) → pad → B1 SENDS → K1/K2/K3 (A/B/C) or Shift + K3 (D) = 3 presses + turn. Or PAD BANK held + pad + K3 = send A only, from any page = 1 chord + turn — [src/melodee/shell/bindings.cpp:486-487](src/melodee/shell/bindings.cpp); [docs/guide/basics.md:51-63](docs/guide/basics.md)
- Pad send: SAMPLE → B3 → B3 (SENDS) → hit pad → K2 bus → K1 amount = 4 presses + 2 turns — [docs/guide/kits-and-sampling.md:85-93](docs/guide/kits-and-sampling.md)
- The guide's worked example "one reverb for snare and hat" takes 5 steps across the mixer (bus effect), Stage SENDS (two pads) and the mixer again (check the kit's own send A is 0) — [docs/guide/mixer-and-effects.md:231-241](docs/guide/mixer-and-effects.md)

**T11 Levels / mute / solo**
- Track level: PAD BANK held + pad + K1, from any page (1 chord + turn). Or mixer chord + pad + fader. Or the Fader page target Track Level — [docs/guide/basics.md:51-63](docs/guide/basics.md); [docs/guide/mixer-and-effects.md:83](docs/guide/mixer-and-effects.md)
- Kit pad level: SAMPLE held + pad + K2; Stage MIX K1; the Fader (default target, or LOCK) — [docs/guide/basics.md:56](docs/guide/basics.md); [docs/guide/kits-and-sampling.md:76](docs/guide/kits-and-sampling.md)
- Mute: hold MUTE + pad = **1 chord**. On a kit page the pads mute **kit pads**; on other pages, tracks; on the mixer's second row, submixes and buses. Solo: MUTE + SHIFT + pad. Unmute all: SHIFT + MUTE — [docs/guide/basics.md:188-200](docs/guide/basics.md)
- On the mixer's FX block a MUTE tap bypasses the lit effect instead of latching mute mode — [docs/guide/mixer-and-effects.md:85](docs/guide/mixer-and-effects.md); [src/melodee/shell/undo_scope.cpp:137-138](src/melodee/shell/undo_scope.cpp)
- Settings SEQ has Mute (Audio/Notes) and Mute quantize — [src/melodee/pages/settings_page.cpp:60-61](src/melodee/pages/settings_page.cpp)

**T14 Undo**
- SHIFT + − (1 chord) undoes, SHIFT + + redoes. A notice shows "Undo <what>". Hold SHIFT + − for the undo list (B3 jumps). Limit: 512 steps / 64 MB — [src/melodee/shell/context.cpp:2194-2222](src/melodee/shell/context.cpp); [src/melodee/shell/history.h:244-256](src/melodee/shell/history.h); [docs/guide/basics.md:107-124](docs/guide/basics.md)

**T15 Save / print / bounce / stems**
- Save with Autosave on (default): nothing to press. The project is written 3 s after the last control while nothing plays, records, prints, loads or holds a sheet — [src/melodee/shell/autosave.h:6-33](src/melodee/shell/autosave.h); [src/melodee/shell/lights.cpp:71-93](src/melodee/shell/lights.cpp)
- Explicit save in place, Autosave on: SHIFT + Pad 16 → B2 OPEN → (turn to the open project) → Push → Push (SAVE lit) = **4 presses**. B1 on the Project page is SAVE AS (Name sheet → B3 = a **new** file) — [src/melodee/pages/project_page.cpp:101-111, 281, 385-386](src/melodee/pages/project_page.cpp)
- Autosave off: SHIFT + Pad 16 → B1 SAVE = **2 presses**. SHIFT + B1 = SAVE AS — [src/melodee/pages/project_page.cpp:385-386](src/melodee/pages/project_page.cpp)
- Freeze: plug-in/keygroup track: SAMPLE RECORD → B3 FREEZE = 2. Kit: SAMPLE RECORD → B3 PRINT → B3 FREEZE = 3 — [src/melodee/pages/record_page.cpp:43](src/melodee/pages/record_page.cpp); [docs/guide/tracks.md:128-139](docs/guide/tracks.md)
- Flatten a pad: ≈5-6 (SHIFT + KNOB FX ×4, hit the pad, SHIFT + B1) — [src/melodee/pages/chain_page.cpp:304-307](src/melodee/pages/chain_page.cpp)
- Song mixdown: SHIFT + Pad 12 → B1 EXPORT → turn to the format → B2 → (Name sheet) → B3 SAVE = **5 presses + turns**. Stems: the same, turned to STEMS (index 3 of 7). Needs song clips first — [src/melodee/shell/song_export.cpp:59-66](src/melodee/shell/song_export.cpp); [src/melodee/shell/ui_state.h:67-69](src/melodee/shell/ui_state.h)
- Resample (a bounce onto a pad) is SHIFT + Pad 11 — [docs/guide/shortcut-tables.md:39](docs/guide/shortcut-tables.md)

### Inferences
- Mixing a project whose song is empty takes extra work before any audio export: build Song clips (or use JAMS / Song → pattern tools), then EXPORT. MIDI/MPC 3/Live exports work without a song — [src/melodee/pages/song_page.cpp:267](src/melodee/pages/song_page.cpp).
- The same track chain has four doors (mixer FX block, SHIFT + KNOB FX, Stage B3 FX on non-kits, MENU GO 11). Each door returns the player to a different place after adding an effect.
- The kit pad chain is the deepest mix target (4 cycle presses). The "B3 = where it goes" rule for Stage ([src/melodee/pages/stage_page.cpp:7-8](src/melodee/pages/stage_page.cpp)) would fit a pad FX page on kit B3.

### Gaps
- No timing study of turns: lists with many entries (picker families, effect lists, project list) make turn counts vary. Not measured.
- `Melodee/Usage` logs (opt-in usage log) would give real counts. None were read for this study.

## Q2. How many places add or change an effect, and do their K-card orders and cycles agree?

### Takeaway
There are at least 13 places where sound is processed by an "effect", and the track chain alone has three different control maps. Three different compressors use three different K1-K3 orders. Sends, pan and send A sit on different knobs depending on the page. Knob FX uses a separate flat list with MPC names that differ from the chain picker's.

### Cited Findings
**Places (each with its own page or mode)**
1. Track chains, 6 slots — [docs/guide/mixer-and-effects.md:7](docs/guide/mixer-and-effects.md)
2. Submix chains (8) — [docs/guide/mixer-and-effects.md:12](docs/guide/mixer-and-effects.md); [src/melodee/shell/context.cpp:1690](src/melodee/shell/context.cpp)
3. Bus chains A-D — [docs/guide/mixer-and-effects.md:13](docs/guide/mixer-and-effects.md)
4. Master chain, 6 slots — [docs/guide/mixer-and-effects.md:14](docs/guide/mixer-and-effects.md)
5. Kit pad chains, 4 slots each — [docs/guide/mixer-and-effects.md:17](docs/guide/mixer-and-effects.md)
6. Looper loop-track chains (SHIFT + KNOB FX on the Looper) — [src/melodee/shell/shell.cpp:530](src/melodee/shell/shell.cpp); [src/melodee/shell/mix_hub.h:11-12](src/melodee/shell/mix_hub.h)
7. Channel strip EQ (9 bands) + COMP on every channel (mixer B2/B3) — [src/melodee/shell/bindings.cpp:478-485](src/melodee/shell/bindings.cpp)
8. Master Compressor (SHIFT + Pad 5 = mixer master B3) — [src/melodee/pages/compressor_page.cpp:3-12](src/melodee/pages/compressor_page.cpp)
9. Knob FX (one global insert, 43 entries, A/B morph) — [core/src/melodee/engine/effect_info.cpp:115-128](core/src/melodee/engine/effect_info.cpp)
10. Rec Input FX (Knob FX on the input) — [src/melodee/pages/input_config_page.cpp:9](src/melodee/pages/input_config_page.cpp)
11. Pad FX punches (47), kept in patterns — [docs/guide/mixer-and-effects.md:365-392](docs/guide/mixer-and-effects.md)
12. Flex Beat (15 master time effects) — [docs/guide/mixer-and-effects.md:394-396](docs/guide/mixer-and-effects.md)
13. Plug-in track macros FILTER/ECHO/SPACE (Stage PRESETS K1-K3) — [docs/guide/instrument-and-midi-tracks.md:28-37](docs/guide/instrument-and-midi-tracks.md)
- Plus tone pages that act like effects: pad FILTER/FILT ENV, KIT FILT — [docs/guide/kits-and-sampling.md:134-142](docs/guide/kits-and-sampling.md). Plus sends: track, submix and pad sends.

**Same chain, three control maps**
- Mixer FX block: −/+ = the next effect, Push = open its full FX page, MUTE tap = bypass, ERASE = remove, Shift + K = second row. A plug-in has no second row here — [src/melodee/pages/mixer_page.cpp:586-600](src/melodee/pages/mixer_page.cpp); [src/melodee/shell/bindings.cpp:466-474](src/melodee/shell/bindings.cpp)
- Chain page: wheel = slot, Push = sheet (bypass lit), −/+ = parameter row, Shift + B3 = sheet, no MUTE job — [src/melodee/pages/chain_page.cpp:230-352](src/melodee/pages/chain_page.cpp)
- Stage FX (plug-in, keygroup): Push = the next slot, Push on + = the picker on the chain page — [src/melodee/pages/stage_page.cpp:1343-1353](src/melodee/pages/stage_page.cpp)
- Kerem's 2026-11-24 rule when −/+ were changed in the mixer: "if −/+ change for FX, change for everything" — [memory/melodee-mixer-focus.md](memory/melodee-mixer-focus.md). The chain page still uses −/+ for rows.

**Compressors (3 K orders, 3 sidechain UIs)**
- Strip COMP: K1 AMOUNT, K2 RATIO, K3 SPEED; Shift: KEY, MIX, GAIN — [src/melodee/shell/bindings.cpp:483-485](src/melodee/shell/bindings.cpp)
- Compressor effect (chain, and Knob FX's "Bus Compressor"): THRESH, RATIO, MAKEUP / ATTACK, RELEASE, MIX, then a KEY row — [core/src/melodee/engine/effect_info.cpp:70, 120](core/src/melodee/engine/effect_info.cpp); [docs/guide/mixer-and-effects.md:328-330](docs/guide/mixer-and-effects.md)
- Master Compressor: K1 ATTACK, K2 RELEASE, K3 AMOUNT, Shift + K3 In Boost; sidechain on B1 with pads — [src/melodee/shell/bindings.cpp:461-465](src/melodee/shell/bindings.cpp); [src/melodee/pages/compressor_page.cpp:3-12](src/melodee/pages/compressor_page.cpp)
- EQ: strip = 9 fixed bands; EQ effect = LOW, MID, HIGH, MID FREQ — [core/src/melodee/engine/effect_info.cpp:63](core/src/melodee/engine/effect_info.cpp)

**Send / pan / level knobs by page**
| Page | K1 | K2 | K3 | Shift |
|---|---|---|---|---|
| Mixer SENDS | Send A | Send B | Send C | Pan, Output, Send D |
| PAD BANK held (any page) | Level | Pan | Send A | — |
| Kit Stage SENDS | pad send (bus shown) | bus A-D | bus return | Shift + K2 pad OUTPUT |
| Kit Stage MIX | pad volume | kit volume | pad pan | — |
| SAMPLE held | pad pitch | pad volume | pad pan | — |
Sources: [src/melodee/shell/bindings.cpp:486-487](src/melodee/shell/bindings.cpp); [docs/guide/basics.md:51-63](docs/guide/basics.md); [docs/guide/kits-and-sampling.md:76, 85-93](docs/guide/kits-and-sampling.md). Pan sits on Shift + K1, K2 or K3 depending on the page. Output is Shift + K2 in both places (consistent).

**Knob FX list vs chain picker**
- Knob FX: a flat 43-entry list with MPC names ("Reverb Small" = Room, "Reverb Medium" = Plate, "Delay" = Echo, "Bus Compressor" = Compressor, "Noise Gate" = Gate). Chain picker: 6 families / 41 effects with Melodee names — [core/src/melodee/engine/effect_info.cpp:115-128](core/src/melodee/engine/effect_info.cpp); [docs/guide/mixer-and-effects.md:312-321](docs/guide/mixer-and-effects.md)
- On Knob FX the wheel moves a cursor and Push loads. In the chain picker, Push enters a family and Push or B3 adds — [src/melodee/pages/knob_fx_page.cpp:78-82](src/melodee/pages/knob_fx_page.cpp); [src/melodee/pages/chain_page.cpp:256-266, 294-300](src/melodee/pages/chain_page.cpp)

**Cycles**
- SHIFT + KNOB FX and chain-page B3 now share one cycle: Rack → Bus → Master → PadFx. This was fixed in 463f8f2 after the 2026-11-15 audit found them different — [src/melodee/shell/shell.cpp:530-537](src/melodee/shell/shell.cpp); [memory/melodee-ux-audit-2026-11-15.md](memory/melodee-ux-audit-2026-11-15.md)
- The Bus stop shows "the bus last in view". The submix chain page leaves this cycle (B3 does nothing) — [docs/guide/mixer-and-effects.md:287-290](docs/guide/mixer-and-effects.md); [src/melodee/pages/chain_page.cpp:319-322](src/melodee/pages/chain_page.cpp)

**Modal knob ownership**
- With Knob FX on, K1-K3 drive Knob FX on every page, including the mixer and Settings (where K1 sets rows). Exceptions: held keys, the Name sheet and a plug-in's full page — [src/melodee/shell/bindings.cpp:1111-1118, 644-652](src/melodee/shell/bindings.cpp)

### Inferences
- Candidate (rules respected: one-press toggles, printed keys first, reuse code): give the chain page the mixer FX block's map (−/+ effect, MUTE tap bypass, Push edit), so the chain behaves the same from every door. Kerem already stated the "change for everything" rule.
- Candidate: kit Stage B3 gains the last pad's FX page, so the pad chain sits where Stage's "B3 where it goes" rule puts the other tracks' FX. This reuses `PageId::PadFx`. It lengthens kit B3's cycle from 5 to 6, which trades against the "one job per page" and density rules.
- Candidate: name Knob FX entries as the chain picker does, or show both names. The MPC names come from stock parity (the MPC's 28 in MPC order), so this needs a decision on Purist/stock-parity first.
- Candidate: one K order for the strip COMP and the Compressor effect (e.g. both K1 amount/threshold, K2 ratio, K3 speed/attack). Leave the master Compressor as the stock page.
- The pan knob changing between pages (K2, K3, Shift + K1) is the same class of finding as the 2026-11-15 send-order audit (picked 1A: K1 SEND/K2 BUS/K3 RETURN). Since the 2026-11-24 mixer redesign, the mixer uses A/B/C columns instead.

### Gaps
- Not checked: whether Knob FX on the mixer confuses players in practice (no usage logs read).
- Not checked: the Looper chain's own key map.

## Q3. Which actions lack undo or confirmation, and which ask needlessly?

### Takeaway
Most mix edits are undoable without a question (effect add/remove/move, sends, EQ/COMP, flatten, kit load). The big gaps are plug-in preset loads and plug-in parameter turns: no undo and no question, and autosave then writes them 3 s later. Several asks guard actions that undo already restores. Deletion confirmations come in two styles (Ask sheet vs "PRESS AGAIN").

### Cited Findings
**Undo coverage**
- Undo scopes cover pads, patterns, song, motion, chains, mix (level, pan, sends, strips, outputs, submixes), master (Knob FX, Compressor, Pad FX, Flex), tempo, chop and plug-in swap — [src/melodee/shell/history.h:176-211](src/melodee/shell/history.h); [src/melodee/shell/undo_scope.cpp:20-97, 130-161](src/melodee/shell/undo_scope.cpp)
- Effect remove/change/move clears that chain's effect Motion lanes (`clear_fx_motion`). The Edit keeps `motion_before/after` ("an effect moved or removed"), so undo returns them — [src/melodee/shell/context.cpp:2606-2622, 2646-2654](src/melodee/shell/context.cpp); [src/melodee/shell/history.h:188](src/melodee/shell/history.h)
- Not undoable: mute, solo and transport ("modes and the transport, not edits") — [src/melodee/shell/undo_scope.cpp:139-140](src/melodee/shell/undo_scope.cpp)
- Not undoable: plug-in parameter turns. `Kind::PluginParam` is missing from `binding_scope` and appears only in `freeze_scope` — [src/melodee/shell/undo_scope.cpp:60-97, 114-121](src/melodee/shell/undo_scope.cpp)
- Not undoable and not asked: plug-in preset loads. `take_program()` selects the program and sets `dirty`, with no `begin_edit` — [src/melodee/shell/plugin_jobs.cpp:235-241](src/melodee/shell/plugin_jobs.cpp). On Stage PRESETS a turn loads the preset when the turn stops — [docs/guide/instrument-and-midi-tracks.md:22-24](docs/guide/instrument-and-midi-tracks.md)
- Not undoable: Stage page presses (default scope `{}`, apart from kit Shift jobs), for example TRANSPORT — [src/melodee/shell/undo_scope.cpp:154-158](src/melodee/shell/undo_scope.cpp)
- Undo history is cleared on load or new and is not saved with the project — [src/melodee/shell/context.cpp:219](src/melodee/shell/context.cpp); [docs/guide/projects-and-files.md:34](docs/guide/projects-and-files.md)

**Asks (Ask enum) and their stated reversibility** — [src/melodee/shell/ui_state.h:568](src/melodee/shell/ui_state.h); [src/melodee/shell/ask.cpp:118-179](src/melodee/shell/ask.cpp)
| Ask | Detail text says | Undo? |
|---|---|---|
| ClearTrack (PAD BANK + ERASE + pad; mixer ERASE + pad) | "Shift + Minus brings them back" | yes |
| ClearPattern | "Shift + Minus brings them back" | yes |
| ReplacePlugin | "Undo brings them back" | yes (5902e3c) |
| Rechop | "Undo brings them back" | yes |
| EraseKeyEvents / EraseLane / ErasePunches | counts only | not stated; not verified |
| ClearLoop | "Its audio and its undo go" | no |
| LooperOff | "Every loop goes" | no |
| DeleteFile (sample/plug-in browser ERASE) | "Undo can't bring it back" | no |
| NewProject | saved first / lost / closes | history cleared |
| Unfreeze | prints stay | n/a |
| ResetSettings, TakeCardBack, InstallUpdate | — | no |

**No ask (by design)**: ERASE tap removes an effect (notice "X removed") — [src/melodee/pages/chain_page.cpp:356-372](src/melodee/pages/chain_page.cpp). CHANGE replaces a built-in effect — [src/melodee/pages/chain_page.cpp:273](src/melodee/pages/chain_page.cpp). Load kit/bank onto a track is undoable with no ask — [src/melodee/shell/project_jobs.cpp:75-82, 106-121, 167-174](src/melodee/shell/project_jobs.cpp)

**Two confirm styles**: The project list uses "PRESS AGAIN" on the card for Delete, Revert and (Autosave off, dirty) Load — [src/melodee/pages/project_page.cpp:270-273, 233-245](src/melodee/pages/project_page.cpp). The sample and plug-in browsers use the Ask sheet (B3 DELETE / B1 CANCEL) — [docs/guide/plug-ins.md:99-102](docs/guide/plug-ins.md); [src/melodee/shell/delete_jobs.cpp](src/melodee/shell/delete_jobs.cpp). The web Files tab uses the browser's confirm — [docs/guide/projects-and-files.md:259-263](docs/guide/projects-and-files.md)

**Load of another project, Autosave on**: The only `save_project()` / `autosave()` callers are the autosave tick, lesson start, update install, the Exit screen, NEW, and manual SAVE / SAVE AS / the sheet's Save — [src/melodee/shell/lights.cpp:91](src/melodee/shell/lights.cpp); [src/melodee/shell/lesson_jobs.cpp:46](src/melodee/shell/lesson_jobs.cpp); [src/melodee/shell/ask.cpp:32](src/melodee/shell/ask.cpp); [src/melodee/shell/shell.cpp:508](src/melodee/shell/shell.cpp); [src/melodee/shell/project_jobs.cpp:31](src/melodee/shell/project_jobs.cpp); [src/melodee/pages/project_page.cpp:281, 385](src/melodee/pages/project_page.cpp). No caller is on the Load path ([src/melodee/pages/project_page.cpp:278-280](src/melodee/pages/project_page.cpp) → [src/melodee/shell/project_store.cpp:1017-1024](src/melodee/shell/project_store.cpp) → [src/melodee/shell/lights.cpp:259-285](src/melodee/shell/lights.cpp)). With Autosave on, the LOAD card shows no "CHANGES LOST" — [src/melodee/pages/project_page.cpp:233-235](src/melodee/pages/project_page.cpp)

**Prior history**: 2026-11-15 audit found "plug-in swap on a used track has no question and no undo". The ask was built in bb0ebeb and the undo in 5902e3c (2026-11-18). Kerem's confirm2 pick B ("a question and a line") set today's ask style — [memory/melodee-ux-audit-2026-11-15.md](memory/melodee-ux-audit-2026-11-15.md); [memory/melodee-round2-picks.md](memory/melodee-round2-picks.md)

### Inferences
- Likely data-loss path: edit, then within 3 s (or while playing) open the list and LOAD another project. Each press resets the 3 s idle timer ([src/melodee/shell/autosave.h:13, 29-33](src/melodee/shell/autosave.h)), and Load has no save-first, so the latest edits may be dropped. NEW does save first. Candidate: LOAD saves first exactly as `start_new_project` does (reuse project_jobs.cpp:31). Not tested on a device.
- Preset browsing on Stage PRESETS overwrites hand edits to a plug-in sound with no undo. Candidate: push one Edit per preset load holding the plug-in's state blob. This reuses `PluginSwap` / `PluginRack::state/restore` from 5902e3c.
- Plug-in parameter turns could use the same state blob, one step per gesture. Cost (state size per step against the 64 MB budget) is unmeasured.
- Asks that guard undoable actions (ClearTrack, ClearPattern, Rechop, ReplacePlugin) are candidates for "do it, show 'Undo brings it back'". This conflicts with the guide's rule "When an action deletes something, Melodee asks first" ([docs/guide/basics.md:182-184](docs/guide/basics.md)) and with Kerem's confirm2 B pick, so it is a policy choice for Kerem, not a defect.
- Candidate: the project list's Delete/Revert use the same Ask sheet as other deletes (one confirm style).

### Gaps
- Not verified: whether undo after ERASE of a **plug-in** effect slot brings back the plug-in's state. The rack "lets go" of unused entries ([src/melodee/shell/plugin_jobs.cpp:9-13](src/melodee/shell/plugin_jobs.cpp); [src/melodee/plugin/plugin_rack.h:77-83](src/melodee/plugin/plugin_rack.h)), and chain undo restores only the slot ([src/melodee/shell/history.h:199-200](src/melodee/shell/history.h)).
- Not verified: undo of EraseKeyEvents / EraseLane / ErasePunches.

## Q4. How many Settings pages and rows exist, and which are rarely needed while making music?

### Takeaway
Settings has 8 doors with 48 rows behind the six row doors, 29 MIDI rows, 6 SYSTEM rows and 2 first-page toggles: about 85 controls. Four rows are duplicated elsewhere, and three project/file rows sit in unexpected doors.

### Cited Findings
- Doors and rows: PADS 7, SEQ 12, KNOBS 4, SCREEN 11, AUDIO 7, SAMPLING 7 (= 48), MIDI (own page), SYSTEM (own page) — [src/melodee/pages/settings_page.cpp:53-74](src/melodee/pages/settings_page.cpp)
- MIDI Config: 29 rows (port, channels, Track channel/MIDI in, pad in/out, scale keys, sync in/out, thru, program change in/out, Remote channel + 7 Remote CC rows + preset knob mode, CV out/base/division, 3 takeover rows, panic, reset factory settings) — [src/melodee/shell/midi_config_rows.h:18-30](src/melodee/shell/midi_config_rows.h)
- SYSTEM rows: RENDER, AUDIO, CARD, PLUG-INS, USB HOST, DEVICES, plus the USB DEVICE sheet with 3 cards — [src/melodee/pages/settings_page.cpp:73-74](src/melodee/pages/settings_page.cpp); [docs/guide/settings.md:29](docs/guide/settings.md)
- First page: K1 FEATURES (Basic/Full), K2 USAGE LOG — [docs/guide/settings.md:57-91](docs/guide/settings.md)
- The `Settings::Row` enum has 52 entries — [src/melodee/shell/settings.h:40-42](src/melodee/shell/settings.h)
- Getting to a row: SHIFT + Pad 8 → turn to the door → Push/B3 → turn to the row → K1 (or −/+). Autosave is the 12th SEQ row — [docs/guide/settings.md:5-9](docs/guide/settings.md); [src/melodee/pages/settings_page.cpp:60-61](src/melodee/pages/settings_page.cpp)
- Duplicates: Knob, Knob FX and Fader takeover appear in KNOBS and again in MIDI ([src/melodee/pages/settings_page.cpp:62](src/melodee/pages/settings_page.cpp); [src/melodee/shell/midi_config_rows.h:19](src/melodee/shell/midi_config_rows.h)). Rec quantize is a SEQ row and SHIFT + Pad 10. Fader lock is a KNOBS row and Fader page B1 ([docs/guide/settings.md:23-24](docs/guide/settings.md))
- Unexpected doors: Autosave (project behaviour) in SEQ; File sharing (card access) in AUDIO; Reset factory settings in MIDI; Plug-in screens in SCREEN — [src/melodee/pages/settings_page.cpp:60-66](src/melodee/pages/settings_page.cpp); [src/melodee/shell/midi_config_rows.h:19](src/melodee/shell/midi_config_rows.h)
- Settings are global, not per project — [docs/guide/settings.md:41](docs/guide/settings.md)

### Inferences
- Rows rarely touched while making music (judgement, not measured): SCREEN's Palette, Font, Brightness, Screensaver ×2, Expansions order, Place bar and Screen Mirror ×3; AUDIO's USB volume, USB out, USB-C in, Direct level and File sharing; MIDI's Remote CC ×7 + preset knob mode, CV ×3, panic/reset; SYSTEM's USB HOST/DEVICES; SAMPLING's Recall gap/trim end/auto-end/silence. That is roughly 35-40 of about 85.
- Rows that matter during a session: Autosave, Mute kind/quantize, Launch, Rec quantize, Fader lock, takeover, MIDI sync in/out, Receive program change, Sample rate/buffer (crackles).
- Candidate (no rewrite): drop the 3 duplicate takeover rows from MIDI. Move Autosave next to the Project page (for example Project SHIFT + B2), and move File sharing and Reset factory settings to SYSTEM. These are table edits in settings_page.cpp / midi_config_rows.h.

### Gaps
- No usage data on which rows players change. The usage log exists but no logs were read.

## Q5. Where do saving, autosave and unsaved state show, and how many steps lead to a safe save from any page?

### Takeaway
UNSAVED/SAVED shows only on the Project page header, the open project's sheet and the Exit screen. No global sign exists; the 2026-11-15 audit found this and it is still unbuilt. Autosave makes a safe state the default, but only after 3 s idle while stopped, so a project played continuously is never written. A forced save in place takes 4 presses (Autosave on) or 2 (off).

### Cited Findings
- Signals: Project tiles header "UNSAVED" amber / "SAVED" green / "NO CARD" — [src/melodee/pages/project_page.cpp:94-116](src/melodee/pages/project_page.cpp). The open project's sheet: "UNSAVED" — [src/melodee/pages/project_page.cpp:230](src/melodee/pages/project_page.cpp). The NEW tile sub-label: "SAVES FIRST" / "DISCARDS" / "CHANGES LOST" — [src/melodee/pages/project_page.cpp:109-110](src/melodee/pages/project_page.cpp). Exit screen: UNSAVED / SAVING / SAVED / "DISCARDS" with Autosave off — [src/melodee/pages/overlays.cpp:294-310](src/melodee/pages/overlays.cpp)
- No dirty chip found in the common page header (`header_of`) — [src/melodee/pages/common.cpp:60-95](src/melodee/pages/common.cpp). The guide line "The header shows UNSAVED in amber while the project has changes" refers to the Project page — [docs/guide/projects-and-files.md:49](docs/guide/projects-and-files.md)
- Autosave conditions: enabled and dirty, 3 s since the last input (held SHIFT, pads, SEQ, PAD BANK, SAMPLE or ERASE count as input), and none of: playing (sequencer, song, looper recording **or armed**), any take/print/auto-sample/export, an ask/Name/Exit/card/update sheet, loading, Chop take, the **Record page open**, an unsaved MPC import, a lesson. Retry 10 s after a no-card failure — [src/melodee/shell/autosave.h:13-33](src/melodee/shell/autosave.h); [src/melodee/shell/lights.cpp:71-93](src/melodee/shell/lights.cpp)
- An opened .xpj (stock MPC project) is never autosaved. SAVE AS gives it a .mldp — [docs/guide/projects-and-files.md:31-32](docs/guide/projects-and-files.md); [src/melodee/shell/app_profile.h:187](src/melodee/shell/app_profile.h)
- Exit (POWER): POWER OFF / MPC APP save first, unless Autosave is off — [src/melodee/shell/shell.cpp:500-511](src/melodee/shell/shell.cpp); [docs/guide/exit-and-troubleshooting.md:11-20](docs/guide/exit-and-troubleshooting.md)
- REVERT (to saved) exists only with a file and changes, and asks twice — [src/melodee/pages/project_page.cpp:53, 238, 270-284](src/melodee/pages/project_page.cpp)
- Steps to a safe save from any page: Autosave on: stop, then 3 s idle (0 presses), or 4 presses via the list's Save. Autosave off: 2 presses (SHIFT + Pad 16, B1) — [src/melodee/pages/project_page.cpp:385-386, 281](src/melodee/pages/project_page.cpp)
- MENU HERE has no save item on any page — [src/melodee/shell/menu.h:123-181](src/melodee/shell/menu.h)
- Prior proposals: 2026-11-11 ease proposal 2 "Save on B3" (Project soft keys Settings / Save as / Save) was not picked. Background save was built 75617f5 (2026-11-15). Project versions (Melodee/Projects/Versions, 10 kept) and templates were on the 2026-11-19 roadmap as "Next"; the web Project tab was "Later" — [memory/melodee-ux-audit-2026-11-15.md](memory/melodee-ux-audit-2026-11-15.md). No source hits for Templates/Versions outside src/melodee/tools.cpp (grep), so they are not built.

### Inferences
- A long jam with the sequencer running, or with the Looper armed, writes nothing. With crash recovery to the stock app ([docs/guide/exit-and-troubleshooting.md:33-39](docs/guide/exit-and-troubleshooting.md)), that work can be lost and the screen gives no warning.
- Candidate (small, reuses `pill(Icon::Rec, "UNSAVED")`): an amber dot in the common header while `dirty`, perhaps only once dirty has lasted longer than N s. This was found in the 2026-11-15 audit and never picked.
- Candidate: with Autosave on, make Project B1 SAVE (save in place) and SHIFT + B1 SAVE AS, as Autosave off already does (issue 63 logic in [src/melodee/pages/project_page.cpp:101-104](src/melodee/pages/project_page.cpp)). This cuts the in-place save from 4 presses to 2 and needs no new page.
- Candidate: LOAD saves first (see Q3).

### Gaps
- Unknown: whether a save during playback (manual Save is allowed: [src/melodee/shell/context.cpp:96-110](src/melodee/shell/context.cpp)) causes audio glitches with heavy plug-ins. The autosave comment says reading plug-in state happens on the MIDI thread ([src/melodee/shell/autosave.h:8](src/melodee/shell/autosave.h)). Not measured.
- Stale plan text noted for the report writer: HUBS_PLAN says both "built" and "Nothing built." and lists plug-in Stage B3 as MIX/SENDS/FX ([docs/HUBS_PLAN.md:4-6, 46](docs/HUBS_PLAN.md)). MIXER_PLAN lists ERASE alone = "the lit block flat", but code erases only on the FX block ([docs/MIXER_PLAN.md:214](docs/MIXER_PLAN.md) vs [src/melodee/shell/erase_copy.cpp:89](src/melodee/shell/erase_copy.cpp)).
