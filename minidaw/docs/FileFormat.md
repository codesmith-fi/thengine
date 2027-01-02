# MiniDAW file formats

MiniDAW reads and writes JSON. This page describes the editable **project**, the
Emberborn **soundtrack** and the **preset bank**. The reading and writing code is
in [Score.cpp](../src/Score.cpp), [Project.cpp](../src/Project.cpp) and
[PresetBank.cpp](../src/PresetBank.cpp).

A file with a `schemaVersion` field opens as a soundtrack. Any other file opens
as a project. Beats are quarter notes. MiniDAW writes files with two-space
indentation and replaces the old file only after the new one is complete.

## Project

```json
{
  "formatVersion": 1,
  "bpm": 120,
  "loopBeats": 16,
  "volume": 65,
  "timeSignature": {"numerator": 4, "denominator": 4},
  "instruments": {
    "lead": {
      "envelope": {"attack": 0.015, "decay": 0.2, "sustain": 0.65, "release": 0.18},
      "partials": [[1, 0.6]]
    }
  },
  "patterns": {
    "pattern-1": {
      "length": 4,
      "notes": [[0, 1, 60, 0.75], [1, 1, 64, 0.6]],
      "automation": [
        {"target": "cutoff", "linear": true, "points": [[0, -2, true], [3, 1, true]]}
      ]
    }
  },
  "tracks": [
    {
      "name": "Track 1",
      "instrument": "lead",
      "gain": 0.6,
      "pan": 0,
      "clips": [{"pattern": "pattern-1", "beat": 0}]
    }
  ]
}
```

| Field | Required | Value |
| --- | --- | --- |
| `formatVersion` | yes | `1` |
| `bpm` | yes | 20 to 300 |
| `loopBeats` | yes | 0.05 to 1500. The song length when `loopBars` is absent or 0 |
| `loopBars` | no | Integer 0 to 1000. A value above 0 gives the length in bars |
| `timeSignature` | no | `numerator` 1 to 32 and `denominator` 2, 4, 8 or 16. Default 4/4 |
| `volume` | yes | Master volume, integer 0 to 100 |
| `loop` | no | Boolean. Default `true`. `false` plays the song once |
| `loopStartBeat` | no | 0 to 1500, default 0. Where a looping song returns to |
| `reverb` | no | Master reverb, see below |
| `noiseSeed` | no | Unsigned 32-bit integer for repeatable noise |
| `instruments` | yes | Object of 1 to 32 instruments, keyed by name |
| `patterns` | yes | Object of patterns, keyed by ID |
| `tracks` | yes | Array of up to 32 tracks |

The song must last from 0.05 seconds to five minutes.

With `loopStartBeat`, the part before it is an intro that plays once. The
repeated part must be at least 50 ms. When the song is too short for that, the
value is kept and the song loops from the start. Songs that play once and the
audio export ignore it.

`reverb` has `size` (0.5 to 2, default 1), `decaySeconds` (0.2 to 8, default 2),
`dampingHz` (20 to 20000, default 4200) and `wet` (0 to 1, default 0).

### Tracks and clips

| Field | Required | Value |
| --- | --- | --- |
| `instrument` | yes | A key of `instruments` |
| `gain` | yes | 0 to 1 |
| `pan` | yes | -1 (left) to 1 (right) |
| `clips` | yes | Up to 4096 placements, each `{"pattern": ID, "beat": start}` |
| `name` | no | Label shown in the editor |
| `mute`, `solo` | no | Booleans. Default `false` |
| `delay` | no | `seconds` (0.005 to 2, default 0.35), `beats` (0 to 1500, default 0), `feedback` (0 to 0.8, default 0.25), `wet` (0 to 1, default 0) |
| `ducking` | no | Sidechain pumping, see below |
| `midiInput` | no | Name of the MIDI controller that always plays this track |

A clip must fit inside the song. Clips that share a pattern ID are linked.

A delay with `beats` above 0 follows the tempo and does not use `seconds`. The
resulting time is limited to 0.005 to 2 seconds. This is `delayBeats` in the
engine.

