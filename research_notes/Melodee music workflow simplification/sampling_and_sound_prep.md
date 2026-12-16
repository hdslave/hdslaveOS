# Sound capture and sound preparation on Melodee (MPC Sample)

State: HEAD bca57ccb on main, 2026-12-09. Code and docs only; nothing run. Paths without a prefix are under `src/melodee/`; `docs/...` and `core/...` are from the repo root. "Memory" means `~/.claude/projects/-Users-kerem-code-personal-melodee-sample/memory/<file>`. All behaviour described is Melodee's own profile (not the Purist/stock profile), unless marked "stock".

## Q1. Press sequences today for T2 load, T3 record, T4 chop, T5 trim/tune/reverse/envelope

### Takeaway
The common jobs are short: about 4 presses to load one file, 4 to record one, and 3 plus some turns to chop and lay the slices. The cost is in other places. The pad being edited is picked by "last pad hit". Stage's B keys only step forward, so AMP ENV and FILT ENV take 4 presses. The same trim job uses different knobs in the browser and on TRIM. And some envelope values cannot be reached from Stage at all.

### Cited Findings
**T2 – load a sample onto a pad (kit track exists)**
- Sequence: hit the pad (or hold SAMPLE + pad to pick it without sound) → **SAMPLE SELECT** → turn the encoder or **K1 JUMP**, Push into folders, **B1** back out → Push on the file → **SAMPLE SELECT** again to close. That is 4 presses plus the folder steps. The browser opens where it was left, and each track kind remembers its own folder. — [docs/guide/kits-and-sampling.md:153-177](docs/guide/kits-and-sampling.md); [shell/shell.cpp:548-555](src/melodee/shell/shell.cpp) (SAMPLE SELECT opens the list, and pressed again it goes back); [shell/sample_mode.cpp:70-78](src/melodee/shell/sample_mode.cpp) (SAMPLE held + pad picks the pad silently)
- Push loads onto `t.last_pad`. If that pad was filled, its settings stay: start, end, loop, gain, own tempo and beats are reset, and the notice reads "…, settings kept". — [shell/sample_files.cpp:199-249](src/melodee/shell/sample_files.cpp) (target at :206, keep at :215-220)
- The browser stays open after a load. Each further sample costs hit pad + Push (2 presses), or **SHIFT + any pad** (1 chord) to load onto the "next empty pad". — [pages/samples_page.cpp:470-505, 545-561](src/melodee/pages/samples_page.cpp)
- Trim before load: turn **K2 START** / **K3 END** (the first turn opens the trim view), the encoder fine-moves the handle turned last, then Push. **K1** stays JUMP. — [shell/browse_trim.h:44-53](src/melodee/shell/browse_trim.h); [shell/bindings.cpp:1462-1468](src/melodee/shell/bindings.cpp); [docs/guide/kits-and-sampling.md:178-211](docs/guide/kits-and-sampling.md)
- New, empty track: hold PAD BANK + pad → Stage shows the track types → turn to **Drum** → Push → Push on **Samples** (the first Drum source; the others are Kit (empty) and Record) → browser → Push on a file. If the track was picked from another page, the first load closes the browser and goes back to that page (`new_track_landed`). Loading a second sample then means opening the browser again. — [shell/new_track.h](src/melodee/shell/new_track.h) (`type_sources`, Drum = {Samples, Kit, Record}); [shell/new_track.cpp:148-164](src/melodee/shell/new_track.cpp); [docs/QUICKSTART.md:119-133](docs/QUICKSTART.md)
- MPC drum program (.xpm/.xty/.xtd): Push always opens **LOAD KIT** on the **LOAD** card, with the program's first filled bank going into the bank in view. Loading the whole program is one detent to **WHOLE KIT** and Push. Each further bank is a card turned to and pushed until it reads the right `from X`, then turn to LOAD and Push. — [shell/project_jobs.cpp:46-71](src/melodee/shell/project_jobs.cpp); [docs/guide/kits-and-sampling.md:402-428](docs/guide/kits-and-sampling.md)
- A single-bank `.mldb` replaces the bank in view on Push, with no sheet. A multi-bank file opens LOAD KIT. — [shell/project_jobs.cpp:161-175](src/melodee/shell/project_jobs.cpp); [docs/guide/kits-and-sampling.md:387-398](docs/guide/kits-and-sampling.md)
- Expansion `.xpn`: Push installs it into `Melodee/Samples/Expansions`. The cover view moves one expansion per wheel detent. — [pages/samples_page.cpp:495](src/melodee/pages/samples_page.cpp); [docs/guide/kits-and-sampling.md:313-363](docs/guide/kits-and-sampling.md)

