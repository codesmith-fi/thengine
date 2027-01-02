# thengine MiniDAW

MiniDAW is an optional desktop music editor and demo of thengine's instrument
synthesis, sequencer and effects. A new project starts with one track. Its
Dear ImGui window uses the optional `thengine::imgui` target. The editor uses
thengine's public window and audio services.

## Typing values

Right-click or Ctrl+click a slider, a drag field or an envelope knob to type its value;
drag fields and knobs also open on double-click. Enter, Tab or a click elsewhere stores
the number, limited to the range of the control, which a tooltip shows. Escape, or text
that is not a number, keeps the old value. A comma works as the decimal separator.
The mixer keeps its own controls.

## Build and run

From the repository root:

```sh
cmake -S . -B build-minidaw -DBUILD_MINIDAW=ON
cmake --build build-minidaw --target thengine_minidaw
./build-minidaw/minidaw/thengine_minidaw /path/to/Emberborn/assets/data/soundtrack.json
```

Omit the path to start a new project. Use **File** to open or save projects and
export an Emberborn soundtrack. The file panel takes a path, and the export
writes a sibling file with the `.soundtrack.json` suffix. Importing an Emberborn
soundtrack suggests a `.minidaw.json` path for the editable project.

## Export a song

**File > Export Song** writes the arrangement to an audio file. Choose WAV
(16-bit), OGG (Vorbis) or MP3, both with a high-quality variable bit rate, a name, a
sample rate from 11.025 to 48 kHz and a folder. **Browse...** opens
the system's folder picker. An existing file is replaced only after you confirm.

The file plays the song once from the first beat to its end, whether **Loop** is on or off, with the
current mute, solo and master volume. Last notes and echoes then ring out for up to
30 seconds, so the file is not a seamless loop. Song and tail together can last five
minutes. The level matches playback, and the whole song is turned down only if it would clip.

Closing the window with unsaved changes asks for confirmation first.

MiniDAW remembers the size and position of its main, mixer and instrument
windows, and whether the mixer was open. Instrument windows reopen with the
project they were last open in. The files `layout.ini` and `session.json` are in
the user's data directory, `~/.local/share/thengine/MiniDAW` on Linux. Delete
them to restore the default layout. Under Wayland the desktop places the main window.

## Edit a score

- Select a clip in the arrangement to edit its source pattern. Double-click empty
  space on a track to add a pattern. **Repeat** (under **Clip**) and **Place Link**
  reuse the same source. **Make Unique** changes the selected clip to an independent copy.
  Set **At beat** below the tracks to the destination beat, or right-click the destination on
  the arrangement.
- The **Patterns** list beside the piano roll shows every pattern of the song.
  Select one to edit it. The arrangement follows to a clip that plays it. A
  number tells how many clips share a pattern, and **unused** marks a pattern
  that no clip plays.
- Drag the bar under the track panel to divide the window between the tracks
  and the pattern editor. The height is kept for the next run.
- The toolbar above the tracks groups the **Track**, **Pattern** and **Clip**
  actions. **Pattern > Copy** snapshots the selected pattern. **Paste Pattern** makes an
  independent editable pattern at the destination. **Clip > Cut** copies its
  pattern and removes only that placement. **Track > Cut** copies and removes
  the whole track. **Track > Paste** creates independent copies of its mixer
  settings, instrument and patterns. Linked clips within the track remain
  linked to the same copied pattern.
- Click an empty piano-roll cell to add a note. Drag a note to move it, drag
  its right edge to resize it, or right-click it to remove it. Select a note
  to edit velocity.
- **+ Automation lane** binds a new lane to one parameter. A pattern can have
  one lane for each of gain, pan, pitch, filter cutoff, filter resonance, pulse
  width, vibrato depth and oscillator B level. Click the graph to add or move
  a point and right-click a point to remove it. Hovering shows the value.
  Linear lanes interpolate between points. Gain and pan replace the track's
  setting. The other lanes are relative to the instrument, marked by the
  neutral line, and affect only the track that plays the clip. The track's or
  instrument's value resumes at the end of the clip. A note beside the lane
  says when the instrument lacks the feature it controls.
- **New Instrument** creates a patch and opens its editor without changing
  any track. **Track > New** adds and selects a track. Right-click a track name
  and choose **Instrument** to change what it plays, or use the instrument list.
