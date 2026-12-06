# Firmware maintenance

## Build and check

Use the pinned AMY submodule and an ESP-IDF environment (validated with
6.0.1). Do not switch dependency revisions as part of a firmware build. The
only target is ESP32-P4 / WT0132P4-A1; `sdkconfig.defaults` holds its complete
configuration (target, chip revision, flash, PSRAM, partitions, 1 kHz tick,
-O2) and each build directory keeps its own `sdkconfig`. From the repository
root:

```sh
idf.py -B build/p4 build          # production firmware
idf.py -B build/p4 size
idf.py -B build/level-cal -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.level-cal" build
python3 tools/check.py --firmware  # native checks, then both images: fails on any warning, prints Flash/DIRAM
```

Overlays: `sdkconfig.test` (hardware-test console, used by `tools/hil.py`) and
`sdkconfig.level-cal` (loudness calibration firmware). See
[architecture](architecture.md) for the layers and modules.

Native tests run on Linux (Ubuntu 24.04 / GCC 13 validated), including WSL2.
Install `build-essential`, `cmake` (3.24+), `ninja-build` and `python3`, then
run everything from the repository root:

```sh
python3 tools/check.py
```

It configures, builds and runs the CTest suites in the `native-debug` and
`native-release` presets (JUnit results in `build/<preset>/results.xml`) and
runs `tools/level_calibration_check.py`. CTest builds each suite from
production C as separate translation units with the real standard library and
production atomics; assertions stay active in Release. Every `domain/` module
has a suite; board and app units with SDK boundaries (joystick calibration
NVS, mic finalize, the PCF8575 driver, the HIL JSON writer) run
against the doubles in `tests/native/fakes/esp_idf`, which are unit-test
boundaries, not an ESP-IDF emulator. AMY event tests use upstream event
declarations and initialization, intercepting only enqueue through the
linker. These tests do not establish scheduler, concurrency or hardware
parity.

The firmware patch, including `src/amy_prng.h`, is captured under
`components/amy/patches`. After initializing a fresh pinned submodule, run
`python3 tools/amy_patches.py` explicitly before building firmware or native
tests. On an existing patched checkout, use `python3 tools/amy_patches.py
--check`. Neither command resets local changes. CI applies the same patch and
runs both presets. Missing dependencies fail the build.

Compare build warnings, binary size, RAM use and the audio-task perf log
before and after behavior-sensitive changes: `tools/check.py --firmware` prints
Flash and DIRAM, and `python3 tools/perf.py` (test firmware on the board)
summarises the perf log while a beat, a loop recording and chords run.

### Hardware-in-the-loop tests

`python tools/hil.py` (from an ESP-IDF shell, serial port free) builds the test
firmware in `build/p4-test` from `sdkconfig.test`, flashes it and runs
`tests/hil` against the board; `--no-flash` reuses the flashed firmware and
names select tests (`python tools/hil.py test_chords`). Captured audio is saved
as WAV in `build/hil`. Normal builds do not contain the console.

The firmware offers neutral ports; test code only uses them:

- virtual input (`controls_set_virtual_switch`, `controls_set_virtual_joystick`):
  virtual switches enter before debounce, the virtual joystick before the
  direction classifier, so input handling is exercised too;
- `synth_app_snapshot`: a typed copy of the app state, taken on the app task;
- `synth_looper_get_clock` / `synth_looper_get_snapshot`;
- the audio tap (`synth_amy_audio_set_tap`), installed only while capturing.
  A tap sees every block at three stages (block begin, dry, output); the
  level-calibration firmware installs the loudness meter the same way.

`components/hil_console` is generic and knows nothing about the synth: a line
console on the USB-Serial-JTAG console (ESP-IDF `esp_console` registry), a small
JSON writer with escaping (`hil_json.h`, native-tested), reply helpers and the
built-in `ping` and `reboot`. Every command sends exactly one reply line, `@`
plus JSON, so logs can interleave; bulk data precedes it as `@=` base64 lines.
Its own option `CONFIG_HIL_CONSOLE` (set by `sdkconfig.test`) gates its sources.

`main/hil/` holds this firmware's commands, compiled only with that option:
`press`/`release <1-7|J|K|M|S>`, `joy <x> <y>|off`, `state` and
`capture <output|synth> <ms>` (mono audio plus the looper frame of its first
sample, so audio can be compared with the beat and loop grid). A new command is
one handler in `main/hil/` and one line in its table in `hil_app.c`. Normal
builds contain none of it; the unused ports are dropped by the linker.

Tests use only the standard library and pyserial (`tests/hil/device.py` client,
`analysis.py` checks, `base.py` navigation). A new bug gets a scenario here.

## VS Code devcontainer