**T3 – record a sample onto a pad**
- Sequence: **SAMPLE RECORD** (Record page) → K1 source / K2 length / K3 threshold if needed → tap the target pad (arms it; waits for the threshold, or with Seq for the loop) → Push to start at once → stop with the pad again, STOP or Push → **SAMPLE RECORD** again to stop and open **TRIM** on that pad. That is 3-5 presses. With length Free, the take also ends by itself after a quiet stretch. — [pages/record_page.cpp:3-14, 129-141](src/melodee/pages/record_page.cpp); [shell/sample_record.cpp:55-91, 203-222](src/melodee/shell/sample_record.cpp); [docs/guide/kits-and-sampling.md:659-676](docs/guide/kits-and-sampling.md)
- Push with nothing armed records onto the first empty pad from A01. — [shell/sample_record.cpp:203-211](src/melodee/shell/sample_record.cpp) (`next_empty_pad(sampler_pads - 1)`)
- Tapping other pads during the take cuts it there, and each pad gets the part from its cut on (up to 16 cuts). Cuts snap to the nearest hit, then to a zero crossing. — [shell/sample_record.cpp:181-200](src/melodee/shell/sample_record.cpp); [shell/sample_files.cpp:363-410](src/melodee/shell/sample_files.cpp)
- **Audio Recall** is SHIFT + SAMPLE RECORD, one chord from any page on a kit. It puts the last phrase onto the next empty pad after the last pad. The page does not change; a notice names the pad. — [shell/shell.cpp:557](src/melodee/shell/shell.cpp); [shell/sample_record.cpp:224-245](src/melodee/shell/sample_record.cpp)
- **Resample** is SHIFT + Pad 11, then a pad (2 presses). It renders the playing patterns onto that pad and refuses if there are no notes. On a plug-in or MIDI track the same keys open AUTO SAMPLE instead. — [shell/render.cpp:39-56](src/melodee/shell/render.cpp); [shell/shift_pads.cpp:59-60](src/melodee/shell/shift_pads.cpp)
- SAMPLE RECORD only records onto a kit. On keygroup, plug-in and MIDI tracks it opens PRINT (freeze), and on an audio track it opens Stage INPUT. — [shell/shell.cpp:556-569](src/melodee/shell/shell.cpp); [docs/guide/coming-from-the-stock-mpc-sample.md:65](docs/guide/coming-from-the-stock-mpc-sample.md)
- Input setup has a second page, **Input Config** (SHIFT + SAMPLE, or B2 on Record). It has the same K1-K3 and B1 MONITOR; only B2 INPUT FX is its own. — [pages/input_config_page.cpp:3-13](src/melodee/pages/input_config_page.cpp); [shell/sample_mode.cpp:36-40](src/melodee/shell/sample_mode.cpp)

**T4 – chop a sample to pads**
- Auto/type chop: hit the pad → **CHOP** → K3 type (a sample with no slices opens on the type picked last) → SHIFT + K3 amount (on Auto: SLICES 8/16/32/64) → **B3 TO PADS** → turn to POLY/MONO/THRU/KIT (the sheet starts on the last choice) → Push → Stage opens. That is 3 presses (CHOP, B3, Push) plus turns. PATTERN on/off is one more turn and Push on its card. — [shell/sample_mode.cpp:105-133](src/melodee/shell/sample_mode.cpp); [pages/chop_page.cpp:393-457](src/melodee/pages/chop_page.cpp); [docs/guide/kits-and-sampling.md:430-456, 572-609](docs/guide/kits-and-sampling.md)
- Manual: CHOP → K3 to Manual → tap pad 1 (the sample plays, pad 2 blinks red) → tap the red pad on each hit (N taps; after pad 16 the pads turn to bank B, up to 128) → let it play to the end → B3 → Push. That is 3 + N + 1 presses. — [docs/guide/kits-and-sampling.md:538-560](docs/guide/kits-and-sampling.md); [pages/chop_page.cpp:24-31](src/melodee/pages/chop_page.cpp)
- Fixing a cut: tap the slice's pad, then turn the encoder (the view zooms in by itself). SHIFT + encoder jumps from hit to hit, K2 switches to the end, − / + pick slices. — [pages/chop_page.cpp:362-391](src/melodee/pages/chop_page.cpp); [docs/guide/kits-and-sampling.md:467-485](docs/guide/kits-and-sampling.md)
- Slices without taking pads (slice recording): CHOP → SEQ RECORD → PLAY → tap slices → SEQ RECORD. — [docs/guide/kits-and-sampling.md:611-641](docs/guide/kits-and-sampling.md)
- Exits: **CHOP** again goes to TRIM. **B1** (labelled CANCEL) is `c.back()`, the previous page. — [shell/sample_mode.cpp:108-111](src/melodee/shell/sample_mode.cpp); [pages/chop_page.cpp:140, 446](src/melodee/pages/chop_page.cpp)

