# Tracks

Previous: [Basics](basics.md) · [Contents](../GUIDE.md) · Next: [Kits and sampling](kits-and-sampling.md)

## Select a track

Hold **PAD BANK** and press a pad. This works on any page. Pad 1 is track 1.
To see the tracks side by side, open the [mixer](mixer-and-effects.md#the-mixer):
its pads select tracks too.

While **PAD BANK** is held the pads are the tracks, and the screen stays on
the page you are on. Only the keys change: **TRACKS**, **MOVE** and
**COPY**. Holding **PAD BANK** never changes the bank; only a tap does.
**K1**–**K3** set the selected track's level, pan and send to bus A while
it is held, on any page.

- Press **B1** (**TRACKS**) to open the mixer on the tracks.
- Press **B2** (**MOVE**), then a track, then a pad to move the track there.
  A track already there swaps places with it. The track takes its sound,
  clips and mixer strip, and everything that refers to it: its Song
  clips, Looper sources, Knob FX tracks, sidechain keys, the Pad FX punches
  kept in any clip, and **MOD** and **MACRO** lanes.
- Press **B3** (**COPY**) or **SHIFT** + **ERASE**, then a track, then a pad
  to copy the track there.
- During a move or copy the screen shows the tracks. **B1** (**BACK**) steps
  back.
- Press **ERASE** + pad to clear that track (one undo).
- **SHIFT** + **−** (undo) after clearing a plug-in track, copying a track
  over it or removing a plug-in effect brings the plug-in back with its
  settings and preset as they were.
- Turn the encoder or press **−** / **+** to change the kit's bank.

![Moving a track](../images/screens/movetrack.png)

## Track colour

Each track has a colour: track 1 coral, track 2 amber and so on. You can
give a track another colour, for example a watery blue for a pad sound.

1. Select the track.
2. On the mixer, hold the encoder to open the Menu. Push **TRACK COLOUR**.
3. The pads light in the 16 colours. Press a pad, or turn the encoder, to
   pick a colour. The track shows it at once: on the screen, on the pads
   and on the fader light.
4. Press **B3** (**DONE**) or push the encoder to keep it. **B1** (**BACK**)
   keeps the colour the track had. **B2** (**DEFAULT**) gives the track the
   colour of its place again.

A track keeps its colour when you move or copy it, and when you clear it.
Its clips, Song clips and kit pads set to the track's colour take it too.
Undo puts the colour back. The project keeps it; older Melodee versions open
the project with each track in the colour of its place.

## Track speed

A track can play its clips slower or faster: ×1/64, ×1/32, ×1/16, ×1/8,
×¼, ×½, ×¾, ×1, ×1½, ×2 or ×4. Set it on Clips with **SHIFT** + **K3**
(**SPEED**). At ×1/64 one bar of the clip lasts 64 bars. The notes stay as
written. The Clips header and track list show the speed when it is not ×1.

## Track direction

A track can play its clips' steps forward (**FWD**), backward (**REV**) or
in a new order each pass (**RND**). Press **SHIFT** + **LOOP** on Clips to
step through them. A step is one step of the clip's Q; each note keeps its
place in its step and its length.

- **REV** plays the last step first.
- **RND** plays every step once a pass, in an order of its own each pass.
  The orders are the same each time the clip plays from the top.
- Motion and its locks follow the steps. A kit lane of its own length turns
  round on its own length.
- The editors' playhead shows the step that plays.
- An audio track plays forward.

The Clips header shows ◀ or a die beside the speed, and so does the
playing clip's cell.

## Make a new track

A new project has no tracks: it opens on track 1 with the track types.

Select an empty track with **PAD BANK** + pad (on the mixer, then push the
encoder), or press **SAMPLE** on an empty track. Stage shows the track types
as on the MPC: **Drum**, **Keygroup**, **Plugin**, **MIDI** and **Audio**. Turn the encoder to move along the
cards and push it to pick the card in the middle. Making a track is one undo
step.

![An empty track](../images/screens/stageemptytypes.png)

| Type | Push |
| --- | --- |
| **Drum** | Opens the Drum sources (below). |
| **Keygroup** | Makes a [keygroup track](instrument-and-midi-tracks.md#keygroup-tracks): one instrument or sample played across the keys. The Samples browser opens for it. **B1** (**CANCEL**) at the top of Samples leaves the track empty. |
| **Plugin** | Makes a plug-in track. The plug-in picker opens. The track stays empty until you pick a plug-in. |
| **MIDI** | Opens the MIDI ports (below). |
| **Audio** | Makes an [audio track](audio-tracks.md), which records the input into its clips. Stage opens on its **INPUT**. |

Drum and MIDI show their sources next. Push makes the card in the middle.
**B1** (**BACK**) goes back to the types.

![Drum sources](../images/screens/stageemptykit.png)

| Source | Makes |
| --- | --- |
| **DRUM** Card | A kit. The Samples browser opens for its first sample. **B1** (**CANCEL**) at the top of Samples leaves the track empty. |
| **DRUM** Empty | A kit with no samples. |
| **DRUM** Input | A kit. Sample Record opens to record its first sample. |
| **MIDI** Out jack | A MIDI track on the MIDI Out jack. |
| **MIDI** USB-C | A MIDI track on the USB-C port. |
| **MIDI** All USB | A MIDI track on every USB MIDI device. |

Until the track is made, the other buttons wait. **PLAY**, **STOP** and
**TAP TEMPO** still work, and **PAD BANK** + pad selects another track.
**SHIFT** + **Pad 16** opens Project and **SHIFT** + **Pad 8** opens
Settings, as printed. The [Menu](basics.md#the-menu) reaches them too.

On the types, **B1** (**CANCEL**) selects the nearest track that is not
empty. When every track is empty, **B1** has no job.

When you pick an empty track with a pad (on the mixer, with **PAD BANK**
held, or on a Song lane), Stage opens and, once the track is made, you go
back to the page you picked it on.

## Freeze a track

Freezing renders a track's clips to audio files (prints) on the card.
The frozen track plays the prints instead of its sound and its effect
chain. This saves CPU. The pads still play the sound live.

1. Select the track.
2. Press **SAMPLE RECORD** for Record, then **B3** (**PRINT**) to open the
   **PRINT** sheet.
3. The pads are the track's clips. Lit pads are printed. Tap a pad to
   leave its clip out or take it back. **B2** (**ALL**) lights every
   clip with notes. **−** / **+** change the bank of clips.
4. **K1** (**TAP**): **Post FX** prints the sound with its effect chain;
   **Pre FX** prints the sound alone, and the chain runs live.
5. **K2** (**TAIL**): **Loop** (the end wraps into the start), **Ring** (one
   pass and its tail) or **Cut** (one pass). Ring waits for repeats from built-in delays on pads and track inserts,
   including tempo-synced Echo. It also captures delayed sound from reverbs, modulation effects and Looper.
   For example, when Echo feeds a reverb, Ring waits through both effects. When a frozen clip repeats,
   its earlier tails keep playing over the new pass. Pad Limiter lookahead counts toward the wait.
   Freeze shares read-ahead between sounding prints so several tails can play together.
   If playback runs out of buffered audio, the screen shows **Frozen playback missed audio**.
   It also follows the tail each plug-in reports at the selected tap. A kit's recorded pad sends can ring out even when its track insert is silent.
   Ring goes on until the sound has died away, 30 seconds after the clip ends at most, and keeps 200 ms of trailing silence.
   A sound that does not die away (a drone, a delay that feeds itself, a plug-in that says its tail has no end, or that
   cannot say how long it is) stops after ten seconds. A tail that is stopped fades out over its last half second.
6. Press **B3** (**FREEZE**).

![The PRINT sheet](../images/screens/print.png)

Beside the pads two bars show the card and the CPU. **CARD**: the card's
used space, with the part the prints take in ice and their size in MB.
**CPU**: the track's load, with the part the freeze saves in ice and how
much that is (**−22 %**). While the prints
are made, **B1** (**CANCEL**) calls them off. The track plays live until the
prints are ready, then switches on a bar line. The first freeze after updating to 0.7.1-hdslave.7
regenerates prints made with the earlier renderer. Version 0.7.1-hdslave.8 also rebuilds Post FX prints
with a track Limiter whose lookahead starts at zero. Later freezes reuse matching files.
A print stays until you freeze its clip again:
opening the project, losing a sample or a plug-in, an export or another
sample rate never replaces one. Freezing a changed clip prints it only when
everything it needs is there. If not, the track keeps what it plays, and a
notice names what is missing (**T1 sample missing**, **T1 plug-in missing**).
Each new print is a file of its own, and the one before it goes when you
save: a project you leave without saving plays as you saved it.
A track you move takes its prints along and plays them as they are. Freeze it
again after a change of swing or tempo, as you would any other track.
A print that an earlier version made plays as it is until you freeze its clip
again. That first freeze prints the clip once more, changed or not: earlier
versions could leave out a sample that was missing, cut every tail off after
ten seconds, and left a reversed one shot with **WARP** silent for its first
sixteenth.
Prints of earlier versions and files of your own in the project's **Prints**
folder are never deleted.
Changing the selection reuses the clip starts already held in memory. If memory cannot hold
the requested starts, Freeze reports the error and keeps the previous selection playing. A first
freeze that fails leaves the track live. A track cannot record notes or Motion while
its freeze is pending. Cancel the request or unfreeze the track to resume recording.
A track frozen while you record keeps what you played up to then, as one undo step.

To freeze single clips, hold **SEQ** and press **SAMPLE RECORD**: each
clip pad freezes or thaws that clip. The prints are made when you let
go of **SEQ**. The other clips play live.

**SHIFT** + **B3** (**DEEP FREEZE**) freezes every clip with notes and
unloads the track's plug-ins after the new prints take over to save memory. Its pads then play
nothing. It works on the PRINT sheet and on a frozen track's Stage.
At the switch, every print must fit its clip's launch tempo, including when
an empty clip is selected. A print that starts playing at the switch must
also fit the tempo leading at that moment. If a print is incompatible, the
request is declined and the track keeps its previous playback state.
If a later tempo change makes the active print incompatible, its original
audio keeps playing at the recorded speed while the track reloads its plug-ins.
Once they're ready, the track plays live from its next clip pass at the new
tempo. If a plug-in fails to open, the print keeps playing and a notice explains
what happened. If the tempo returns to the print's tempo during thaw, playback
keeps running and rejoins the sequencer at a clip start when its audio is ready.

A plug-in with a sequencer or arpeggiator of its own can play with no notes
in the clip. When its **TRANSPORT** is on, you can light a clip
without notes and freeze it like any other. Its print holds one pass of the
clip as the plug-in plays it from the clip's start, so a sequence
longer than the clip, or one that changes from pass to pass, repeats
that pass. If the plug-in plays nothing there, the clip is left live.
Such clips are never lit for you, by **B2** (**ALL**) or by default. A
deep freeze takes the ones you lit on the sheet, or from Stage the ones
frozen.

While a print plays, and while a frozen track is stopped, its plug-in
hears the song as stopped, even when you play its pads. So it is not heard
under its own print, and it stops costing CPU. A plug-in that ends its
notes on Stop ends them there. When the track plays live again (a clip
without a print, or Unfreeze), the plug-in hears Play at the song's place,
as after Stop and Play.

A plug-in in the track's [MIDI FX](instrument-and-midi-tracks.md#midi-fx) can
play in a clip that has no notes. While such a plug-in is on, **ALL** and
**DEEP FREEZE** also take the clips without notes that the track uses: the one
it is on, and those in its clip chain, a scene or the song (a muted Song clip
does not count). When a deep-frozen track starts to use another such
clip later, Melodee prints it then. The clip is silent until its print is
ready.

MIDI tracks cannot be frozen yet: their sheet says **MIDI TRACKS** Later.

Level, pan, sends, mute and solo stay live on a frozen track. A kit's pad
sends are printed with it and still reach the buses. Stage and the Menu's
header show a snowflake on a frozen track; Stage shows the print of the
clip playing. Cards whose values the print holds are dim with a snowflake.

Changing anything a print is made of (the sound, a pad, the chain, a
frozen clip's notes, the **TRANSPORT** of a plug-in the print holds) asks
**Unfreeze track N?** first: **B3** (**UNFREEZE**) or **B1** (**CANCEL**). A deep-frozen track plays nothing
live, so a change to any of its clips asks, also to one without a print.
On other frozen tracks you can change a clip without a print: it plays
live. **SEQ RECORD** asks on every frozen track. If you arm it on another
track and then press **PLAY** on a frozen one, the clips play, Melodee asks,
and nothing is recorded.

A frozen track you move takes its prints along. Another track copied onto a
frozen one is printed again, and undo brings the first one's prints back. A deep-frozen
track takes all the clips that came. A MIDI track, or a kit with pads sent
to submixes, plays live there.

If a frozen track's prints are missing when the project opens (the **Prints**
folder was not copied with it), Melodee prints them again. When a sample or a
plug-in is missing too, the track plays live and stays frozen in the project:
the next time you open it with everything there, it is printed. When only some
prints are missing, the others play (**1 print missing**).

A print is made at the project's tempo and swing. After a tempo change the
clips of a frozen track play live, until you freeze them again or go back;
a new swing is heard on them once you freeze them again. At another sample
rate (**SETTINGS** > **AUDIO**) the clips are printed again beside the first
prints, which play when that rate is back.

To unfreeze, open the **PRINT** sheet and press **SHIFT** + **B1**
(**UNFREEZE**), or press **B3** (**UNFREEZE**) with no clip lit. A
deep-frozen track shows **THAWING** while its plug-ins load again; the
prints play meanwhile. The prints stay on the card. At the next freeze,
only clips you changed are printed again, and those whose print an earlier
version made.

---

Previous: [Basics](basics.md) · [Contents](../GUIDE.md) · Next: [Kits and sampling](kits-and-sampling.md)
