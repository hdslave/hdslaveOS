# Changelog

Changes in Melodee for the Akai MPC Sample. Install and update steps, and the notes of earlier versions, are on the [releases page](https://github.com/keremimo/melodee-sample/releases).

## 0.11.0 (2026-12-01)

### New

- **Screen Mirror on firmware 1.4.** With Settings > **SCREEN** > **Screen mirror** on, firmware 1.4 sends the MPC's screen over the USB-C network. Open **melodee.local/mirror** in a browser on the computer, or in OBS add a **Media Source** with `http://melodee.local:8090/stream.mjpg` as its input. The row shows **READY** or **LIVE** and the address. On firmware 1.3.0.12 the MPC is a USB camera, as before. See [Over the network](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/settings.md#over-the-network-firmware-14).
- **Sample Plugin SDK.** The formats for a plug-in's own screen, companion screens and page files now have their own MIT repository, [sample-plugin-sdk](https://github.com/keremimo/sample-plugin-sdk): the headers, a host library other apps on the MPC Sample can use, Screen Example, and a preview tool that draws a screen on a Mac or Linux computer. Melodee loads plug-ins and screens built against the SDK (`sample.screen/1`, `sampleScreen`, `sample_companion_entry`) and those built against Melodee's earlier header. Page files can be named `sample-pages.json` as well as `melodee-pages.json`. Plug-ins and screens you have work as before.

### Faster

- **The Expansions folder lists at once.** Each expansion's maker, program counts and cover fill in after.
- **Folders of MPC 3 kits list sooner.** Melodee reads only the start of each `.xty` or `.xtd` kit, and does not open files that are not MPC programs.

### Fixed

- **Firmware 1.4: a moving play head no longer tears** on the screen.
- **Firmware 1.4 with Developer Mode: the USB-C network and melodee.local stay up.** They were lost when Melodee set up its USB audio. melodee.local also answers when the MPC gets its network address after Melodee has started.
- **MPC Sample projects from firmware 1.4: Note On pads.** A pad on Note On in the stock app opens with **NOTE ON** on. It opened as a one-shot pad.
- **MPC Sample projects keep more.** A project opened in Melodee keeps its pads' **PAD LINK** and **OFFSET**, and notes recorded with 16 Levels Tune play at their tuned pitch.
- **Fine Tune past ±50 cents.** A pad from an MPC Sample project with Fine Tune past ±50 cents (the stock app goes to ±90) keeps its tuning, also through saves. It was cut to ±50. **FINE** still turns within ±50.
- **Presets in `.xpl` files** with the plug-in's ID written as a decimal number, as inMusic's MPC plug-in SDK writes them, show only for their own plug-in. They showed for every plug-in.

## 0.10.8 (2026-11-30)

### New

- **Expansion covers.** In `Samples/Expansions` the sample browser shows one expansion at a time: its cover, its name, its maker, and how many kits (pads icon) and keygroups (keyboard icon) it holds. Turn the encoder to go through them and push it to open one; an expansion without a picture shows its initials. Inside an expansion, a band of its cover runs over the list. With the cursor on an `.xpn`, a sheet under its row shows its cover, name, maker, programs and size before you install it. The cover also shows on **LOAD KIT**, beside a keygroup's facts on **ZONES**, and on the rows of **STARRED** and **RECENT**. Covers come from the picture an expansion's `Expansion.xml` names, any picture at its top, a picture named `cover`, `folder` or `artwork` in any folder, or a DecentSampler preset's background. See [Expansions and covers](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/kits-and-sampling.md#expansions-and-covers).
- **Keygroups first on a keygroup track.** On a **KEYGROUP** track the browser lists the expansions that hold keygroups first, and in a folder keygroup programs before kits. On any other track kits come first. Melodee reads each program to tell a kit from a keygroup.
- **Screensaver art.** Settings > **SCREEN** > **Screensaver art**: **Logo**, or **Cover**, the cover of the selected track's kit or keygroup. A track without a cover shows the logo. See [Screensaver](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/settings.md#screensaver).
- **Recall length.** Settings > **SAMPLING** > **Recall length**: 25 s, 1, 2 or 4 min, how far back Audio Recall reaches. A longer buffer takes more memory (4 minutes at 48 kHz: about 92 MB), and a new length starts the buffer empty. With **Resample** as the Input Config source, the buffer keeps the mix while you monitor an input through an audio track, a loop or a MIDI track's **AUDIO** input. See [Audio Recall and Resample](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/kits-and-sampling.md#audio-recall-and-resample).
- **Chop: slices into any bank.** On the **TO PADS** sheet, **PAD BANK** (**SHIFT** + **PAD BANK** for the bank before) picks the bank the slices start in; the sheet shows the first empty pad from there, such as **from C01**. Filled pads are skipped. With no empty pad from that bank on, the sheet says so and stays open. See [Slices on pads](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/kits-and-sampling.md#slices-on-pads).
- **Chop: B2 PREVIEW.** **B2** (**PREVIEW**) turns off hearing a cut after you move it; the choice is kept. On Auto, **B2** stays **CLEAN**. See [Chop](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/kits-and-sampling.md#chop).
- **The mixer names the selected channel** (#88). Its name shows in its colour next to **SELECT**. A pad on an empty track only selects it there; push the encoder for its new track cards. See [The mixer](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/mixer-and-effects.md#the-mixer).

### Faster

- **MPC 3 expansions open sooner.** A folder of `.xty` programs opens about 4 seconds sooner, and the browser no longer reads them again while you stay in the folder.

### Fixed

- **Long names show in full in the browser.** File and folder names were cut after 26 characters.
- **A long folder name no longer runs into the track number** at the top of the browser. The pad it loads onto, then the folder's item count, make room for it.

## 0.10.7 (2026-11-29)

### Fixed

- **Pad pressure records.** With **SEQ RECORD** on, pad pressure on a plug-in or MIDI track is recorded into the pattern and played back. Each note gets its own **PRESSURE** lane on Motion (**PRESSURE C4**), which goes back to none when you let go of the pad. Pressure from a MIDI keyboard records the same way. A MIDI track sends it out as its **PRESSURE** setting says. Kits record no pressure lane: there pressure sets Note Repeat's velocity and Pad FX depth, which the repeats and the punches keep. A project with pressure lanes opened in 0.10.6 or earlier keeps them but does not play them. See [The pattern editors](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/sequencing.md#the-pattern-editors).

## 0.10.6 (2026-11-29)

### New

- **Draw Motion by hand.** On Motion, **SHIFT** + **B3** (**DRAW**) turns draw mode on or off; the header shows **DRAW** and where the cursor is. Turn the encoder to move the cursor a step of **Q** at a time, and push it to add a point on the lane in hand. The lane goes in a straight line from each point to the next, and before the first point it holds that point's value. With **SEQ RECORD** off, the lane's knob sets the point's value (so does the fader when it follows that knob), **SHIFT** + encoder moves the point, a push on a point switches it between a line and a step that holds, and **ERASE** takes it out. To start a new lane, turn its parameter on any page first: Motion lists it while drawing. Points recorded with **SEQ RECORD** hold as before. A project with drawn lines opened in 0.10.5 or earlier plays each drawn point as a step that holds. See [The pattern editors](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/sequencing.md#the-pattern-editors). Contributed by Maarten O. (@mo-66-gh) in #58 and keremimo/ellic-core#2.

### Fixed

- **The fader follows Motion's knobs again.** Since 0.10.5, turning **K1**–**K3** on Motion left the fader where it was. It moves onto that knob's lane again, as on other pages.
- **Messages in the header show in full.** A long message was cut short. The transport and tempo now make room for it, and it wraps onto up to three lines.

## 0.10.5 (2026-11-29)

### New

- **Save several banks in one file.** In the sample browser, **SHIFT** + **SAMPLE SELECT** opens **SAVE BANK** with the bank in view picked. Push a bank's card to add it or leave it out, or use **WHOLE KIT** for every filled bank, then push **SAVE** and name the file. A kit with one filled bank goes straight to the name. Push the encoder on a file of several banks and **LOAD KIT** opens, each bank going into the bank it was saved from. Earlier versions load the first bank of such a file. See [Banks](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/kits-and-sampling.md#banks).
- **Motion lists every lane.** Motion now shows every lane of the pattern that holds recorded movement, one row each with its name and line, so a movement recorded by accident is easy to find. Before, it showed three lanes and left the rest out. The header shows how many lanes there are; seven rows show at a time and the list scrolls past that. **K1**–**K3** are the lane in hand and the two beside it in its group of three, marked in their knob colours. **−** / **+** step through the lanes, a knob turn takes its lane, and on a kit a pad takes its first lane; pads with Motion are lit, the pad of the lane in hand white. A lane left from an effect that has since been removed is listed by its slot (**FX 2 PARAM 1**). Lanes no longer appear for knobs that hold no movement, so an empty pattern shows **No motion**. See [The pattern editors](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/sequencing.md#the-pattern-editors).
- **Erase Motion.** On Motion, turn the encoder to walk through the points of the lane in hand; the header shows where the point under the cursor is and its value, and **ERASE** takes it out. Hold **ERASE** while the pattern plays to erase the lane in hand's points as the playhead passes them. **ERASE** + **K1**–**K3** erases that lane at once, without a question. Each is one undo. See [The pattern editors](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/sequencing.md#the-pattern-editors).
- **Fader lock.** On the Fader page (**SHIFT** + **Pad 9**), **B1** (**LOCK**) locks the fader to the volume of the last pad you played, on every page except the mixer, where it still controls the selected channel's level. On a track without pads it controls the track level. Fader lock is also in Settings > **KNOBS**. See [Fader](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/mixer-and-effects.md#fader).

### Fixed

- **A song clip cut short stops its sounds** (#85). When a clip ends part way through its pattern, its one-shot samples and held notes stop at its end instead of playing on into the next clip. A clip that plays its whole pattern lets them ring out, and a muted clip after it stops them. See [Song](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/song.md).

## 0.10.4 (2026-11-28)

### Changed: read this first

- **Mute quantize is its own setting** (#40). Settings > **SEQ** > **Mute quantize** (on or off) decides whether a mute or solo waits for the next step of the pattern's **Q** while a pattern plays. **Rec Quantize** (**SHIFT** + **Pad 10**) only places recorded notes now. After the update, **Mute quantize** starts as **Rec Quantize** was set. See [Mute and solo](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/basics.md#mute-and-solo).

### New

- **Flatten a pad.** On a kit, **SHIFT** + **B1** (**FLATTEN**) on the pad's own chain page plays the last pad hit once at full velocity and saves the sound as a new sample in `Samples/Flattened`, with its layers, tune, warp, envelopes, filter, Cloud and its own effects. The new sample goes on the same pad and the chain is emptied, which frees its four slots and the CPU they took. Volume, pan, sends and output stay as they were. A looping pad keeps looping. **SHIFT** + **B1** again cancels; undo puts the pad back. See [Flatten a pad](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/mixer-and-effects.md#flatten-a-pad).

## 0.10.3 (2026-11-28)

### New

- **Plug-ins reload by themselves.** Copy a new build of a plug-in over its file on the card (from the web page, over card access, or any other way) and a moment after the copy ends Melodee opens it again on every track that uses it, with the sound it had. The header shows **Reloaded** and the plug-in's name. Melodee looks only at the plug-in's own file: after changing the folders beside it, pick it again with **SAMPLE SELECT**. See [Plug-ins](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/plug-ins.md#what-runs).
- **For plug-in makers: CLAP `request_restart`.** A CLAP plug-in that calls it is opened again with its state, from a fresh copy of its library, so it reads the files beside it again. [Melodee Modules](https://github.com/keremimo/melodee-modules) uses it to pick up module and SysEx files added to its folders.

### Fixed

- **A MIDI keyboard on 16 Levels plays an instrument pad with its TUNE** (#43). C4 (key 60) plays the pad as its pads play it. In **Zones** the keyboard plays the instrument at its real pitch, as the pads do. See [Sampled instruments](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/kits-and-sampling.md#sampled-instruments).

## 0.10.2 (2026-11-28)

### New

- **Sequence colour from the Menu.** On Sequences, hold the encoder to open the Menu and push **COLOUR** (on Patterns: **SEQUENCE COLOUR**). The pads light in the 16 colours. Press a pad or turn the encoder to pick one for the sequence in hand. **B3** (**DONE**) keeps it as one undo step, **B1** (**BACK**) keeps the colour it had, **B2** (**NONE**) takes the colour away. See [Sequences page](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/sequencing.md#sequences-page).

### Licence

- **NOTICE**: Melodee's additional terms under section 7 of the AGPL: author attribution, origin, and the names and logos. It is in the repository and in the zip's `licenses` folder. Each source file of Melodee's own carries its copyright line.

## 0.10.1 (2026-11-28)

### Fixed

- **USB-C audio from a computer or phone at 44.1 kHz** (#74). With the MPC at 44.1 kHz, part of what a Mac or an iPhone played into the MPC could arrive as short bursts of silence: in a take, on a sampled pad and while monitoring, on some starts and not others. Melodee now starts its USB-C stream back to the computer as soon as the computer starts playing, so the computer keeps time with the MPC from the start.

### New

- **Record into the song on an audio track.** On Song, select an audio track's lane, move the cursor to the bar to start on, press **SEQ RECORD**, then **PLAY**. The track's input records into a new clip at the cursor, which grows a bar at a time. **SEQ RECORD** again or **STOP** ends it. **SHIFT** + **−** takes back the clip and the take together. See [Record into the song](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/song.md#audio-tracks).

## 0.10.0 (2026-11-27)

Back up `Melodee/Projects` before you update. In 0.9.1 and earlier, a track colour you picked shows as the colour of the track's place, and a pad whose layers follow a CC plays as **Random hold**.

### Changed: read this first

- **Mutes land on the grid** (#40). While a pattern plays with **Rec Quantize** on (**SHIFT** + **Pad 10**, on by default), a mute or solo waits for the next step of the pattern's **Q**. The pad blinks until then. Press it again before that to call it off. Turn **Rec Quantize** off for mutes at once.
- **SFZ regions follow their controller** (#66). Regions chosen by a controller (`locc`, `hicc`), such as a hi-hat's on CC 4, now switch as the controller moves. Before, only the region at the controller's starting value played. Regions started by a controller move (`on_locc`) are left out.
- **ERASE on Song with a loop range** takes the range's bars out (see Song below). Turn the loop off to delete one clip.
- **Song's patterns are named A1 to H16**, as on the pads, and **K2** steps through the track's patterns that hold notes and the next empty one.
- **A plug-in with its own screen opens on PANEL**, the first page under **B1**.
- **Time Correct's B2 is GROOVE.** Hold **B2** and press a pad to take the groove from that pattern (**PAD BANK** for the next bank, **−** / **+** for another track's patterns). **ALL** moved to **SHIFT** + **B2**. The pads play the track's sounds.

### New

#### Sequencer

- **SEQ + pad for sequences** (#50): in Settings > **SEQ**, set **Seq + pad** to **Sequences**. **SEQ** + pad then launches a sequence and **SEQ** + **SHIFT** + pad a pattern.
- **Time Correct APPLY** (#55): **B1** (**APPLY**) moves the notes to where Time Correct plays them, with the velocities you hear, and sets Time Correct back to off. Roll and Step Edit then show the notes on the grid. One undo step.

#### Song (#60)

- **All tracks**: **PAD BANK** shows the 16 tracks at once. Press it again for the selected track's lanes.
- **Loop range**: press **LOOP** at the first bar, move the cursor and press **LOOP** at the last bar, over clips or empty time. Press it twice on a clip without moving to loop that clip. With a loop on, a press turns it off.
- **Copy, paste and take out sections**: with a loop range, **SHIFT** + **ERASE** copies its bars, and Push pastes them at the cursor. What is there moves on to make room; push again for another copy after it. **ERASE** takes the range's bars out and closes the gap. With all tracks shown, this works on every track and moves markers and tempo points too.

#### Kits and instruments

- **Layers chosen by a MIDI CC** (#66): on **LAYERS**, **SHIFT** + **K1** past **Random hold** is **CC 1** to **CC 127**. **K2** / **K3** set the controller values that play each layer, for a hi-hat pedal on CC 4: closed, quarter, half and open. With **SEQ RECORD** on, the controller is recorded as a **CC** lane on Motion.
- **MPC 3 drum kits** (#62): `.xtd` kits from MPC 3 expansions show in the browser with a pads icon and load with **LOAD KIT**, their shared samples and slices included.
- **Track colour** (#69): on the mixer, hold the encoder for the Menu and push **TRACK COLOUR**. The pads light in the 16 colours: press one, or turn the encoder. **B3** (**DONE**) keeps it, **B1** (**BACK**) goes back, **B2** (**DEFAULT**) gives the track the colour of its place. The track's patterns, Song clips, pads and fader light take it.
- **Progression folders** (#65): 16 Levels **FILE** shows the progressions one folder at a time. **B3** (**OPEN**) or Push opens a folder, **B1** (**BACK**) goes up. Subfolders of `Melodee/Progressions` and `Progressions` are read four deep.
- **Preview level** (#39): in the sample browser, the fader sets the preview level, also of the file playing. Melodee keeps it when you restart.

#### MIDI

- **Start and stop from a foot pedal** (#7): in MIDI Config, learn a pedal as **Remote play CC**. A press plays, the next stops. **Remote record CC** does what **SEQ RECORD** does.
- **Program changes to plug-ins**: **Receive program change** set to **Plug-in** loads that preset into the plug-in of the track the message reaches, with Bank Select for more than 128. **Send program change** sends a preset you pick on a plug-in track to the track's MIDI channel.
- **Remote preset CC**: learn a controller knob to step the selected track's presets. Push on a Remote CC row learns it.

#### Screen

- **Screensaver** (#49): in Settings > **SCREEN**, after 1, 2, 5, 10 or 30 minutes at rest, the Melodee logo bounces around the screen and the backlight dims. Off by default. (hdslaveOS bounces its own name instead.)

### Fixed

- **A project from another card** (#72): a project, bank or settings file copied to a new card finds its samples and plug-ins at the same place on the new card.
- **MIDI clock tempo**: the tempo shown and played no longer flickers between two values while following MIDI clock. Changing the tempo while the clock leads shows **Tempo locked to MIDI sync**.
- **MIDI Learn**: a knob learned after a wait that ran out is no longer taken early, and a control just learned does nothing until it rests.
- **Time Correct** draws each note where it plays, with the groove and humanize too. **SWING** shows dim at 0 % strength, where it does nothing, and **ERASE** + a knob sets a value back to its default. **−** / **+** step the pattern. Before, the groove row read 1–16 in every bank and **PAD BANK** did nothing on the page.
- **Song**: played from a bar after the loop range, the song plays on to its end and stops. A Song clip longer than 128 bars keeps its length when the project opens again.

## 0.9.1 (2026-11-27)

### Fixed

- **Step Edit's SLICE card.** On a kit step's **SOUND** cards, **K2** (**SLICE**) shows **PAD**, the slice (**5 / 16**) or **RND**. The panel shows the slices of the step's sample with the step's slice lit, and **B2** (**SLICES**) on the sounds shows them numbered. In 0.9.0, **K2** set the slice but its card, the slice edges and **SLICES** stayed blank.

## 0.9.0 (2026-11-26)

Back up `Melodee/Projects` before you update. A project saved in 0.9.0 plays ten times too slow in 0.8.3 and earlier.

### Changed: read this first

- **960 ticks a quarter.** The sequencer counts 960 ticks a quarter note, as the MPC does (96 before). MPC projects import without rounding. Projects from earlier versions load with their timing kept.
- **A fader target you pick stays** (#57). On the Fader page, the target you choose with the encoder is pinned: a plug-in's **FILTER**, **ECHO** and **SPACE** and the knobs of other pages no longer take the fader. **B2** unpins it. **K1**–**K3** on the Fader page still take it.
- **Chop's pads play through the kit pad.** When a kit pad holds the sample, a slice's pad plays the slice through that kit pad, with its tune, envelopes, filter, Warp, Mono/Poly and Pad FX, as its recorded hits do. Taps overlap.

### New

#### Sequencer

- **Track speed** (#67): ×1/64, ×1/32, ×1/16, ×1/8, ×¼, ×½, ×¾, ×1, ×1½, ×2 or ×4. On Patterns, **SHIFT** + **K3** (**SPEED**). At ×1/64 one bar of the pattern lasts 64 bars. See [Track speed](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/tracks.md#track-speed).
- **Track direction** (#67): on Patterns, **SHIFT** + **LOOP** sets **FWD**, **REV** or **RND**. **REV** plays the last step first. **RND** plays every step once a pass, in a new order each pass; the orders are the same each time the pattern plays from the top. The track list shows ▶, ◀ or a die. See [Track direction](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/tracks.md#track-direction).
- **A step's own sound** (#67): on a kit or keygroup track, **B1** on Step Edit has a fourth card set, **SOUND**.
  - **K1** (**SOUND**): any sample on a kit or keygroup pad of the project. The step plays it through its own pad.
  - **K2** (**SLICE**): a slice of the sample's chop, or **RND**.
  - **K3** (**PLAY**): **FWD**, **REV** or **RND**.
  - Hold a step and press **SAMPLE SELECT** to pick the sound on the pads. **ERASE** + knob sets a card back to **PAD**.
  - See [The pattern editors](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/sequencing.md#the-pattern-editors).
- **Pattern lengths** (#52): **K1** on Patterns sets 1 to 16 bars one bar at a time, then 24, 32, 48, 64, 96 and 128 bars.
- **Up to 128 bars:** Looper lengths 32, 64 and 128 bars; Sample Record's length 24 to 128 bars; a song clip 1 to 128 bars. A loop longer than 64 s gets memory made for it: the first press says *making memory, press again*.

#### Samples

- **Trim before loading.** In the sample browser, turn **K2** (**START**) or **K3** (**END**) to open the trim view: the whole sample and a closer view. The encoder moves the point in finer steps. Push loads the sample onto the last pad you hit with that start and end; **SHIFT** + pad loads it onto the next empty pad. **ERASE** sets both back. The file on the card is not changed. See [Trim a sample before loading it](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/kits-and-sampling.md#trim-a-sample-before-loading-it).
- **Reverse one slice.** On Chop, **SHIFT** + **LOOP** reverses the slice in hand. A reversed slice shows an arrow. **TO PADS** and the **MPC 3** export lay it as a reversed pad. One undo.

#### File sharing

- While Melodee runs, a computer connected with USB-C can open the card as a network drive. Melodee keeps working and keeps the card.
- On a Mac, choose **Melodee** under **Network** in the Finder sidebar, or **Go** > **Connect to Server** and **smb://melodee.local**. On Windows, open `\\192.168.155.1`. Connect as **Guest** and open **SD Card**.
- On until you turn it off in **SETTINGS** > **AUDIO** > **File sharing**. Needs firmware 1.3.0.12; on firmware 1.4 it does not start.
- See [File sharing](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/projects-and-files.md#file-sharing).

#### Projects

- **SAVE AS with Autosave off** (#63): **SHIFT** + **B1** on the Project page.
- **Undo** keeps the last 512 steps (32 before), up to 64 MB.

### Fixed

- **Decay From Start** (#64): a one shot fades to silence over its decay, whatever its sustain. Sustain is for Note On mode. The Stage picture shows it.
- **Copy a pad to another kit** (#48): **SHIFT** + **ERASE**, the source pad, then hold **PAD BANK** and press the other kit's track pad, then the target pad. The copy came from the new track's own pad before.
- **SAMPLE SELECT on an audio track** (#53) no longer crashes Melodee when sounds of your own are saved.
- **Pad colours** (#69): the sixteen colours light the pads as vivid as the screen draws them. On Stage **COLOUR**, **Kit** (the colour the MPC kit brought) comes back at the end of the list after another colour is picked.

### Faster

- Saving a project goes through the sample slots in use only.
- Kit pads played into submixes take less work on every block.

## 0.8.0 to 0.8.3 (2026-11-24 to 2026-11-25)

### Changed: read this first

- **The mixer replaces Tracks and Sends** (0.8.0). **PAD FX** + **KNOB FX** opens it. Stage's **MIX** and **SENDS** are gone: a track's level, pan and sends are on the mixer, and **B3** on Stage is **FX**. On a kit, **B3** still has **SENDS** for the pads' own sends.
- **The mixer opens on the strips** (0.8.2): every channel of the row side by side. Hold **+** for the selected channel's card, hold **−** to go back. **−** / **+** act when you let go.
- **Track speed** is on Patterns, **SHIFT** + **K3** (0.8.0). The metronome level is on Tempo.
- **CPU** shows in the Menu's header (0.8.0).
- **Plug-in tracks have no separate Edit page** (0.8.0). Picking a plug-in opens Stage on **EDIT**; **PANEL** is the plug-in's own screen. Hold **SHIFT** on a **B1** page: **B1** (**PLUG-INS**), **B2** (**PRESETS**), **B3** (**TRANSPORT**).
- **Sequences keep track mutes** (0.8.3). Launching a sequence sets its mutes at the next bar (at once when stopped).

### New

- **Mixer** (0.8.0). Every track plays through its effect chain, then its strip: trim, nine-band EQ, compressor, width; then level and pan. **B1** (**SENDS**, then **FX**), **B2** (**EQ**), **B3** (**COMP**). See [The mixer](https://github.com/keremimo/melodee-sample/blob/main/docs/guide/mixer-and-effects.md#the-mixer).
  - **PAD BANK** shows the second row: eight submixes, buses A–D, the input and the master.
  - In mute mode, a pad mutes its channel and **SHIFT** + pad solos it.
  - With **SEQ RECORD** on, level, pan, sends and strip are recorded as Motion lanes.
- **Pad outputs** (0.8.0): a kit pad plays into the kit or into submix 1–8. Kit's Stage **SENDS**, **SHIFT** + **K2** (**OUTPUT**).
- **USB out** (0.8.0): **SETTINGS** > **AUDIO** > **USB out** sends **Tracks** (1–16, mono) or **Submixes** (1–8, stereo) to inputs 3–18.
- **Pad stems** (0.8.0): **STEMS** writes each kit pad the song plays as a WAV of its own, in a folder for each kit, and one WAV for each submix. When one play of the song cannot write them all, it plays again (*Stems: pass 2 of 3*).
- **MPC 3 export** sends each track to the same submix in MPC 3 (0.8.0). **MPC 3** and **LIVE SET** say *mixer settings left out* when the project has settings they cannot carry.
- **Companion screens** (0.8.0): a VST2 plug-in gets a page of its own from a screen folder in `Melodee/Plugin Screens/`. See [Companion screens](https://github.com/keremimo/melodee-sample/blob/main/docs/PLUGIN_COMPANIONS.md).
- **CLAP presets in folders** (0.8.0): a preset location with `/` in its name lists as folders on **PRESETS**.
- **The browsers start at the top of the card** the first time, then where you left them (0.8.0).
- **Firmware 1.4.0.8** (0.8.0).
- **Copy a sequence** (0.8.3): on Sequences, **SHIFT** + **ERASE**, the sequence, then where it goes. Its patterns are copied too.
- **Clear one lock** (0.8.3): hold a step, hold **ERASE** and turn the lock's knob.
- **Plug-in pages** take **MUTE** and **ERASE** taps (0.8.3).

### Fixed

- **MIDI tracks after Play** (#59, 0.8.3): notes play from the first bar after Play, Locate or MTC.
- **Plug-ins at exit** (0.8.3): a CLAP or VST2 plug-in built with a static C++ runtime no longer crashes Melodee when it is unloaded.
- **Echo and reverb tails** (0.8.1): an effect plug-in keeps running for the tail it reports, up to 10 seconds.
- **Presets on a plug-in at rest** (0.8.1): a preset picked for a sleeping CLAP plug-in takes effect at once.
- **A sustain pedal left down** (0.8.1) no longer keeps a plug-in instrument running: All Sound Off (CC 120) and Reset All Controllers (CC 121) lift it.

### Faster

- The screen copies the kits and the pattern overviews only after a change (0.8.1).
- Plug-ins take less work on every block (0.8.1).
- 32-bit VST2 plug-ins: Melodee sleeps until a slow plug-in answers instead of keeping a core busy (0.8.1).
- The controls' lights no longer go through all 8,192 sample slots every 5 ms (0.8.1).