- The same right-click menu has **Duplicate**, which adds an independent copy
  of the track named after it (`Bass - copy`), **Rename**, and **Delete**, which
  asks first. Deleting a track keeps its patterns in the pattern list. **Undo**
  reverts all three.
- Right-click a pattern in the list on the left for the same three. **Duplicate**
  adds an unplaced copy (`pattern-1 - copy`), **Rename** changes the name in
  every linked clip, and **Delete** asks first and also removes the clips that
  play the pattern.
- A new instrument stays selected in the instrument list, so **Edit instrument**
  reopens it until you select a track or clip. Right-click a name in the list to
  edit that instrument without changing any track. Type in the editor's **Name**
  field to rename an instrument.
- Edits are part of the project as you make them. Closing the editor keeps them,
  and **Save Project** stores every instrument, also unused ones. A preset file
  only copies one instrument between songs.
- Double-click a track name or choose **Edit instrument** to open its
  movable editor. Each instrument has one window. Edits
  affect every track using it. **Keyboard preview** selects one window
  for auditioning. Drag the title bar outside the main window to place the
  editor anywhere on the desktop, and back to return it. This needs a GPU and
  a desktop that lets applications position windows. Under Wayland the editor
  stays inside the main window. A starts at C3 and Q at C4. A note sounds while its key, the piano-roll click or the
  **Audition C4** button is held, up to 16 at once. Instrument edits also
  change held notes. **Velocity** controls
  preview strength. **Load as new** assigns a preset to the selected track.
- **Presets** in the toolbar, or **Preset bank** in a track's right-click menu,
  opens the preset bank, a window like the mixer. The bank is your own
  collection of instruments, kept apart from songs in `presets.json` in
  MiniDAW's settings folder and saved after every change. Groups are on the
  left, and **All** lists every preset. **Search by name** filters the list.
  Select a preset and press **Use on** the track, or double-click it: the song
  gets its own copy, so later changes to the bank or the song do not affect each
  other. The song holds only the presets you use: one that you replace before
  changing it leaves the song when no other track plays it. **Add from song** stores an instrument of the open song, and **Add from
  file** a file made with **Save preset**. While **All** is shown, new presets go
  to the group **General**. Presets can be renamed, moved and deleted, and
  groups added, renamed and deleted. Deleting a preset, or a group that has
  presets, asks first. **Save bank** writes a copy of the whole bank to a file,
  and **Load bank** replaces the bank with such a file.
- **Mixer** in the toolbar opens and closes the mixer window, which moves, resizes
  and leaves the main window like an instrument editor. A larger window
  enlarges the controls and text, and extra height lengthens the faders. It has a vertical volume fader for the master and each track. Drag the
  cap or click the slot, or type a value in the box below by double-clicking it.
  Each track also has a pan knob, **M** (mute) and **S** (solo). Drag the knob
  vertically, with Shift for fine adjustment, and double-click it to center.
  Click a strip to select its track. Silent tracks are dimmed. Selected track
  delay and master reverb are on the right. **Play** starts live synthesis on the device clock.
  Instrument edits, undo and redo affect held and future notes on every track
  using the same instrument. A 4 ms crossfade smooths changes. Master volume
  also updates live, and so do track volume, pan, mute, solo, delay and the master
  reverb. Where a pattern automates gain or pan, its lane still replaces the
  track's setting.
- Compose while the song plays. Notes, clips, automation, tempo, song length, a
  track's instrument and added or removed tracks are heard at once, and playback
  keeps its place. A note written under the playhead sounds for the rest of its
  length. Changing only a note's velocity is heard the next time it starts. An
  empty project also plays. If an edit cannot play, for example a pattern that no
  longer fits in the song, the last working version continues and a message below
  the piano roll says why.
- **Loop** belongs to the song and is saved in its project and in an exported
  soundtrack. With it off, the song plays once and stops after its last echoes.
  Projects and soundtracks without the setting loop. You can change it while the song
  plays.
- The playhead can lead output by the device buffer. MiniDAW requests 512 frames
  and allows 32 voices and 128 sources. If live playback is unavailable or
  more than 32 notes start on one sample, a buffered preview requires a restart
  for edits. Live output clips at full scale, so leave headroom for resonance.

## Record

Select a track, press **Rec** and play on the computer keyboard. The keys play
that track's instrument. From a stopped song, recording counts in one bar of
clicks and starts at the beginning. While the song plays, **Rec** punches in at
the current position. Press **Rec** again to stop recording and let the song
continue, or press **Stop**. One **Undo** removes the whole take.