Use Docker Desktop and the Dev Containers extension, then choose **Reopen in
Container**. The checked-in container pins ESP-IDF `v6.0.1`, installs the native
GCC/CMake/Ninja tools, and keeps `build/` in a named Docker volume so Windows
and Linux CMake files are never mixed. The container starts as root because the
ESP-IDF image and mounted workspace otherwise produce ownership failures; it is
used only for development, not as a production runtime.

After the container opens, apply or verify AMY explicitly:

```sh
python3 tools/amy_patches.py       # fresh pinned submodule
python3 tools/amy_patches.py --check  # already patched checkout
```

Run **Tasks: Run Task** in VS Code. The useful tasks are `Native: Debug tests`,
`Native: Release tests`, `Tests: all native and repository checks`, `P4: build
firmware (container)`, and `P4: size report (container)`. P4 flashing is not an
automatic task; connect the board and run an explicit `idf.py -p PORT flash`.
The container exposes no serial device by default. Add a deliberate
`--device=/dev/ttyACM0` run argument only when the P4 board is connected under
WSL2/Docker Desktop.

## Ownership and compatibility

AMY is pinned to upstream tag `1.2.172` (`5e7c4c64`). Firmware uses the supported
`BLOCK_SIZE_BITS=8` setting and AMY's fill-task priority, retaining 256-frame
blocks and the existing task priority. Multicore completion uses upstream's
dedicated semaphore. Keep `platform.multithread=0`: this firmware owns I2S
pacing and calls `amy_update()` from its own audio task.

Local AMY patches still required at this revision are ESP-IDF task signatures,
the reserved-oscillator null check in all-notes-off, oscillator-local random
streams, and EQ allocation cleanup on bus reset. The Windows Python build
adjustments are also retained. Do not remove these based only on similar
upstream fixes in other code paths. A prebuilt local Python extension must be
rebuilt before using it with this revision; firmware does not use that binary.

The chorus requests 512 samples explicitly to preserve the old implementation's
effective sweep; older AMY ignored the configured 320-sample span. Upstream's
filter-state reset and voice-reference bounds fixes are retained. Distortion
and time-stretch APIs are available but are not enabled by existing controls.
Recheck chorus, filter transitions, PCM playback, allocation headroom, and
multicore audio timing on hardware after dependency upgrades.

- `main/` is layered (see [architecture](architecture.md)): `domain/` pure
  logic, `board/` the WT0132P4-A1 integration, `engine/` the AMY adapter and
  audio task, `app/` the application. Dependencies point downward only;
  `domain/` includes nothing from ESP-IDF, FreeRTOS or AMY. Local components
  own hardware protocols.
- `components/amy/amy` is an upstream dependency. Preserve local platform
  patches; upgrades belong in separate changes.
- The application task owns application state and updates every 20 ms.
  Sound browsing applies after 180 ms unless playback requires an immediate change.
- Gray/Red/Yellow act on a held chord button (octave down/up, inversion/lock)
  only after it has been held 150 ms. A near-simultaneous press is the
  function+chord combo (Red: mode/arp, Yellow: sound). Menu joystick steps fire
  once per push: diagonals between cardinals do not re-arm, center does.
- Control acquisition takes priority over cooperative OLED writes. The
  expander is read when its interrupt line is low or a debounce is due. The
  control queue holds 15 events and overwrites the oldest when full.
- Every peripheral is required: a missing codec, OLED, ADS1115 or PCF8575
  fails startup with a log line naming it.
- Headers expose what their callers use; a function without callers is
  removed. Declarations for one layer's own files live in `board/internal.h`,
  `engine/internal.h` and `app/internal.h`.
- The joystick calibration blob is `joy_cal/data`, version 2 (magic, version,
  min/center/max per axis). A blob of another version or size is ignored and
  the board defaults apply; there is no migration. Change the layout only
  together with a version bump.
- Keep allocations, logging, NVS, I2C, and blocking locks out of audio callbacks.

### Audio buses

AMY runs two buses (`max_buses = AMY_BUS_COUNT`, see `engine/events.h`).
Bus 0 carries the musical synth: patch synths, raw and PCM voices, and the
user's reverb, delay, chorus and flanger. Bus 1 carries the drums only and has
no effects. Master volume is a per-bus AMY setting and is sent to both buses.

Juno ROM patches end with a global EQ/chorus phrase (`x...k...`); AMY 1.2.172
applies it to the bus of the synth being loaded, so it only colours bus 0. Each
sound change first resets bus 0 to flat EQ and no chorus, so DX7 and raw sounds
do not inherit the previous Juno patch's EQ. When the user's Chorus is on it is
re-sent after every patch load and wins over the patch; when it is off, a Juno
patch's own chorus remains. The flanger runs in AMY's bus post-process hook on
bus 0, after reverb and before the final mix; its time is still reported as
`flanger_us` in the perf log. Drum level calibration predates this split and
was measured through bus 0's effects state; re-run it on hardware.

