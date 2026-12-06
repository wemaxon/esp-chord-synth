# esp-chord-synth

IDF-native pocket chord synthesizer firmware for the WT0132P4-A1 board
(ESP32-P4), the only supported hardware. It is built on the AMY synthesizer;
[features](docs/features.md) describes what it does.

## Build

```sh
git submodule update --init --recursive
python3 tools/amy_patches.py            # fresh checkout; --check on a patched one
idf.py -B build/p4 build                # ESP-IDF 6.0.1 shell
idf.py -B build/p4 -p /dev/ttyACM0 flash
python3 tools/check.py                  # native tests (Linux/WSL2)
python3 tools/hil.py                    # hardware tests on a connected board
python3 tools/check.py --firmware       # plus warning-free firmware builds and sizes
```

The firmware is layered into `domain/` (pure logic), `board/` (WT0132P4-A1),
`engine/` (AMY adapter and audio task) and `app/` (application and UI); see
[architecture](docs/architecture.md). Build details, ownership rules and
device acceptance are in [maintenance](docs/maintenance.md).

## Features

### Diagnostic Mode

Hold `MODE_MENU` while the device boots to enter diagnostic mode. Normal playback
does not start in this mode; the firmware keeps the input service running and
shows live switch and joystick state on the OLED.

The diagnostic screen shows:

- `SW`: chord buttons as `1..7` or `.`, followed by `K`, `M`, `S`, and `J` for
  key, mode, sound, and joystick click.
- Raw ADS1115 joystick X/Y readings.
- Normalized joystick X/Y values, shown as roughly `-100..+100`.
- `ENC`: the wheel position in detents.
- Press `MODE_MENU` to switch to `DIAG MIC INPUT`.
  This page shows independent raw left/right I2S peaks, the selected capture
  channel, received-frame count, and RX errors. It also logs one-second peak
  windows and dumps the codec registers once when the page is entered. Press
  `MODE_MENU` again to return to the controls page.
- Joystick direction: `CENTER`, `UP`, `UP_RIGHT`, `RIGHT`, `DOWN_RIGHT`,
  `DOWN`, `DOWN_LEFT`, `LEFT`, or `UP_LEFT`.
- Calibration state: `IDLE`, `RANGE`, `SAVED`, `RESET`, or `ERROR`.

Diagnostic controls:

- Press joystick click while the stick is centered to capture the center point
  and start range capture.
- Move the joystick through its full travel in all directions while the
  calibration state is `RANGE`.
- Press `SOUND_MENU` to save the captured calibration to NVS.
- Press `KEY_MENU` to erase saved calibration and return to board defaults.

OLED updates are queued as low-priority page writes on the control bus.
PCF8575 key scans and ADS1115 joystick reads use high-priority bus jobs, so
display refreshes should not block input servicing for a full OLED frame.

### Joystick Calibration

Joystick calibration maps raw ADS1115 readings to normalized axis values used by
the joystick direction classifier and chord-quality modifier. Calibration lives
in RAM while running and is persisted in NVS only when saved. The NVS namespace
is `joy_cal` and the key is `data`.

Stored calibration (format version 2) contains a magic/version header and the
raw minimum, center and maximum of each axis. Axis inversion and the dead-band
width are board constants. On boot, the firmware loads the saved calibration if
it is present, has this version and is valid; otherwise it uses the board
defaults (`BOARD_JOYSTICK_*` in `main/board/pins.h`). Calibrations saved by
earlier firmware (version 1) are ignored: recalibrate once after updating.

Normalization treats the stick as one round vector:

- Each axis is scaled from `center_raw` to `max_raw` / `min_raw`, clamped to
  `-1.0..+1.0`, and inverted if configured. There is no per-axis dead band.
- A circular dead band of `BOARD_JOYSTICK_DEADZONE` (a fraction of the
  calibrated travel) zeroes small movements and rescales the rest without changing its angle.

Direction classification matches the modifiers' circular layout:

- `CENTER` is a circle: a direction engages at radius 0.70 and releases
  below 0.55, the same travel in every direction.
- The eight directions are equal 45-degree sectors centred on up, up-right,
  right, and so on. A held direction keeps 8 degrees of extra sector width so
  wobble at a boundary does not flip the modifier.
- The thresholds live in `main/domain/input.c`.

Saved calibration is accepted only when `min_raw < center_raw < max_raw` for
both axes. Invalid saved data is ignored and board defaults are used.

### Wheel Input

The logical wheel controls master volume. Holding Key, Sound, or Mode while
turning controls attack, release, or filter cutoff; holding a mixer track
controls that track's volume.

WT0132P4-A1 uses the ESP32-P4 PCNT peripheral for full quadrature decoding:

- Encoder phase A: GPIO17
- Encoder phase B: GPIO18
- Encoder common: GND
- External pull-ups on both phase signals (internal pulls are disabled)
- Four PCNT counts per detent and a fixed 2% change per detent

The encoder is relative to the active target, so selecting another target does
not move it until the encoder is turned.

### Mic Sample

WT0132P4-A1 uses ES8390 RIN1/ADC2 and full-duplex I2S for the RAM-only Mic
Sample mode. The wheel sets logarithmic `0.5x..10x` mic gain; hold chord button
1 to record up to 3 seconds, then release to pitch-detect, normalize the sample
reference to C, and switch to Lead mode. Unpitched material remains playable as
a raw sample. Wiring, architecture, and hardware validation are documented in
`docs/mic-sampling.md`.

### Voices

Six musical voices, each with an opposite-panned, slightly detuned companion
oscillator (twelve AMY oscillators, or two patch synths for Juno/DX7 sounds)
while the STEREO setting is on.

### Joystick Chord Modes

The chord engine supports five joystick mode mappings:

- `DEFAULT`: maj/min flip, dom7, maj7/min7, ninths, sus4, 6/sus2,
  diminished, and augmented.
- `EXTENDED`: maj/min flip, dom7#9, 7sus4, add11, half-dim7, dom9,
  add9, and min11.
- `CHROMATIC`: minMaj7, maj13, half-dim7, 6/9, maj7#11, dom13,
  dom7b9, and dom7alt. Horizontal gestures shift the key once per direction
  edge, including while a chord is held.
- `BORROW` and `OG`: borrowed-root modifiers and the original extended voicings.

In the Sound/FX menu, select `JOYSTICK` and press joystick click to cycle
`DEFAULT -> EXTENDED -> CHROMATIC -> BORROW -> OG`.

The automatic instrument loudness workflow and its real-time constraints are
documented in `docs/level-calibration.md`.

## License

The firmware is released under the [BSD Zero Clause License](LICENSE).

Third-party parts keep their own licenses: [AMY](https://github.com/shorepine/amy)
(`components/amy/amy`, a submodule) and its patch in `components/amy/patches`
are MIT; ESP-IDF is Apache-2.0. Firmware images include AMY, so distributing
one requires AMY's MIT notice.