Each note of the `ducking` source turns this track down and lets it recover.
Muted source tracks still do that.

| Field | Value |
| --- | --- |
| `source` | Required: index of a track in `tracks`, starting from 0 |
| `depth` | Gain removed at full velocity, 0 to 1, default 0.6 |
| `attack` | Fall time, 0.001 to 0.5 seconds, default 0.005 |
| `release` | Recovery time, 0.01 to 2 seconds, default 0.2 |

MiniDAW updates `source` when tracks are removed, and removes the `ducking` of
a track whose source is removed.

### Patterns and notes

A pattern has `length` in beats (at least 0.001, at most the song length),
`notes` and optionally `automation`.

A note is the array `[beat, duration, pitch, velocity]`:

- `beat` is the onset from the start of the pattern, below `length`.
- `duration` is the gate time in beats, before the release. It is at least one
  sample at 48 kHz and at most the song length.
- `pitch` is an integer MIDI note, 0 to 127. 69 is A4.
- `velocity` is 0 to 1.

The arrangement holds up to 4096 notes, counting a pattern once for each clip.

### Automation

Each lane has a `target` and up to 4096 `points` of `[beat, value, linear]`.
Beats are relative to the pattern, below its `length`, and must increase.
`linear` is `true` to interpolate to the next point and `false` to hold the
value. The lane's own `linear` field (default `true`) is the editor's setting for
the whole lane. Playback uses the value in each point.

| `target` | Values | Meaning |
| --- | --- | --- |
| `gain` | 0 to 1 | Replaces the track gain |
| `pan` | -1 to 1 | Replaces the track pan |
| `pitch` | -24 to 24 | Semitones added |
| `cutoff` | -6 to 6 | Octaves added to the filter cutoffs |
| `resonance` | -1 to 1 | Added to the filter resonance |
| `pulseWidth` | -0.49 to 0.49 | Added to the pulse width |
| `vibrato` | 0 to 1 | Scales the vibrato depth |
| `levelB` | 0 to 1 | Scales oscillator B |

A lane with an unknown target stays in the file and has no effect. Two clips on
one track cannot overlap if both have a lane for the same target. The track's or
instrument's own value returns at the end of the clip.

## Instruments

