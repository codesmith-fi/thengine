# thengine MiniDAW

MiniDAW is an optional desktop music editor and demo of thengine's instrument
synthesis, sequencer and effects. A new project starts with one track. Its
Dear ImGui window uses the optional `thengine::imgui` target. The editor uses
thengine's public window and audio services.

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

## Edit a score

- Select a clip in the arrangement to edit its source pattern. Double-click empty
  space on a track to add a pattern. **Repeat Clip** and **Place Link** reuse the
  same source. **Make Unique** changes the selected clip to an independent copy.
  Set **Place at** to the destination beat, or right-click the destination on
  the arrangement.
- **Copy Pattern** snapshots the selected pattern. **Paste Pattern** makes an
  independent editable pattern at the destination. **Cut Clip** copies its
  pattern and removes only that placement. **Cut Track** copies and removes
  the whole track. **Paste Track** creates independent copies of its mixer
  settings, instrument and patterns. Linked clips within the track remain
  linked to the same copied pattern.
- Click an empty piano-roll cell to add a note. Drag a note to move it, drag
  its right edge to resize it, or right-click it to remove it. Select a note
  to edit velocity. Pattern gain and pan lanes accept points by clicking the
  graph. Right-click a point to remove it. Linear lanes interpolate between
  points. The track's base value resumes at the end of the clip.
- The instrument inspector edits partials or dual oscillators, amplitude and
  filter envelopes, vibrato, pitch steps and portamento. Toggle **Keyboard
  preview** for short auditions from the computer keyboard. The A row starts
  at C3 and the Q row at C4. The inspector can load and save standalone presets.
- The mixer has per-track gain, pan, mute and solo, plus track delay and master
  reverb under **Effects**. **Play** renders a snapshot in a worker and plays
  it on the device clock. Stop and play again to hear arrangement or mixer edits.
  The master volume takes effect during playback. The playhead follows PCM
  frames queued by the device callback.

MiniDAW projects preserve JSON fields that the editor does not use. Emberborn
schema-1 export flattens pattern placements into ordered notes per track.
Export reports features that Emberborn's current format cannot represent,
including pattern automation, track delay and enabled portamento.

## Verification

Run the headless editor and project tests after building the corresponding targets:

```sh
cmake --build build-minidaw --target thengine_minidaw minidaw_project_tests
ctest --test-dir build-minidaw -R minidaw --output-on-failure
```

`thengine_minidaw --round-trip input.json output.json` exercises the Emberborn
import and export path without a window or audio device.