- Where the track has a pattern, notes go into it. A pattern that is also placed
  elsewhere first gets a copy of its own. Elsewhere, a new pattern starts at the
  bar where recording started and covers whole bars up to the last note. An empty
  pattern that is placed once grows in the same way.
- **Mix** adds notes, so each loop round adds a layer. **Overwrite** replaces the
  notes of the recorded span, rests included, and keeps the rest of the pattern.
  The track's own notes are silent while you overwrite it.
- **Metronome** clicks while recording. The count-in always clicks.
- Notes are stored as you played them, moved back by the audio buffer's length.
  **Quantize** in the pattern editor moves the note starts of the pattern to the
  **Snap** grid.
- A MIDI keyboard plays and records like the computer keyboard, with its own
  velocity and sustain pedal. Connected controllers are found automatically, also
  while MiniDAW runs. The **MIDI** button selects the controller that plays the
  selected track. **Automatic** uses the first one. A controller with two ports,
  such as a Launchkey, plays through its first port.
- To give a player a track of their own, right-click the track name and choose
  **MIDI input**. That controller then always plays that track. During a take it
  records there from its first note, so two players can record two tracks at
  once. The track's choice is saved with the project.
- **Knobs record** in the **MIDI** menu picks an automation lane. While you
  record, a knob or the mod wheel writes that lane. One lane at a time.
- The **MIDI** button also has **Input quantize**, which snaps the starts of recorded
  notes to a grid as you play. Lengths and velocities stay as played.
- Recording needs live playback.

MIDI input uses [RtMidi](https://github.com/thestk/rtmidi) 6.0.0, which the build
downloads and links to MiniDAW only. Its license is in
`licenses/RtMidi-LICENSE.txt`. On Linux it uses the system's ALSA library, so
the ALSA development files are needed to build.

## Instrument editor

**Save as New** stores the edited sound as a new instrument under a name you
give. The instrument you started from returns to how it was when you opened
its editor or last saved the project, and the tracks keep playing it. The
editor moves to the new instrument. To use it on a track, choose it in the
instrument list. One **Undo** reverts the whole step.

Select waveform cards to change partials or A/B oscillators. Switching
**Dual oscillators** resets the source bank. Undo restores it. Drag the
lower edge of the source section for more room. Pulse oscillators expose
PWM depth and rate. Hard sync restarts B on A's cycle for pitched waves.
Ring modulation multiplies B by A before A's level control. Set A's level
to zero to hear the result alone.

Enable one or more filter stages. The diagram estimates the base (green)
and full-envelope (orange) responses before key, velocity and LFO changes.
**Sweep** adds a second cutoff. Key tracking is relative to C4. **Vel > Oct**
and **Vel > Res** set signed changes at full strength. LFO depth is in
octaves. The switches under each oscillator route these shared controls.
Resonance affects low-pass and band-pass stages. Reduce levels if peaks clip.

Select amplitude, B or filter in **DADSR**. B and the filter follow amplitude
until you uncheck **Follow amplitude** to copy and edit a separate curve.
Rechecking it discards the separate curve. Drag delay, attack, decay and
release horizontally within their individual time ranges, and sustain
vertically. The graph uses a separate nonlinear scale per stage. Drag knobs
vertically with Shift for fine adjustment. Times are seconds.

The [file format reference](docs/FileFormat.md) describes the project, the
Emberborn soundtrack and the preset bank. Emberborn export refuses features that
the soundtrack cannot hold, such as pattern automation and track delay. Use the
editable MiniDAW project or a preset to preserve those settings.

## Encoder libraries

CMake downloads libogg 1.3.6, libvorbis 1.3.7 (both BSD) and LAME 3.100 (LGPL) when
MiniDAW is enabled. The engine and games do not use them. LAME is built as the
shared library `minidaw_mp3lame`. When you distribute MiniDAW, ship that library and the texts in
[licenses](licenses), and follow LAME's terms for offering its source.

## Verification

Run the headless editor and project tests after building the corresponding targets:

```sh
cmake --build build-minidaw --target thengine_minidaw minidaw_project_tests minidaw_recorder_tests minidaw_midi_tests minidaw_playback_tests minidaw_export_tests minidaw_layout_tests
ctest --test-dir build-minidaw -R minidaw --output-on-failure
```

`thengine_minidaw --round-trip input.json output.json` exercises the Emberborn
import and export path without a window or audio device.
