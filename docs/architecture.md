# Firmware architecture

One board (WT0132P4-A1, ESP32-P4), four layers in `main/`, drivers in
`components/`. Dependencies point downward only; a module includes headers
from its own layer or from layers drawn below it.

```
app/      application: tasks, play/menu policy, OLED UI, diagnostics
  │       (hil/: hardware-test console commands, test builds only)
  ├────────────────────────┐
  ▼                        ▼
engine/   AMY adapter,     board/   WT0132P4-A1: bring-up, control bus,
          audio task,        │      switches/joystick/wheel, display,
          looper service     │      joystick calibration (NVS)
  │  └── audio format ──────►│
  ▼                          ▼
domain/   pure C11 logic     components/  drivers (es8390, pcf8575,
          (native tests)                  ads1115, pocket-oled), amy,
                                          hil_console
```

`board/` sits on the drivers, `domain/input` (switch vocabulary, debounce,
joystick math) and `domain/timing` (deadlines). In `engine/`, only the audio
task uses `board/board.h`, for the audio format (sample rate, microphone
slot). `app/` may use everything below it. State is private to its module;
the only module-wide declarations are `board/internal.h`, `engine/internal.h`
and `app/internal.h`, each for its own layer's files. Time in the domain is milliseconds or audio frames; randomness is
passed in.

## components/ — drivers

| Component | Responsibility |
|---|---|
| es8390 | ES8390 codec: clocks, DAC, RIN1 microphone input and gain |
| pcf8575 | 16-bit I/O expander (the switches) |
| ads1115 | ADC (joystick axes) |
| pocket-oled | SSD1306 128x64 framebuffer and text |
| amy | upstream AMY synthesizer (patched only via `components/amy/patches`) |
| hil_console | line console with JSON replies for hardware tests (test builds) |

## domain/ — pure logic

| Module | Responsibility |
|---|---|
| input | switch/event vocabulary, debounce, event queue, joystick direction classifier, axis normalization, radial dead band, encoder detents |
| chords | chord construction: scales, modifiers per joystick mode, inversions, bass, voice leading |
| chord_pad | the seven buttons: octave/inversion/lock state, held chords, voice anchor, key and octave stepping, layering |
| play | play modes; strum, arpeggio and repeat clocks (each tick returns the engine action to take); rhythm intervals; arpeggio steps |
| sound | sound catalogue and the browse-then-apply selection |
| settings | Sound/FX rows, level tables (ADSR, glide, delay, tremolo, LFO, voices), wheel ranges, effects state, LFO/tremolo phase |
| menu | input routing, Key/Sound/Mode menus, looper screen navigation |
| tempo | BPM and tap tempo |
| wheel | relative wheel deltas and percent steps |
| mixer | Mixer mode buttons (select, mute, solo, metronome) |
| drums | kits, voices, loop styles, variations and their 16-step patterns |
| drum_modes | Drum Mode pads, Drum Loops, Auto-Drum; returns the voices to hit |
| beat | drum-loop transport on the frame clock, exact step grid, per-block scheduler, lock-free mailbox |
| timing | exact rational tempo grid (steps, bars); wrap-safe millisecond deadlines |
| numeric | clamps and wrap-around index stepping |
| looper | looper core: six tracks, count-in, bars/free length, layers, pause, mute/solo, mixing; view and snapshot |
| looper_track, looper_take | one track and its mix helpers; latency-shifted take with seam crossfade |
| handoff | lock-free hand-over to and from the audio task: SPSC queue and triple-buffered snapshot store, any element size |
| metronome | beat clicks on the frame clock |
| mic_dsp, pitch | microphone channel extraction/gain; YIN pitch detection |
| level_gain | generated per-sound and per-drum gain table |
| envelope | ADSR value type |

## board/ — WT0132P4-A1

| Module | Responsibility |
|---|---|
| board | bring-up (amplifier, codec, full-duplex I2S, control bus, controls, display); accessors; private pin map `pins.h` |
| control_bus | one task runs all control-bus I2C; input scans before display pages |
| controls | 20 ms acquisition task: expander switches (on the interrupt line), joystick, wheel; events; virtual input for tests |
| encoder | PCNT quadrature decoding |
| joystick_cal | active joystick calibration and its NVS blob (`joy_cal/data`, version 2) |
| display | cooperative OLED flush and row/line helpers |

## engine/ — AMY adapter and audio pipeline

| Module | Responsibility |
|---|---|
| engine | public synth API; lifecycle, graph lock, sound and voice-limit changes, mic sample install, drum hits, render hooks |
| voices | raw/patch notes, the six musical voices, stereo pairs, chords |
| patches | patch synth allocation, pan and runtime controls |
| fx | bus effects, filter, LFO/tremolo, envelope, glide, master volume |
| programs | how each sound plays on AMY; chord-to-voice mapping |
| events | AMY event builders |
| flanger | flanger in AMY's bus post-process hook |
| audio | audio task: schedule, render, loop mix, tap, I2S write/read (engine-private) |
| looper | looper service: PSRAM buffers, command queue, view store, statistics |
| beat | plays each block's drum-loop hits at their sample offsets |
| drum_kits | kit sample table and level; plays one drum voice |
| mic | microphone capture state machine and PSRAM buffer |
| perf | periodic audio-task timing log |
| meter | loudness meter, installed as the audio tap (level-calibration builds only) |

## app/ — application

| Module | Responsibility |
|---|---|
| app | application task, event dispatch, snapshot service, beat grid, start |
| play | chord buttons, play modes, drums, mixer, mic-sample mode |
| sound_fx | sound selection, Sound/FX settings, effect toggles |
| menus | Key/Mode menus, joystick routing, wheel, tempo, looper screen |
| playback | applies the play clocks' actions to the engine |
| mic | finalizes a captured sample (pitch, install) |
| ui | OLED model from the app state and its drawing task |
| diag | diagnostic mode (MODE held at boot): controls, microphone, joystick calibration |
| level_cal | loudness fixture sweep (calibration firmware only) |

`main/hil/` holds the hardware-test console commands (`CONFIG_HIL_CONSOLE`).
`main/main.c` initializes NVS and the board, then runs diagnostics or
calibration if requested and starts the app.