### Chords

`domain/chords.c` owns pure chord construction, formula/name metadata,
inversions, and bounded voice-leading search. `domain/chord_pad.c` supplies
held-button, lock, and bass context; the application (`app/menus.c`) owns
edge-triggered key changes. `engine/programs.c` alone reduces the result to six
musical voices. Keep note order by musical role, not pitch:
inversions change pitches without rearranging root/third/fifth slots.

The behavior is specified in [features.md](features.md). Default, Extended,
Chromatic, Borrow, and OG are exposed. Chromatic horizontal gestures transpose
once per direction edge, including held chords. Borrow shifts the chord root,
not the selected key. A Chord Lock stores its key and stays pinned to it; key
steps that carry the global octave (B/C) are cancelled per lock so the locked
pitch does not jump, while deliberate global octave changes still move it.
Joystick modes and chord modifiers keep their enum values; new ones are appended.
`synth_scale_t` keeps values 4-6 free for major/minor pentatonic and blues.

Deliberate policies:

- Default Down-right is a true ninth (seventh plus ninth); on the diminished
  button it plays m7b5. Extended add9 remains distinct. OG replaces the ninth
  with the doubled third and keeps the Default names; its diminished variant
  is m7b5 plus the doubled third.
- Default Left turns major and minor chords diminished and the diminished
  chord minor. Up (flip) on the diminished chord gives minor, and sus/aug
  directions on it use the same formulas as other chords.
- Seven scales are offered: Major, Natural/Harmonic/Melodic Minor, Dorian,
  Mixolydian, Lydian. Each button stacks the scale's own third and fifth on
  its degree. Augmented degrees (harmonic/melodic minor III+) take the major
  column for joystick modifiers. Major Pentatonic, Minor Pentatonic and Blues
  (values 4-6, left as a gap in `synth_scale_t`) are not offered: five- and
  six-note scales need a defined seven-button chord table first.
- Eleven play modes exist. There is no sequencer, rhythm game, ear trainer or
  tuner, and no placeholders for them in the mode menu.
- Per-button and global octave shifts are both -2..+2. Where combined shifts
  exceed MIDI, the root folds down whole octaves before voicing.
- Inversions are per button only; there is no setting for all seven.
- Voice leading picks among the three inversions in the button's own register,
  minimizing sorted pitch movement
  with a mean-register penalty. It never shifts octaves, so the register cannot
  walk over a progression and per-button octaves hold; an earlier search over
  adjacent octaves climbed ~1.3 octaves on circle-of-fifths loops. Equal scores
  prefer the requested inversion. With no history, manual inversion applies.
- At MIDI boundaries the entire voicing shifts by octaves, not individual notes.
  Invalid requests leave output unchanged. An unrepresentable bass below the
  chord is rejected. Bass normally uses root minus two octaves or the slash degree.
- Six chord tones plus bass omit the fifth-position tone, preserving all three
  extensions. Layered multi-button
  chords retain the existing button-order priority and capacity limits.

Tests execute production construction, application chord helpers, and voice
assignment. Pitch-class expectations cover all keys, degrees, modifiers,
inversions, and bass modes; explicit vectors cover names, pitches, scales,
Borrow/OG, register limits, pinned locks, slash bass, and voice leading.

### Looper

The looper core (`domain/looper.c`) holds six tracks, transport and
metronomes in one explicit struct; the engine service (`engine/looper.c`)
owns the instance and its mono `int16_t` PSRAM buffers on the audio task. The application sends commands
through a 32-entry SPSC queue; commands apply at audio-block boundaries. Full
queues reject new commands with `ESP_ERR_NO_MEM` without reordering accepted work.
Three snapshot slots publish coherent views. A writer skips publication if
both alternative slots are pinned; it never waits for readers.

Loop length: track 1 sets it and every other track syncs to it. The looper starts in 4-bar mode with a 4-beat count-in; 1–8 bars stop on
their own, 0 is free length. A stop click on the first loop snaps it to the
nearest whole bar (bar mode) or beat (free): rounding up keeps recording to that
point, rounding down starts the loop at once. Layers start at the loop point and
are always exactly one loop long; a stop click shows ENDS AT LOOP. Fixed bar
lengths and drum steps use shared rational timing.

Takes (`domain/looper_take.c`) treat the loop as a circle. Capture is shifted by a
fixed 90 ms record latency (I2S output buffering plus button-to-sound path), so
playing against the click you hear lands on the beat. The loop start is stored
raw; the last 50 ms crossfade (equal power) into the audio captured just before
position 0, which is what leads into it when the loop wraps, so the seam is
continuous and slightly early notes land at the loop end. Do not reintroduce the
old midpoint seam blend; it dulled the downbeat. The take outlives the track's
RECORDING state by the latency and finishes the body before it is played.
While a take is in progress the joystick plays (modifiers, key) and does not
navigate the looper. Sound changes release musical voices
without releasing or reallocating the reserved drum oscillators.

