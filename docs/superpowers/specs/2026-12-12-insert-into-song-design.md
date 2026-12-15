# Insert into Song, copy a part (issue 129)

Short design, 2026-12-12. Approved by Kerem the same day.

## Why

Building Intro, Verse, Hook and Outro by hand in Song means placing each
track's pattern as a clip of its own. The issue's author wants to work in
whole parts of a song without performing them live.

Of the issue's four wishes, export and named markers exist already. This
design covers the other two: a whole sequence into Song, and copying a part
without setting LOOP first.

## What it does

### Insert into song

1. On Sequences, a pad picks the sequence, as today.
2. Hold the encoder: the Menu's HERE list has **INSERT INTO SONG** first.
   Push it.
3. Song opens with the sequence in hand and the cursor at the song's end.
4. The encoder and Minus / Plus move the cursor. A push, or **B3 PLACE**,
   places the sequence at the cursor. The cursor goes to its end, so another
   push places it again.
5. **ERASE**, **B1 CANCEL** or leaving Song puts it down.

The header shows what is in hand: `VERSE · 4 BARS`, or `SEQ 3 · 4 BARS`
without a name.

### Copy a part

1. On Song, hold the encoder: the Menu's HERE list has **COPY PART**. Push it.
2. The part under the cursor is in hand, on all tracks: from the marker at or
   before the cursor to the next marker. Before the first marker it starts at
   bar 1; after the last it ends with the song. A song without markers is one
   part.
3. It is placed the same way as a sequence. The cursor stays where it is, as
   after copying a LOOP range.

## Rules

- Placing makes room on every track: what is at the cursor and after it moves
  on, markers and tempo points too. Nothing is overwritten.
- Each placing is one undo step.
- A sequence is as long as its longest pattern with notes, at its track's
  speed, rounded up to a whole bar. Shorter patterns repeat.
- Each track the sequence keeps a pattern with notes for gets one clip. A
  track it keeps off, keeps nothing for, or keeps an empty pattern for gets
  none. A track muted in the sequence gets a muted clip.
- Clips play the same patterns as the sequence: an edit to a pattern is heard
  in both. **OWN PATTERN** separates a clip, as today.
- The sequence's name, or SEQ and its number, becomes a marker at its first
  bar. Placed right after itself, it gets no second marker. With all 16
  markers used, the clips are placed without one.
- A sequence with its own tempo sets that tempo at its first bar when the song
  would play another there. What comes after keeps the tempo it had.
- A copied part brings its markers and tempo changes, under the same rules.
- With no room (256 clips, 999 bars) nothing changes: **Song full**.
- A sequence with no notes does not open Song: **SEQ 5 empty**.
- Marker names that would run into the next marker are shortened, as names on
  Sequences are. Sequences bring markers close together.

## What changes for existing use

Copying a LOOP range uses the same "in hand" state. There too, B1 becomes
CANCEL and B3 PLACE puts down the copied bars instead of a single clip. With
all tracks shown, a copied LOOP range now brings its markers and tempo changes.

## Not included

- Sequences Off in Settings: there is no Sequences page, so no insert.
- Song punches are neither copied nor moved, as today.
- The Move's own Song screen.
- Copying several parts in one go: LOOP does that.

## Approaches

| Approach | Trade-off |
| --- | --- |
| **The Menu on Sequences, then place it in Song** (picked by Kerem) | The sequence is picked where the sequences are, and the result is seen as it lands. SEQ goes back for the next part. |
| The Menu adds it at the song's end, staying on Sequences | Fewest presses, but the result is not seen and the middle of a song needs another way. |
| All-tracks view: K2 picks a sequence, B3 places it | No new place to look, but a second way to pick sequences, by knob. |
| Hold SEQ and tap pads on Song | Fastest, but hidden, and it changes what those pads launch. |

For the copy, Kerem picked the Menu on Song over leaving it out.

## Left to the builder

The placing logic is pure (beside `shell/song_range.h`) and host-tested:
lengths, mutes, markers, tempo before and after, limits, undo. The in-hand
state extends `UiState::Copying::Bars` and `Context::song_section`.