**T5 – trim, tune, reverse, envelope on a pad**
- Stage kit groups in Full: B1 = TRIM, LAYERS, TUNE, AMP ENV; B2 = PLAY, COLOUR, FOLLOW, CLOUD; B3 = MIX, SENDS, FILTER, FILT ENV, KIT FILT. Basic has 7 pages. — [core/src/melodee/engine/engine_info.cpp:136-141](core/src/melodee/engine/engine_info.cpp); [docs/guide/kits-and-sampling.md:20-34](docs/guide/kits-and-sampling.md)
- A B key on another group's page jumps to that group's first page. On its own group it steps forward only. So from outside B1 in Full: TUNE = 3 presses, AMP ENV = 4. From outside B3: FILTER = 3, FILT ENV = 4. — [shell/stage_map.h:101-115](src/melodee/shell/stage_map.h)
- SAMPLE opens Stage on the track's remembered page; on Stage it goes home to TRIM. Holding SAMPLE + B1/B2/B3 opens that section from any page. — [shell/sample_mode.cpp:25-30, 51-68](src/melodee/shell/sample_mode.cpp)
- TRIM: K1 start, K2 end, K3 loop point; the wheel fine-moves; SHIFT + K zooms. — [shell/bindings.cpp:656-675](src/melodee/shell/bindings.cpp)
- TUNE: K1 semitones, K2 fine, K3 Warp; SHIFT + K3 # Beats; SHIFT + B1 sets the fine tune to the detected note. — [shell/bindings.cpp:698-701](src/melodee/shell/bindings.cpp); [pages/stage_page.cpp:1282-1285](src/melodee/pages/stage_page.cpp); [docs/guide/kits-and-sampling.md:94-103](docs/guide/kits-and-sampling.md)
- One chord from any page: reverse = SHIFT + LOOP, loop = LOOP, Note On / One Shot = SHIFT + CHOP, Warp mode for the kit = SHIFT + Pad 15. — [shell/sample_mode.cpp:80-84, 107](src/melodee/shell/sample_mode.cpp); [docs/guide/kits-and-sampling.md:847-855](docs/guide/kits-and-sampling.md)
- Holding SAMPLE shows **Pads**: K1 pitch, K2 level, K3 pan of the last pad. — [shell/bindings.cpp:1372-1377](src/melodee/shell/bindings.cpp); [docs/guide/kits-and-sampling.md:143-149](docs/guide/kits-and-sampling.md)
- AMP ENV on Stage binds row 1 only: K1 attack, K2 decay (One Shot) or release (Note On), K3 velocity sense, and SHIFT + K2 decay-from. The second row (sustain, and the other one of decay/release), and FILT ENV's second row (filter sustain and the other), exist only on the standalone sampler pages. — [shell/bindings.cpp:125-132, 704-714, 795-808](src/melodee/shell/bindings.cpp)

### Inferences
- A Note On pad on Stage can set attack and release but not decay or sustain (defaults sustain 100, decay 100: [core/src/melodee/model/sampler.h:136](core/src/melodee/model/sampler.h)). The same holds for the filter envelope (filter_sustain default 0, :149). This is a reachability gap, not a press-count problem.
- The forward-only B-key cycle makes the far pages slow. In Full, LAYERS sits between TRIM and TUNE, so tuning always costs one extra press.
- Loading a whole kit, one sample per pad, from a folder runs: hit pad, turn, Push; hit pad, turn, Push. **SHIFT + pad** removes the pad hit, but its target is not shown (see Q5).

### Gaps
- Exact encoder detents per job depend on folder size and cursor memory; not counted.
- Not checked: whether a pad hit on the Record page plays the pad before arming (code arms at once in `record_pad`, [shell/sample_record.cpp:170-175](src/melodee/shell/sample_record.cpp)).

## Q2. How each sample-placing job picks its target pad

### Takeaway
At least seven rules are in use: last pad, a tapped pad, next empty after the last pad (wrapping), first empty from A01, first empty from a chosen bank with no wrap, next empty after the source pad, and first empty track. They also differ on whether a filled pad's settings are kept. The 2026-11-15 audit already listed "each sample-placing job picks its pad by a different rule"; this is still true at HEAD. Issue 150 (bca57ccb) added one more context: with the trim view up, a pad hit both selects the target and auditions the trimmed file.