Beats are never recorded. Takes capture the synth bus only (copied in AMY's
bus post-process hook at output level); drum loops keep playing live on the
drum bus. One clock keeps them together: the drum transport runs on the
looper's audio-frame clock (`synth_looper_get_clock`), a beat started over a
loop locks to the loop's position 0, and a recording armed over a running beat
starts on its next bar (bar mode, after a full count-in) or beat (free length).
Resuming paused loops rejoins that grid, since the beat keeps running. Tempo
changes with recorded loops break the shared grid.

Drum loop hits are sample-accurate. The app only describes the beat (pattern,
kit, grid origin, tempo) and publishes it lock-free (`synth_beat_publish`);
right before each render the audio task (`engine/beat.c`) asks the scheduler
in `domain/beat.c` for the hits inside that block and sends each hit with its AMY `sample_offset`. Scheduling
continues from where the previous block ended, so republishing never replays
or skips a step; only a fresh start may play its first step up to 40 ms late
(the app lags the audio clock). `sample_offset` applies to fresh PCM starts
only, so drum hits rotate through 16 reserved oscillators. Drum pads and
Auto-Drum trigger from the app loop: `domain/drum_modes` returns the voices
and the app plays them.

## Device acceptance

Hardware timing and parity for the looper ownership, drum capture, instrument
browsing over drums, and coherent input publication still require confirmation.
Host tests alone do not close these checks.

Check boot/diagnostic modes, press/release and simultaneous inputs,
OLED responsiveness, calibration save/reset/reboot, playback/effects, and wheel
behavior. Check [microphone sampling](mic-sampling.md) on WT0132P4 and
[level calibration](level-calibration.md) when changing those paths.

Profile WT0132P4 for at least five minutes per scenario:

1. Idle synth; record and manually stop a FREE track.
2. Record 1-, 2-, and 8-bar drum tracks at 127 BPM; listen through 20 wraps.
3. Record over a running built-in beat: the beat must keep playing and stay on
   the loop's bars for minutes, and must not be audible in the recorded track.
4. Play six synchronized tracks while changing selection, volume, mute, solo,
   pause, bars, BPM, and metronomes.
5. Browse raw and patch sounds over a running beat while exercising OLED/input.
   The beat's tone must not change with the selected sound or effects.

Require no underruns, watchdog resets, stuck notes/tracks, drift, doubled beats,
altered transients, or interaction-induced gaps. Performance logs must show
`slow=0`, cycle `over=0`, `looper_over_budget=0`, queue `rejected=0`,
`latency_blocks<=1`, and `snapshot_skipped=0`. Snapshot retries must not produce
torn/regressing UI state. Record revision, board, configuration, duration, worst
log line, and results in the change's review artifacts.

## WT0132P4 wiring

The board header is authoritative for firmware defaults. ES8390 uses codec I2C
SDA GPIO10, SCL GPIO9, address `0x10`; I2S MCLK GPIO6, BCLK GPIO5, WS GPIO3,
TX GPIO4, RX GPIO2. GPIO2 also establishes the codec address at startup.
Audio is 44.1 kHz, 16-bit, with 100% codec startup volume. Controls use a separate
I2C bus on GPIO29/30. The amplifier shutdown signal is GPIO54.

The documented custom line-out wiring uses LOUTP/ROUTP through 0 ohm, 1 uF AC
coupling, and 4.7 ohm series resistors; LOUTN/ROUTN are disconnected. Check the
actual board revision before using these wiring details. For clock diagnosis,
nominal MCLK is 11.2896 MHz, BCLK 1.4112 MHz, and LRCK 44.1 kHz. Use boot
diagnostics and microphone channel peaks to distinguish codec/input issues
from playback issues; do not restore historical DAC-only bring-up settings.

### Datasheets

Vendor documents are not kept in this repository; get them from the vendor.

- WT9932P4-TINY board (WT0132P4-A1 module), Wireless-Tag: user guide V1.0
  and module datasheet. Board summary and pin defaults:
  [Arduino-ESP32 TINY boards](https://docs.espressif.com/projects/arduino-esp32/en/latest/boards/wireless-tag-tiny.html).
- ES8390 audio codec, Everest Semiconductor: datasheet Rev 1.0 (2024-04-02),
  from [everest-semi.com](https://www.everest-semi.com) or distributors
  ([LCSC C42405905](https://www.lcsc.com/product-detail/C42405905.html)).
