# Features

What the firmware does on the WT0132P4-A1. Build, layering and hardware notes
are in [maintenance](maintenance.md); joystick calibration, the wheel and
diagnostic mode are described in the [README](../README.md#features).

## Controls

| Control | Role |
|---|---|
| Chord buttons 1–7 | One chord per scale degree; drum pads, loop styles or mixer tracks in those modes |
| Key | Hold for the key/octave menu; with a held chord: octave down |
| Sound | Hold for the sound and Sound/FX menu; with a held chord: inversion or lock |
| Mode | Hold for the mode and tempo menu; tap for tap tempo; with a held chord: octave up |
| Joystick | Eight directions modify the held chord; navigates menus and the looper |
| Joystick click | Opens the looper screen and steps the current track; applies the selected Sound/FX row |
| Wheel | Master volume, or the parameter of the held function button |

A function button pressed together with a chord button is a combo (sound or
mode quick select). Pressed after the chord has been held for 150 ms, it acts
on that button (octave, inversion, lock).

The OLED shows the chord name, key, scale, sound, mode, BPM and status
messages, and switches to the looper or mixer screen when those are open.

## Chords

### Buttons, keys and scales

Each button plays the chord built on its degree of the selected scale, by
stacking the scale's own third and fifth. In C major the buttons play
C, Dm, Em, F, G, Am and Bdim. Pressing several buttons layers their chords.

- Keys: all twelve, C to B. Hold Key and push left/right. Stepping past B or
  below C carries into the global octave so the pitch moves by one semitone.
- Scales: Major, Natural Minor, Harmonic Minor, Melodic Minor, Dorian,
  Mixolydian and Lydian. Selected in the Sound/FX menu (`SCALE`). In
  harmonic minor C gives Cm, Ddim, D#aug, Fm, G, G# and Bdim; augmented
  degrees take the major chord's joystick modifiers.
- Octaves: a global shift (hold Key, push up/down) and a per-button shift
  (hold the chord, then press Key for down or Mode for up; or hold Key and
  the chord and push up/down), each from -2 to +2. They add up; if the result
  leaves the MIDI range the root folds down by whole octaves.

### Inversions, voice leading and locks

- Hold a chord and press Sound to cycle root position, first and second
  inversion for that button. Inversions move pitches but keep the notes in
  their roles (root, third, fifth).
- `VOICE LEAD` (Sound/FX menu) picks, for each new chord, the inversion of the
  button's own register that moves least from the previous chord. It never
  shifts octaves, so a progression cannot drift upwards and per-button octaves
  hold. Ties keep the requested inversion.
- Chord lock: hold a chord, push the joystick to a modification and press
  Sound. The button then plays that modification without the joystick, in the
  key it was locked in, until the same gesture unlocks it.

### Bass

`BASS MODE` cycles `OFF`, `ROOT` and `SLASH`. `ROOT` adds the chord root two
octaves down. In `SLASH`, hold one button for the bass degree and press
another for the chord; the display shows the slash name, such as `Em/C`. With
six chord tones plus bass, the tone in the fifth's position is dropped so all
extensions stay.

### Joystick modes

While a chord is held, a joystick direction changes its quality; releasing the
stick returns to the plain chord unless it is locked. `JOYSTICK` in the
Sound/FX menu cycles five mappings.

**Default**

| Direction | Major / minor chord | Diminished chord (button 7) |
|---|---|---|
| Up | Flip major and minor | Minor |
| Up-right | Dominant 7th | Dominant 7th |
| Right | Maj7 on major, min7 on minor | m7b5 |
| Down-right | Ninth: maj9 or min9 | m7b5 |
| Down | Sus4 | Sus4 |
| Down-left | 6th on major, sus2 on minor | Sus2 |
| Left | Diminished | Minor |
| Up-left | Augmented | Augmented |

**Extended**

| Direction | Chord |
|---|---|
| Up | Flip major and minor |
| Up-right | Dom9 |
| Right | Add11 |
| Down-right | Min11 |
| Down | Dom7#9 |
| Down-left | Add9 |
| Left | 7sus4 |
| Up-left | Half-diminished 7th |

**Chromatic**

| Direction | Chord |
|---|---|
| Up | Minor-major 7th |
| Up-right | Altered dominant |
| Right / Left | Key up / down one semitone, once per push, also with a chord held |
| Down-right | Half-diminished 7th |
| Down | Maj13 |
| Down-left | 6/9 |
| Up-left | Dom7b9 |

**Borrow** changes the root as well as the quality:

| Direction | Chord | Example in C |
|---|---|---|
| Up | Same root as dominant 7th (secondary dominant) | Button 2: D7 |
| Up-right | Root a whole step down, dominant 7th (backdoor) | Button 1: Bb7 |
| Right | Root a semitone up, diminished 7th (passing) | Button 4: F#dim7 |
| Down-right | Same root, half-diminished 7th | Button 2: Dm7b5 |
| Down | Parallel major/minor | Button 4: Fm |
| Down-left | Major buttons take min7, minor buttons maj7 | Button 4: Fm7 |
| Left | Root a semitone down, major | Button 2: Db |
| Up-left | Root a tritone away, dominant 7th | Button 5: Db7 |

**OG** is Default with the older ninth voicing: the ninth chords double the
third on top instead of adding the ninth. Chord names are the same as Default.

## Sounds

Hold Sound and push left/right to browse; the sound changes after a short
pause. Sound + chord button selects one directly:

| Button | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| Sound | Saw | Sine | FM E.Piano | FM HX7 | Strings | Clarinet | FM Bell |

The full list, by AMY engine:

| Engine | Sounds |
|---|---|
| Oscillators | Saw, Sine, Triangle, Square, SawSquare |
| DX7 patches | FM E.Piano, FM Bell, FM HX7, Wurli, Vibraphone, Acoustic, Harp, Robbo |
| Juno patches | Strings, Flute, Brass, Clarinet, Vox Ahh, Humming, Shutter, Juno Poly, Ocean Pad |
| PCM | Mic Sample (the last recording), User Sample (AMY's built-in sample) |

Six musical voices play each chord. With `STEREO` on, each voice has an
opposite-panned, slightly detuned partner; off, the output is mono.

## Sound/FX menu

Hold Sound, push up/down to choose a row and click the joystick to toggle or
step it.

| Row | Values |
|---|---|
| `REVERB` | Off, on |
| `DELAY` | Off, 1/4, 1/8, 1/16, 1/16T (tempo-synced) |
| `CHORUS` | Off, on |
| `STEREO` | Off, on (default on) |
| `FILTER` | Off, on (default on); low-pass, cutoff on Mode + wheel |
| `TREMOLO` | Off, 1/4, 1/8, 1/16, 1/16T, 1/32 (tempo-synced) |
| `FLANGER` | Off, on |
| `LFO` | Off, low, medium, high pitch vibrato |
| `JOYSTICK` | Default, Extended, Chromatic, Borrow, OG |
| `VOICE LEAD` | Off, on |
| `BASS MODE` | Off, root, slash |
| `VOICES` | 8 (all six voices), 4, 2, 1 |
| `ADSR` | Long, Short, Swell, Pluck, Touch (default), Sustain |
| `GLIDE` | Off, fast, medium, slow |
| `SCALE` | The seven scales above |

ADSR presets (attack / decay / sustain / release):

| Preset | A | D | S | R |
|---|---:|---:|---:|---:|
| Long | 800 ms | 1000 ms | 70% | 2000 ms |
| Short | 100 ms | 100 ms | 100% | 120 ms |
| Swell | 800 ms | 300 ms | 80% | 2000 ms |
| Pluck | 5 ms | 80 ms | 0% | 180 ms |
| Touch | 25 ms | 260 ms | 66% | 450 ms |
| Sustain | 200 ms | 300 ms | 85% | 3000 ms |

### Wheel

| Hold | Wheel sets |
|---|---|
| Nothing | Master volume |
| Key | Attack, 1–2000 ms |
| Sound | Release, 1–5000 ms |
| Mode | Filter cutoff, 20 Hz–20 kHz |
| A track button in Mixer mode | That track's volume |
| Nothing, in Mic Sample mode | Microphone gain, 0.5x–10x |

## Tempo

120 BPM at start, range 40–300. Hold Mode, push up for the BPM page, then
left/right to change it (up or down leaves the page). Tapping Mode three or
more times sets the tempo from the taps. Delay, tremolo, arpeggio, repeat,
drum loops, auto-drum and the metronome follow it.

## Play modes

Hold Mode and push left/right to browse, or press Mode + chord button for the
first seven. Hold Mode and push down to step the mode's own parameter.

| Button | Mode | Behaviour | Mode + down |
|---|---|---|---|
| 1 | Play | Chords sound while held; several layer | — |
| 2 | Strum | Notes roll in one by one | Slow 120 ms, medium 80 ms, fast 40 ms |
| 3 | Lead | Monophonic, root note only | — |
| 4 | Drone | A press sustains the chord until another button or a mode change | — |
| 5 | Arpeggio | Tempo-synced arpeggio of the held chord | Rate |
| 6 | Repeat | The held chord gated at a tempo-synced rate; release capped at 200 ms | Rate |
| 7 | Mic Sample | See below | — |
| | Drum Mode | Buttons are drum pads | Next kit |
| | Drum Loop | Buttons start drum patterns | Next variation |
| | Auto Drum | Pads repeat at a rate set by the joystick | Next kit |
| | Mixer | Looper track control | — |

Rates for arpeggio and repeat: 1/1, 1/2, 1/4, 1/8 (default), 1/16, 1/16T,
1/32, swing 8th and swing 16th.

### Arpeggio

Mode + buttons 1–6 select the pattern: up, down, up/down, down/up, random,
fingerpick. Mode + button 7 cycles the layering: arpeggio only, chord plus
arpeggio, or rhythmic chord plus arpeggio.

### Mic Sample

The microphone records into RAM; nothing is stored. Turn the wheel to set the
gain, hold button 1 to record up to 3 seconds and release to stop. The sample
is pitch-detected and tuned to C, and the firmware switches to
Lead mode so the buttons play it chromatically. If no pitch is found, the raw
recording plays. Details in [mic sampling](mic-sampling.md).

### Drums

Six kits (Tight, X0X, X9X, Lynn, KR-78, Trap) and seven voices on the
buttons: kick, alternate kick, snare, closed hi-hat, tom, bell, open hi-hat.

- Drum Mode: buttons play the pads; Mode + button 1–6 picks the kit (7 is
  Tight again). Holding
  a pad while the joystick is pushed repeats it, as in Auto Drum.
- Drum Loop: buttons 1–7 start Rock, Disco, Reggae, Funk, Hip-Hop, Electro or
  Jazz; the same button stops it. Hold a button and push up/down, or hold
  Mode and push down, for one of eight variations (original, ghost notes,
  busy hats, syncopated kicks, fills, half-time, double-time, jazz).
  Left/right changes the kit. A
  running loop keeps playing in other modes and locks to the looper's grid.
- Auto Drum: hold pads and push the joystick: up 1/4, right 1/8, down 1/16,
  left 1/32, up-right and up-left swing 8th, down-right swing 16th, down-left
  1/16 triplet.

## Looper

Six mono tracks of up to 20 seconds each in PSRAM. Track 1 sets the loop
length; the others record exactly one loop, starting at the loop point.

Click the joystick to open the looper screen; on it, each click steps the
current track: empty → waiting → recording → looping.

- While a track waits, left/right set the length: 1–8 bars (default 4) after
  a four-beat count-in, or 0 for free length.
- Otherwise left/right select the track, down pauses or resumes all tracks
  and up switches the recording metronome.
- Stopping track 1 early snaps it to the nearest whole bar (or beat in free
  length). Layers always end at the loop point.
- Clicking a looping track turns it off and the next click clears it; for
  track 1, which sets the loop, that click clears all tracks. Hold Key and
  click to clear all tracks at any time.
- After a recording the next empty track is selected.
- Holding a chord while the screen is open plays the joystick as usual.

### Mixer

Buttons 1–6 are the tracks: a press mutes or unmutes, holding one and turning
the wheel sets its volume, and holding one and clicking solos it. Button 7
switches the metronome. A click with no track held pauses or resumes.

## Not stored

Only joystick calibration survives a restart. Key, scale, tempo, sound,
effects, looper tracks and the mic sample start from their defaults.