### Cited Findings
| Job | Target pad | Filled pad? | Evidence |
| --- | --- | --- | --- |
| Browser Push | `last_pad` (last pad hit, or picked with SAMPLE held) | Replaced; pad settings kept (region, gain, beats reset) | [shell/sample_files.cpp:206, 215-220](src/melodee/shell/sample_files.cpp) |
| Browser, trim view up, pad hit (issue 150) | The pad hit becomes `last_pad` and plays the kept part at preview level, not its own sound; not when SEQ REC, 16 Levels, Note Repeat or arp are on | as Push | [shell/sample_files.cpp:503-521](src/melodee/shell/sample_files.cpp); [pages/samples_page.cpp:564-568](src/melodee/pages/samples_page.cpp); [CHANGELOG.md:9](CHANGELOG.md) |
| Browser SHIFT + any pad | `next_empty_pad(last_pad)`: next empty after the last pad, wrapping through all 128 | never a filled pad | [pages/samples_page.cpp:545-561](src/melodee/pages/samples_page.cpp); [shell/sample_files.cpp:98-105](src/melodee/shell/sample_files.cpp) |
| Layers LOAD (SHIFT + B1 on LAYERS) | The layer in hand of `last_pad` | layer tune/level/velocities kept | [shell/sample_mode.cpp:314-322](src/melodee/shell/sample_mode.cpp); [shell/sample_files.cpp:205, 172-190](src/melodee/shell/sample_files.cpp) (`load_layer`) |
| Record, pad tap | The pad tapped | Replaced with a fresh `PadSound {}`: settings lost, no question | [shell/sample_record.cpp:55-77](src/melodee/shell/sample_record.cpp); [shell/sample_files.cpp:380-393](src/melodee/shell/sample_files.cpp) |
| Record, Push | First empty pad from A01 (`next_empty_pad(127)`) | n/a | [shell/sample_record.cpp:203-211](src/melodee/shell/sample_record.cpp) |
| Record, cut taps during a take | Each pad tapped (up to 16) | Replaced, fresh | [shell/sample_record.cpp:192-200](src/melodee/shell/sample_record.cpp) |
| Audio Recall | `next_empty_pad(last_pad)` (stock: first empty from A01) | n/a | [shell/sample_record.cpp:229](src/melodee/shell/sample_record.cpp) |
| Resample (SHIFT + Pad 11, then pad) | The pad tapped; empty pads pulse | Replaced with `PadSound {}` | [shell/render.cpp:39-56](src/melodee/shell/render.cpp); [shell/sample_files.cpp:320-333](src/melodee/shell/sample_files.cpp); [shell/pad_lights.cpp:680-686](src/melodee/shell/pad_lights.cpp) |
| Chop TO PADS | First empty pad from pad 1 of the sheet's bank (opens on the bank of the kit's first empty pad; PAD BANK steps it), no wrap past H16 | skipped | [shell/slices_to_pads.h:11-22](src/melodee/shell/slices_to_pads.h); [pages/chop_page.cpp:450-454](src/melodee/pages/chop_page.cpp) |
| Chop Extract (SHIFT + B1 / SHIFT + ERASE) | Next empty after the chopped pad | n/a, fresh pad | [shell/sample_files.cpp:348-356](src/melodee/shell/sample_files.cpp) |
| Stems | Next 4 empty pads after the sample's pad, wrapping; the sheet names them first | n/a; each gets the source pad's settings | [shell/stems_room.h:16-21](src/melodee/shell/stems_room.h); [shell/stems_jobs.cpp:195-198](src/melodee/shell/stems_jobs.cpp); [docs/guide/kits-and-sampling.md:752-756](docs/guide/kits-and-sampling.md) |
| Trim Sample (SHIFT + Pad 13), Flatten, Normalize | Same pad (Flatten: new file on the same pad; Normalize: a gain on the same pad) | in place | [shell/sample_files.cpp:107-125, 332-347](src/melodee/shell/sample_files.cpp); [shell/flatten_jobs.cpp:3-13](src/melodee/shell/flatten_jobs.cpp); [shell/sample_mode.cpp:338-358](src/melodee/shell/sample_mode.cpp) |
| Looper commit to a kit | `next_empty_pad(last_pad)` | n/a | [shell/looper_files.cpp:47](src/melodee/shell/looper_files.cpp) |
| AUTO SAMPLE (plug-in/MIDI → keygroup) | First empty **track**, made a KEYGROUP track; with none, the program is only saved | n/a | [shell/auto_sample.cpp:220-232, 319](src/melodee/shell/auto_sample.cpp) |
| Load Bank (one bank) / LOAD KIT | Bank in view / the bank cards | Whole bank replaced (LOAD KIT shows red cards) | [shell/project_jobs.cpp:161-175](src/melodee/shell/project_jobs.cpp); [docs/guide/kits-and-sampling.md:398, 427](docs/guide/kits-and-sampling.md) |
| New kit from the track carousel | `last_pad = 0` (A01) | n/a | [shell/new_track.cpp:120-121](src/melodee/shell/new_track.cpp) |

- Docs use "next empty pad" and "first empty pad" without saying where the search starts. Browser SHIFT + pad says "the next empty pad"; Record says "push the encoder to record onto the first empty pad"; Recall says "the next empty pad". — [docs/guide/kits-and-sampling.md:175, 667, 709](docs/guide/kits-and-sampling.md)
- History: "each sample-placing job picks its pad by a different rule; browser shows no target pad" was found in the 2026-11-15 audit. The header target `→ A09` was built in 463f8f2; the rule itself was not unified. — Memory `melodee-ux-audit-2026-11-15.md` lines 10, 16
- History: the 2026-11-11 ease proposal 3, "the browser shows → A06 and K1 picks the pad silently", was never picked. K1 is still JUMP. — Memory `melodee-ux-audit-2026-11-15.md` line 104; [shell/bindings.cpp:1462-1468](src/melodee/shell/bindings.cpp)

