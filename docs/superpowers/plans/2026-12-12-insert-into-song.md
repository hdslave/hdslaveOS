# Insert into Song, copy a part: Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Place a whole sequence into Song from the Menu on Sequences, and copy a song part from the Menu on Song.

**Architecture:** Both fill the section that LOOP copying already keeps (`Context::song_section`, `UiState::Copying::Bars`), and one function places it. Building and placing sections is pure and host-tested; the menu, keys and page only call it.

**Tech Stack:** C++17, JUCE drawing, the host tests in `tests/melodee.cpp`.

**Spec:** `docs/superpowers/specs/2026-12-12-insert-into-song-design.md`

## Global Constraints

- Work in this checkout on `main`. No worktree, no push, no GitHub writes, no SSH to the MPC, no Docker.
- Commit subject line only: no body, no trailers, no attribution. Stage files by name, never `git add -A` or `-u`. Never bypass the pre-commit hook.
- New source files start with the SPDX line and `// Copyright (C) 2026 Kerem Kilic (Ellic Studio)`, as their neighbours do.
- App code only: no change in `core/`, `base/` or `sdk/`.
- Notices: a glyph and at most three words, in the style of the ones around them.
- Limits: 256 clips, 999 bars, 16 markers, 64 tempo points, marker names of 11 characters.
- Placing is all or nothing: when clips or bars do not fit, the song is unchanged and the notice is `Song full`.

Tests, from the repository's top folder (`S` is the session scratchpad the controller names):

```bash
python3 $S/snap_run.py $PWD $S/f129 && (ulimit -s 65520; $S/f129/melodee | tail -5)
```

Passing output ends with `melodee ok`.

## Review Focus

- A sequence placed in the middle of a named part: the bars after it belong to the old part again, so its name is put there (Task 1).
- The cursor at the song's end, where placing leaves it: COPY PART takes the last part, not nothing (Task 1).
- A tempo ramp across the place: the tempo after the section goes on as before (Task 1).
- All 16 markers or all 64 tempo points used: the clips are still placed (Task 1).
- A part put down by CANCEL, ERASE or leaving Song: the next push does not place it (Task 2).

---

### Task 1: Sections from sequences and parts, and placing them

**Files:**
- Create: `src/melodee/shell/song_parts.h`
- Modify: `src/melodee/shell/song_range.h` (`SongSection`, `song_copy_range`, `song_paste`)
- Modify: `src/melodee/shell/launch_place.h`, `src/melodee/shell/launch_at.cpp` (move `played_length` from the .cpp into the header, inline, unchanged)
- Modify: `src/melodee/pages/song_page.cpp` (callers only)
- Test: `tests/melodee.cpp`, a new `song_parts()` run beside `song_steps_mpc()`, and the existing `song_paste` calls