An instrument has an `envelope` and exactly one of `partials` or `oscillators`.
[Synthesized music](../../docs/API/AudioNetworking.md#synthesized-music)
explains how the settings sound.

| Field | Value |
| --- | --- |
| `envelope` | Amplitude envelope |
| `partials` | 1 to 8 partials |
| `oscillators` | A/B oscillator pair |
| `filter` | Voice filter |
| `filterEnvelope` | Envelope for the filter sweep. Absent follows the amplitude envelope |
| `pitchSequencer` | [Pitch step sequencer](../../docs/API/AudioNetworking.md#pitch-step-sequencer). Unknown fields in it are rejected |
| `portamento` | `enabled` (default `false`) and `seconds` (0.001 to 2, default 0.08) |

An envelope has `attack` and `release` (0.001 to 10 seconds, both needed),
`decay` and `delay` (0 to 10 seconds, default 0) and `sustain` (level 0 to 1,
default 0).

### Partials

A partial is either `[ratio, gain]`, which is a sine wave, or an object:

| Field | Value |
| --- | --- |
| `waveform` | Required: `sine`, `triangle`, `saw`, `pulse` or `noise` |
| `ratio` | Frequency relative to the note, 0.1 to 16, default 1 |
| `gain` | 0 to 1, or 0 to 4 for `noise`, default 0 (silent) |
| `pulseWidth` | 0.01 to 0.99, default 0.5 |

Noise may be louder because a filter and a short envelope leave it quiet. The
gain in the `[ratio, gain]` form is 0 to 1.

### Oscillators

`oscillators` has `a`, optionally `b` (its presence turns it on), `bEnvelope`,
`hardSync`, `ringMod` (booleans, default `false`) and `bVelocityAmount`
(0 to 1, default 0). Hard sync needs two pitched waveforms.

Each oscillator takes the partial object fields and:

| Field | Value |
| --- | --- |
| `detuneCents` | -100 to 100, default 0 |
| `pwmHz` | 0.01 to 30, default 2 |
| `pwmDepth` | 0 to 0.49, default 0 |
| `vibrato` | `waveform` (default `sine`), `rateHz` (0.01 to 30, needed), `depthCents` (0 to 200, default 0), `pulseWidth` |
| `filterRouting` | Booleans `enabled`, `resonance`, `keyTrack`, `velocityCutoff`, `velocityResonance`, `lfo`, all default `true` |

### Filter

| Field | Value | Default |
| --- | --- | --- |
| `highPassHz`, `lowPassHz`, `bandPassHz` | 0 (off) or 20 to 20000 | 0 |
| `highPassPeakHz`, `lowPassPeakHz`, `bandPassPeakHz` | Cutoff at full envelope, same range. Needs the base cutoff | 0 |
| `resonance` | 0 to 1 | 0 |
| `keyTrack` | -1 to 1 | 0 |
| `velocityOctaves` | -4 to 4 | 0 |
| `velocityResonance` | -1 to 1 | 0 |
| `lfoHz` | 0.01 to 30 | 2 |
| `lfoOctaves` | 0 to 4 | 0 |

## Emberborn soundtrack

The soundtrack is the format the game loads. It has no patterns or clips.

```json
{
  "schemaVersion": 1,
  "bpm": 120,
  "loopBeats": 16,
  "volume": 65,
  "instruments": {
    "lead": {
      "envelope": {"attack": 0.015, "decay": 0.2, "sustain": 0.65, "release": 0.18},
      "partials": [[1, 0.6]]
    }
  },
  "tracks": [
    {"instrument": "lead", "gain": 0.6, "pan": 0, "notes": [[0, 1, 60, 0.75]]}
  ]
}
```

### Import

Opening a soundtrack turns each track's `notes` into one pattern of `loopBeats`
beats with one clip at beat 0. Other fields are kept in the project. Saving
suggests a `.minidaw.json` name.

### Export

**Export** writes `schemaVersion`, `bpm`, `loopBeats` (the resolved song
length), `volume`, `instruments`, `tracks`, and `reverb` and `noiseSeed` if the
project has them. `"loop": false` is written only for a song that plays once. A
game must support the field to load such a song, and can render it with
`renderMusicOnce`. `loopStartBeat`, `ducking` and `delay` are never written.

- Each track's clips become one `notes` array in clip order, with onsets
  counted from the start of the song.
- Tracks without notes and patterns without clips are left out.
- Mute and solo are written as gain 0.
- Every other field that is not listed above is dropped, including unknown ones.
- From an instrument, only `envelope`, `partials` or `oscillators`, `filter`,
  `filterEnvelope` and `pitchSequencer` are written.

Export fails if the song has no notes or uses something the format cannot hold:
track delay with `wet` above 0, ducking with `depth` above 0 on a track with
notes, a loop start in a looping song, noise with a gain above 1 in any
instrument, automation in a placed pattern, enabled
portamento, band-pass, resonance, key tracking, velocity or LFO filter
modulation, hard sync or ring modulation with oscillator B, pulse-width
modulation, or a filtered instrument with an oscillator that bypasses the filter.

## Preset bank

The bank is `presets.json` in MiniDAW's settings folder. **Save bank** writes the
same format.

```json
{
  "formatVersion": 1,
  "kind": "minidawPresetBank",
  "groups": [
    {
      "name": "General",
      "presets": [
        {
          "name": "Lead",
          "type": "synth",
          "instrument": {
            "envelope": {"attack": 0.015, "release": 0.18, "sustain": 0.65},
            "partials": [[1, 0.6]]
          }
        }
      ]
    }
  ]
}
```

`instrument` is an [instrument](#instruments) as above. Names are 1 to 64 bytes
without `#`. `type` defaults to `synth`, and a preset of another type is kept but
cannot be used.

## Unknown fields and versions

A project keeps fields that the editor does not use, and they have no effect on
playback. A soundtrack export drops them. A project or soundtrack with an
unsupported version is not opened. The same applies to a preset bank.