### Inferences
- Candidate rule (reuses `next_empty_pad`): every "lands somewhere new" job (SHIFT + pad, Record Push, Recall, Extract, Stems, Looper commit, TO PADS) starts from one origin. Record Push (from A01) and TO PADS (from a bank's pad 1, no wrap) are the outliers. TO PADS's bank pick is deliberate (ec9c2a3, a user request), so the open question is only Record Push vs Recall.
- Overwriting a filled pad differs. Browser Push keeps the old pad's settings; Record and Resample onto the same filled pad wipe them, with no question and no notice that the pad was filled. One rule for "filled pad" behaviour would remove a surprise. Undo covers it today.
- Issue 150 makes pad meaning depend on whether the trim view is up. In the list, a pad plays its own sound and silently sets the target. In the trim view, it plays the file and sets the target. This is consistent about the target but not about what is heard.

### Gaps
- Not checked by running: whether the Record page shows the target pad before arming. Code shows the pad pill only once `rec_pad >= 0` ([pages/record_page.cpp:36](src/melodee/pages/record_page.cpp)).

## Q3. Overlaps between the sampling pages (the same job in two places)

### Takeaway
The main overlaps are these:
- Two full sets of pad-edit pages: Stage's kit pages and the old standalone "sampler pages".
- Two input pages: Record and Input Config.
- Five region-to-file jobs, each with its own key, folder and naming.
- Two trims (browser and TRIM) with different knob maps.
- Two places that set the kit's Warp/Follow mode.
- The name STEMS used for two different features.

Several listed pages are not sampling pages at all: Edit, Pad FX (Punch), Flex Beat and Mod.

### Cited Findings
- **Stage kit pages vs the sampler pages.** `stage_kit_page()` maps each Stage kit page to a standalone PageId (PadMix, PadPage = Tune, PlayPage, EnvelopePage, PadFilterPage, FilterEnvPage, FollowPage, CloudPage, FilterPage = Kit filter, LayersPage), and the two share bindings and undo scope. — [shell/stage_map.h:138-153](src/melodee/shell/stage_map.h); [shell/sampler_map.h:14-41](src/melodee/shell/sampler_map.h); [pages/sampler_pages.cpp:53-59](src/melodee/pages/sampler_pages.cpp); [pages/pad_mix_page.cpp](src/melodee/pages/pad_mix_page.cpp), [pages/pad_filter_page.cpp](src/melodee/pages/pad_filter_page.cpp), [pages/filter_env_page.cpp](src/melodee/pages/filter_env_page.cpp)
- The only runtime `open()` of a standalone sampler page is the Pads page's Push (→ PadMix with the page map) ([pages/pads_page.cpp:69-74](src/melodee/pages/pads_page.cpp)). `PageId::Pads` is never set as `ui.page` outside `tools.cpp` (screenshots). `Context::open` is the only writer of `ui.page` ([shell/context.cpp:414](src/melodee/shell/context.cpp)), and Trim redirects to Stage ([shell/context.cpp:387-390](src/melodee/shell/context.cpp)). Holding SAMPLE shows Pads as an overlay, but Push goes to `page_spec(ui.page)` ([shell/shell.cpp:355-360](src/melodee/shell/shell.cpp); [shell/sample_mode.h:32-38](src/melodee/shell/sample_mode.h)). No other opener was found in `shell/` (grep).
- These standalone pages hold the row-2 cards Stage lacks: Amp Env sustain, Filt Env sustain, Play row 2 (Note On, reverse, loop). — [shell/bindings.cpp:703-714, 1440](src/melodee/shell/bindings.cpp)
- **Record vs Input Config.** Both bind K1 source, K2 length, K3 threshold and SHIFT + K3 gain, and both have B1 MONITOR. Input Config adds B2 INPUT FX; Record adds pads, Push and B3 PRINT. Record's B2 opens Input Config. — [shell/bindings.cpp:990, 1398](src/melodee/shell/bindings.cpp); [pages/input_config_page.cpp:3-13](src/melodee/pages/input_config_page.cpp); [pages/record_page.cpp:9-11, 136-140](src/melodee/pages/record_page.cpp)
- **Region-to-file jobs:**
  - Trim Sample (SHIFT + Pad 13): file in `Samples/Edits`, auto-named, pad set to the whole new file. [shell/sample_files.cpp:107-125](src/melodee/shell/sample_files.cpp); [shell/shift_pads.cpp:40-43](src/melodee/shell/shift_pads.cpp)
  - Save Sample (SHIFT + SAMPLE SELECT off the browser): always asks for a name, saves into `Melodee/Samples`, pad unchanged. [shell/context.cpp:1476-1491](src/melodee/shell/context.cpp); [shell/sample_files.cpp:156-168](src/melodee/shell/sample_files.cpp) (`save_sample_as`)
  - Extract (Chop SHIFT + B1 or SHIFT + ERASE): slice to `Samples/Edits`, onto the next empty pad. [docs/guide/kits-and-sampling.md:452](docs/guide/kits-and-sampling.md)
  - Flatten (SHIFT + B1 on Pad EFFECTS, or MENU on that page): pad with its effects to `Samples/Flattened`, same pad. [shell/flatten_jobs.cpp:3-13](src/melodee/shell/flatten_jobs.cpp); [shell/menu.h:162-164](src/melodee/shell/menu.h)
  - Normalize (SHIFT + B2 on TRIM): in Melodee a gain on the pad, no file; in stock a new file. [shell/sample_mode.cpp:338-358](src/melodee/shell/sample_mode.cpp)
- **Two trims with different knobs.** The browser trim view has K1 = JUMP, K2 = START, K3 = END ([shell/browse_trim.h:44-53](src/melodee/shell/browse_trim.h); [shell/bindings.cpp:1462-1468](src/melodee/shell/bindings.cpp)). TRIM has K1 = start, K2 = end, K3 = loop point ([shell/bindings.cpp:658-675](src/melodee/shell/bindings.cpp)). Zoom is SHIFT + K on both.
- **Tempo fit.** Per pad: TUNE K3 Warp (Off, 50-200 %, Seq) and SHIFT + K3 # Beats. Per kit: FOLLOW page (K1 on, K2 mode Beats/Tones/Tape = `sampler::FollowHow`, K3 pitch). SHIFT + Pad 15 sets the same `FollowHow` param, called "Time stretch / Pitch". So one value has two controls with two vocabularies. — [shell/bindings.cpp:677-678, 698-701](src/melodee/shell/bindings.cpp); [shell/sample_mode.cpp:362-373](src/melodee/shell/sample_mode.cpp); [docs/guide/kits-and-sampling.md:94-96, 121-124, 855](docs/guide/kits-and-sampling.md)
- Follow skips pads with no steady beat (issue 43); Warp Seq or # Beats forces a tempo. — [shell/context.cpp:2472-2492](src/melodee/shell/context.cpp)
- **Pitch, level and pan in three places:** TUNE/MIX on Stage, Pads held (K1 pitch, K2 level, K3 pan), and 16 Levels Tune/Velocity. — [shell/bindings.cpp:1372-1377](src/melodee/shell/bindings.cpp); [docs/guide/kits-and-sampling.md:763-788](docs/guide/kits-and-sampling.md)
- **Reverse in three places:** SHIFT + LOOP (pad), SHIFT + LOOP on Chop (the slice in hand, [shell/context.cpp:2815](src/melodee/shell/context.cpp)), and the PLAY row-2 card on the unreachable sampler page.
- **Instrument files load two ways.** An .sfz/.xpm loads onto a kit pad (TRIM becomes ZONES, no LAYERS) or as a KEYGROUP track. Their Stage layouts differ: the kit has FILTER/FILT ENV on B3, the keygroup has them on B1 (TRIM, TUNE, AMP ENV, FILTER, FILT ENV) and the track MIX on B3. — [core/src/melodee/engine/engine_info.cpp:136-141, 155-157](core/src/melodee/engine/engine_info.cpp); [docs/guide/kits-and-sampling.md:263-311](docs/guide/kits-and-sampling.md)
- **Name clash.** "STEMS" is sample separation (TRIM SHIFT + B3, `Samples/Stems`) and also Song export (`Melodee/Stems/<name>/`). — [docs/guide/kits-and-sampling.md:730-761](docs/guide/kits-and-sampling.md); [docs/guide/song.md:165-196](docs/guide/song.md); [pages/song_page.cpp:255](src/melodee/pages/song_page.cpp)
- **Shift + SAMPLE SELECT has four jobs by context:** star on Sounds, SAVE BANK on the kit browser, Save Sample on a kit elsewhere, Save sound on a synth. The browser's own star is SHIFT + B3. — [shell/shell.cpp:541-546](src/melodee/shell/shell.cpp); [pages/samples_page.cpp:534-538](src/melodee/pages/samples_page.cpp)
- **Not sampling pages:** `edit_page` is the synth Edit (Push on Keys) ([pages/edit_page.cpp:3-9](src/melodee/pages/edit_page.cpp)). `punch_page` is Pad FX performance punches ([pages/punch_page.cpp:3-21](src/melodee/pages/punch_page.cpp)). `flex_beat_page` is master time effects ([pages/flex_beat_page.cpp:3-9](src/melodee/pages/flex_beat_page.cpp)). `mod_page` is modulators and macros ([pages/mod_page.cpp:3-16](src/melodee/pages/mod_page.cpp)). `sounds_page` is the synth engine sound list (on a kit, SAMPLE SELECT opens Samples instead; [pages/sounds_page.cpp:3-8](src/melodee/pages/sounds_page.cpp); [shell/shell.cpp:549-553](src/melodee/shell/shell.cpp)). The one overlap with sampling: Flatten lives on the Pad EFFECTS chain page, not with the other bounce jobs.

### Inferences
- Candidate (reuse, no rewrite): put the Amp Env / Filt Env row-2 cards on Stage. Stage CLOUD already uses SHIFT + K for its second row ([shell/bindings.cpp:722-745](src/melodee/shell/bindings.cpp)), and SHIFT + K1/K3 on AMP ENV are unbound. After that the standalone sampler pages (and the Pads page Push) could be retired as dead paths. This needs a check against the Purist profile, which uses `stock_kit_cards`.
- Candidate: give the browser trim the TRIM knob map (start, end) to match. That conflicts with K1 = JUMP; one option is to make the first START/END turn move JUMP off K1 while the trim view is up. This needs a pick.
- Candidate: name the region-to-file jobs by one rule (auto-named into `Samples/Edits`, as Trim Sample and Extract do). Save Sample is then the only one that asks for a name.
- Input Config could become Record's B2 sheet only, since B2 INPUT FX is the one thing it adds. It is kept as a page today because the printed SHIFT + SAMPLE opens it.

### Gaps
- Whether the Purist (stock) build needs the standalone sampler pages was not traced (`app_profile` `stock_sample_mode` paths use Stage with `stock_kit_cards`, [shell/bindings.cpp:799-803](src/melodee/shell/bindings.cpp)).

## Q4. Where the player must confirm, name or pick from a list where a default would do

### Takeaway
Melodee mostly acts first and relies on undo. The extra steps are: Save Sample's forced Name sheet, the always-shown sheets (LOAD KIT for any drum program, the TO PADS play-mode cards, the STEMS sheet), the two-step new-track carousel, and Rechop asking once per visit. Recording or loading over a filled pad never asks.

### Cited Findings
- Save Sample always opens the Name sheet, even though it pre-fills the sample's name. Trim Sample, Extract, Stems, Recall, takes and Flatten all name files themselves. — [shell/context.cpp:1476-1491](src/melodee/shell/context.cpp); [shell/sample_files.cpp:107-125](src/melodee/shell/sample_files.cpp); [shell/flatten_jobs.cpp:3-13](src/melodee/shell/flatten_jobs.cpp)
- SAVE BANK: sheet → SAVE card → Name sheet. With one filled bank it goes straight to the name. — [docs/guide/kits-and-sampling.md:371-385](docs/guide/kits-and-sampling.md); Memory `melodee-multi-bank-save.md`
- LOAD KIT opens for every drum program loaded on a kit track (`kit_ask`), including onto an empty kit. Its default (LOAD, the first filled bank into the bank in view) is one Push. — [shell/project_jobs.cpp:46-71](src/melodee/shell/project_jobs.cpp). History: built 9f4fdc2 (2026-11-17) after the 11-15 audit found "Push on an .xpm drum program replaces the kit with no question" (Memory `melodee-mpc-keygroups.md`, `melodee-ux-audit-2026-11-15.md` line 10).
- TO PADS always shows POLY/MONO/THRU/KIT plus PATTERN. It opens on the last choice, so it is one Push. — [pages/chop_page.cpp:393-405, 450-454](src/melodee/pages/chop_page.cpp)
- STEMS: sheet + SEPARATE (B3 or Push); BEST on by default. — [pages/stems_page.cpp:3-12](src/melodee/pages/stems_page.cpp)
- Rechop? asks once per Chop visit when recorded slice notes would change sound. — [docs/guide/kits-and-sampling.md:632-637](docs/guide/kits-and-sampling.md); [shell/sample_mode.cpp:130](src/melodee/shell/sample_mode.cpp)
- ERASE on a browser file asks (B3 DELETE / B1 CANCEL). — [docs/guide/kits-and-sampling.md:176](docs/guide/kits-and-sampling.md)
- New kit: type (Drum) then source (Samples/Kit/Record). The source carousel opens on Samples. — [shell/new_track.h](src/melodee/shell/new_track.h) `type_sources`
- With no question: record onto a filled pad ([shell/sample_record.cpp:55-77](src/melodee/shell/sample_record.cpp)), browser Push onto a filled pad (settings kept, notice only), one-bank `.mldb` replacing a bank ([shell/project_jobs.cpp:161-175](src/melodee/shell/project_jobs.cpp)), LOAD KIT WHOLE KIT (cards in red). The full `Ask` list has no question for any of these. — [shell/ui_state.h:568](src/melodee/shell/ui_state.h)
- Resample asks for a pad every time (SHIFT + Pad 11, then a pad); there is no default target. — [shell/render.cpp:39-56](src/melodee/shell/render.cpp)
- Rejected or kept by Kerem: auto-chop default type "Chop remembers the chop mode used last" was picked over "Chop starts on Auto" (2026-11-18, built d45348d). A B2 TAP for Manual chop was called "not a useful feature"; the walking red pad is "a golden feature". — Memory `melodee-ux-audit-2026-11-15.md` lines 86-90; `melodee-chop-overhaul.md` (Round 2, 2026-11-17)

### Inferences
- Lowest-risk cuts: give Save Sample the auto-naming of Trim Sample (rename later), and skip LOAD KIT on an empty kit (load WHOLE KIT, undoable). Both follow the existing "act, then undo" pattern. They need Kerem's pick, since LOAD KIT was asked for.
- TO PADS could lay with the last choice on B3 directly and keep the cards on a hold or second press. Before building, check this against "keys not list sheets" and the 2026-11-29 bank-pick request (ec9c2a3).

### Gaps
- Default Name-sheet behaviour (whether B3 saves the pre-filled name at once) was not traced in `name_sheet.cpp`.

## Q5. Missing or unclear warnings, notices and state

### Takeaway
The worst missing state is the target pad of the "empty pad" jobs, which is not shown before they act. Pad lights under SHIFT on the browser show the wrong jobs. CHOP on an empty pad does nothing and says nothing. Chop's B1 is labelled CANCEL but discards nothing. Chop edits are written back into the WAV file.

### Cited Findings
- On the browser, SHIFT + pad loads onto the next empty pad ([shell/shell.cpp:876](src/melodee/shell/shell.cpp); [pages/samples_page.cpp:545-561](src/melodee/pages/samples_page.cpp)). But with SHIFT held, the pads light the printed SHIFT + pad jobs. `shift_look` has no Samples case, even though `pad_context.h` says "on Samples, the next empty pad". — [shell/pad_lights.cpp:781-786](src/melodee/shell/pad_lights.cpp); [shell/pad_context.h:28, 60](src/melodee/shell/pad_context.h)
- The browser header shows only the Push target (`→ A09`, the last pad), not where SHIFT + pad will land. — [pages/samples_page.cpp:187-192](src/melodee/pages/samples_page.cpp)
- The Record page shows the take's pad only once armed. Before that, pads light filled = pad hue, empty = faint track colour, with no mark on the pad Push would use. — [pages/record_page.cpp:36](src/melodee/pages/record_page.cpp); [shell/pad_lights.cpp:666-679](src/melodee/shell/pad_lights.cpp)
- Audio Recall tells its pad only after the fact (notice). — [shell/sample_record.cpp:243-244](src/melodee/shell/sample_record.cpp)
- CHOP on an empty pad or a non-kit track returns with no notice. The CHOP key is dark there. — [shell/sample_mode.cpp:115](src/melodee/shell/sample_mode.cpp); [shell/button_jobs.cpp:34](src/melodee/shell/button_jobs.cpp). The MENU comment says Chop "says why not" ([shell/menu.cpp:50](src/melodee/shell/menu.cpp)), which this path does not do.
- Chop's B1 is labelled CANCEL but is `c.back()`. Cuts already made stay and are written into the sample's WAV, which other projects using the file then see. — [pages/chop_page.cpp:140, 446](src/melodee/pages/chop_page.cpp); [shell/sample_mode.cpp:119](src/melodee/shell/sample_mode.cpp); [docs/guide/kits-and-sampling.md:449, 643-653](docs/guide/kits-and-sampling.md)
- Recording or resampling over a filled pad drops its settings with no notice that the pad was filled. Browser Push says "settings kept". — [shell/sample_files.cpp:240, 380-393](src/melodee/shell/sample_files.cpp)
- Memory full: a short sample is not loaded, the pad stays silent and "Memory full" shows. — [docs/guide/kits-and-sampling.md:5-9](docs/guide/kits-and-sampling.md)
- AUTO SAMPLE with no empty track warns at start ("the program is only saved") and saves to `Keygroups/` only. It cannot land on a kit pad. — [shell/auto_sample.cpp:314-322, 226-229](src/melodee/shell/auto_sample.cpp)
- The empty-pad TRIM shows two ways in (SAMPLE SELECT, SAMPLE RECORD). — [pages/stage_page.cpp:511-516](src/melodee/pages/stage_page.cpp)
- The Record page's elapsed time and bar grid use a literal 44100 ([pages/record_page.cpp:56, 59](src/melodee/pages/record_page.cpp)). The model rate is `dsp::model_rate = 44100` ([core/src/melodee/engine/dsp.h:23](core/src/melodee/engine/dsp.h)), so this is a literal where the constant exists, not a wrong value. `render.cpp` does the same ([shell/render.cpp:59-66](src/melodee/shell/render.cpp)).
- Autosave: the Record page and a Manual chop take count as "editing" and hold off the background save. — [shell/lights.cpp:84](src/melodee/shell/lights.cpp)
- History: "no unsaved sign outside Project/Exit" was found in the 2026-11-15 audit. No change seen in the sampling pages. — Memory `melodee-ux-audit-2026-11-15.md` line 10

### Inferences
- Candidate (reuses `resample_look`'s pulse): while SHIFT is held on the browser, and while Record is idle, light the one pad the job would fill. This answers "which pad?" without a new screen, which fits "one job per page" and "no text walls".
- Candidate: a notice on CHOP with an empty pad ("Chop: no sample"), the same text style as `kit_pad()` in [shell/sample_mode.cpp:20-23](src/melodee/shell/sample_mode.cpp).
- Candidate: relabel Chop B1 BACK, since nothing is cancelled. Or make it a real cancel; that changes data rules, so ask first.

### Gaps
- How 0.13.0's per-project sample copies ([CHANGELOG.md](CHANGELOG.md) 0.13.0 "A project keeps its own copies") interact with Chop writing slices into the WAV (project copy or original) was not traced. That belongs to the files researcher.
- Built-but-unchecked items that bear on this area (from memory; status not in code): per-slice reverse "MPC check owed"; multi-bank save "MPC check owed"; tuner (1ffbbb74) "MPC check owed"; stems "by-ear check owed". — Memory `melodee-chop-slice-recording.md`, `melodee-multi-bank-save.md`, `melodee-sample-root.md`, `melodee-stems.md`
- Proposed and not built (still open in memory): "Loops in time": browser rows with BPM, PREVIEW warped to the project tempo, load with Warp Seq (roadmap 2026-11-19, item 3, "Next"). No BPM in `samples_page.cpp` (grep). — Memory `melodee-ux-audit-2026-11-15.md` line 121