**Interfaces:**
- Produces, in `song_range.h`:
  - `SongSection` gains `std::vector<Marker> markers;` and `std::vector<TempoPoint> tempo;` (bars counted from the section's start) and `std::string name;`
  - `SongSection song_copy_range(const Song&, unsigned from, unsigned to, uint16_t lanes, unsigned base_tempo)`
  - `bool song_paste(Song&, const SongSection&, unsigned at, unsigned base_tempo)`; `base_tempo` is `Project::tempo`
- Produces, in `song_parts.h`:
  - `SongSection sequence_section(const Project&, const PatternBank&, unsigned n)`: empty when the sequence has no notes
  - `struct SongPart { unsigned from, to; std::string name; };` and `SongPart song_part_at(const Song&, unsigned cursor)`
  - `std::string sequence_name(const Project&, unsigned n)`: its name, or `SEQ 3`

Rules the tests pin:

- `sequence_section`: bars = the longest kept pattern with notes, by `played_length` at its track's speed, rounded up to `project.bar_ticks()`. One clip a track, bar 0, all the section's bars, `muted` from `scene_muted`. No clip for a track that is unused, off, kept nothing for, or on an empty pattern. Lanes `song_all_lanes`. A marker at 0 with `sequence_name`. A tempo point at 0, no ramp, when the scene has a tempo.
- `song_part_at`: from the last marker at or before the cursor (else 0) to `next_marker(cursor)`, else the song's length. `from == to` when there is nothing.
- `song_copy_range` on all lanes also takes the markers in the range and, when the song has tempo points, a point at 0 with the tempo in play at `from` followed by the points after `from` in the range. On one lane it takes neither.
- `song_paste` works on a copy of the song and assigns it on success. After the clips:
  - Markers: the section's marker at 0 is left out when the last marker before `at` has the same name. When a marker was placed, the song has clips after the section, no marker stood at `at`, and a marker came before it, that earlier name is put at `at + bars`. Markers that do not fit are left out.
  - Tempo, in every lane only (a one-lane paste leaves the tempo lane alone). `before` is the tempo the song played at `at`. A ramp is *cut* when the song's first point at or after `at` is a ramp.
    - No ramp cut: the section's point at 0 is left out only when the song, after making room, already plays that tempo at `at` and the section's next point is not a ramp. When a point was placed, the song has clips after the section and no point stands at `at + bars`, `before` is put there as a step.
    - Ramp cut: the bars before `at` ramp as they did, and what comes after the section goes on from `before`. `at + bars` gets `before` as a step, in place of a ramp point that moved there. When the section starts with no tempo or with `before`, `at` gets `before`, as a ramp (a step at bar 0), and the section holds it. When it starts with another tempo, that is a step at `at`, and the ramp ends on `at - 1` at the tempo it had there, when that bar is after the ramp's start.
    - The section's other points follow. When the points at the cut, the section's start and its end do not all fit in 64, no tempo point is placed and the clips still are. Later points of the section that do not fit are left out.
- `song_copy_range`: when a ramp is cut at `to`, the part's last bar also gets a ramp point with the tempo the song plays on that bar, when it is after the part's last point.

- [ ] **Step 1: Write the failing tests** in `song_parts()`, each a `CHECK` with exact values:

```cpp
// Sequence 3: T1 on A3 (2 bars), T2 on A5 (3 bars, muted there), T3 off, T4 on an empty pattern, T5 kept nothing for.
auto s = sequence_section(*project, *bank, 2);
CHECK(s.bars == 3 && s.lanes == song_all_lanes && s.name == "SEQ 3" && s.clips.size() == 2);
CHECK(s.clips[0].track == 0 && s.clips[0].pattern == 2 && s.clips[0].bars == 3 && !s.clips[0].muted);
CHECK(s.clips[1].track == 1 && s.clips[1].pattern == 4 && s.clips[1].muted);
CHECK(s.markers.size() == 1 && std::string(s.markers[0].name) == "SEQ 3" && s.tempo.empty());
CHECK(sequence_section(*project, *bank, 9).empty());
```

Then, one `CHECK` group each: T2 at double speed makes the 3-bar pattern count as 2 bars; 1.5 bars round up to 2; a named sequence with tempo 1400 placed at bar 0 of an empty song at 1200 gives a VERSE marker at 0, one tempo point, and no second marker or point when placed again at its end; the same placed between two clips puts 1200 back at its end; placed at bar 2 of a 4-bar INTRO puts INTRO at `2 + bars`; placed on HOOK's marker moves HOOK on and adds no extra marker; a ramp from 1200 at bar 0 to 1600 at bar 8 cut at bar 4 plays 1400 at the section's end; 16 markers used still places the clips; 256 clips used or past bar 999 returns false with the song's count, markers and tempo unchanged; `song_part_at` at a marker, between markers, before the first, at the song's length, and without markers; a part copied and placed brings its second marker and its tempo points; a one-lane copy brings neither.

- [ ] **Step 2: Run the tests.** Expected: compile errors naming `sequence_section`.
- [ ] **Step 3: Implement** to the signatures and rules above, and pass `c.project.tempo` at the callers in `song_page.cpp`.
- [ ] **Step 4: Run the tests.** Expected: `melodee ok`.
- [ ] **Step 5: Commit** as `feat(song): a sequence or a part as a section to place (issue 129)`.

### Task 2: The Menu, the keys and the Song page

**Files:**
- Modify: `src/melodee/shell/menu.h`, `src/melodee/shell/menu.cpp`, `src/melodee/pages/menu_sheet.cpp`
- Modify: `src/melodee/pages/song_page.cpp`, `src/melodee/pages/pages.h`, `src/melodee/shell/ui_state.h`
- Modify: `src/melodee/console/` only if its key names for Song need the two new labels
- Modify: `src/melodee/tools.cpp` (previews)
- Test: `tests/melodee.cpp`

**Interfaces:**
- Consumes: everything Task 1 produces.
- Produces: `MenuJob::SequenceToSong`, `MenuJob::SongCopyPart`; `void song_insert_sequence(Context&, unsigned n)` and `void song_copy_part(Context&)` in `pages.h`; `UiState::song_hand` (`char[12]`) and `UiState::song_hand_bars` (`uint16_t`), what the header names.

Behaviour:

- Menu on Sequences: `INSERT INTO SONG` is the first card, key line empty, icon `Icon::Flag`. Not listed under `stock_song()`.
- Menu on Song: page name `SONG`; `COPY PART`, key line empty, icon `Icon::Copy`; listed only when the song has a clip, outside EXPORT, JAMS and `stock_song()`.
- `song_insert_sequence`: an empty section gives the notice `SEQ 5 empty` (`Icon::Ban`) and stays on the page. Else Song opens, outside EXPORT and JAMS, the cursor on the song's length (at most the last bar) and in view, the section in hand.
- `song_copy_part`: the part at the cursor on all lanes, whatever view is on; the cursor stays. Nothing there: the notice `Nothing to copy`.
- Taking something in hand, LOOP copying too, gives the notice `Icon::Push`, `Places 4 bars` (`Places 1 bar`). It replaces `Pastes 4 bars`.
- In hand, without Shift: B1 `CANCEL` with `KeyIcon::Back`, B2 empty, B3 `PLACE`. B3 does what a push does. CANCEL puts it down with the notice ERASE gives there.
- The header's pill reads `VERSE · 4 BARS`, or `COPY · 4 BARS` without a name (a LOOP range, a part with no marker). In hand, the LOOP and SNAP pills give way to it. A name too wide is shortened with `short_name()`.
- Marker names on the timeline: each has the room up to the next marker in view (less 3 px), else up to the edge, and is shortened with `short_name()` at the same style and size.

- [ ] **Step 1: Write the failing tests**: the Menu on Sequences lists 7 cards, `SequenceToSong` first and CLEAR last; on Song it lists `SongCopyPart` alone with a clip, nothing without one, in EXPORT or in JAMS; `menu_page_name(PageId::Song)` is `SONG`. Where the tests can drive page presses without the shell, also: CANCEL, then push, places nothing. Update the counts the new card moves.
- [ ] **Step 2: Run the tests.** Expected: FAIL on the new checks.
- [ ] **Step 3: Implement** the behaviour above. Confirm by reading, and say in the report with file and line: each placing is one undo step; opening Song does not drop what is in hand; leaving Song does (`Shell::end_copy_away`).
- [ ] **Step 4: Add previews** `songinsert` (VERSE, 4 bars in hand, cursor at the end, three named markers two bars apart at zoom 16), `songinsertlong` (an 11-character name of W, 128 bars, all tracks, MIDI clock followed), `menusong` (the Menu on Song).
- [ ] **Step 5: Run the tests.** Expected: `melodee ok`. Syntax-check files the tests do not build with the repository's Mac check (`c++ -fsyntax-only`), where possible.
- [ ] **Step 6: Commit** as `feat(song): INSERT INTO SONG on Sequences, COPY PART on Song (issue 129)`.

### Task 3: Guide, changelog and website manual

**Files:**
- Modify: `docs/guide/song.md`, `docs/guide/sequencing.md`, `CHANGELOG.md` (0.15.0, Added)
- Modify: `../ellic-studio-website/src/content/manual/song.mdx`, `sequencing.mdx` (leave uncommitted with the rest of the 0.15.0 manual)
- Modify: `.local/release-notes-v0.15.0.md`

- [ ] **Step 1:** Guide: a section `Insert a sequence` in Song before `Sections`, COPY PART in `Sections`, the LOOP steps with the PLACE and CANCEL keys, and the Menu entry on Sequences.
- [ ] **Step 2:** The changelog item, the same text in the release notes with the issue link, and the manual.
- [ ] **Step 3:** In the site: `pnpm test` (0 failed) and `pnpm build`.
- [ ] **Step 4: Commit** the app's docs as `docs: a sequence into Song, copying a part (issue 129)`.

### Task 4: On the MPC, and the package (the controller)

- [ ] Build with the existing `melodee-builder` image; render `songinsert`, `songinsertlong`, `menusong`, `menuhere`, `song`: `text_issues=0 control_breaks=0`, and look at each picture.
- [ ] Deploy to RAM, then remake the 0.15.0 zip from the clean tree.
