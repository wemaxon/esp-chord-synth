# Follow-ups

Known problems and deferred work. Add an entry instead of a TODO in code;
delete it when it is done. Newest at the top of each section.

## Possible bugs

- **Tempo change during count-in or recording without a beat.** Each looper
  click carries the current tempo, but between clicks the looper only hears
  of tempo changes through `app_publish_beat_grid` (app/app.c), which skips
  them while the drum loop is stopped. A tempo change after arming, with no
  beat running, may therefore leave the count-in and the bar length at the
  old tempo. Predates the 2026-10 refactor; unverified. Check with a HIL
  scenario before changing anything.

## Deferred design work

- **One lock-free hand-off.** `engine/meter.c` (level-calibration builds) has
  its own SPSC command queue and triple-buffered snapshot store, the same
  algorithm as `domain/looper_queue`. Make that generic (element size, slot
  count) and use it in both, so only one copy needs native tests.
- **One audio tap.** The level meter is wired into `engine/audio.c` with
  `#if CONFIG_SYNTH_LEVEL_CALIBRATION`, next to the hardware-test tap. A tap
  API with a dry/output stage and a block-begin hook would remove the `#if`s.
  The audio task should also confirm a tap change at the block boundary;
  `hil/hil_capture.c` currently waits a tick after removing its tap.
- **Playback as pure domain logic.** Strum, arpeggio and repeat scheduling
  (`app/playback.c`) could return actions like `domain/drum_modes` does, so
  the playback test no longer needs FreeRTOS fakes and app internals.
- **Mic sample finalizing in the engine.** `app/mic.c` sequences two engine
  modules (analyze, install, mark installed); an engine function would own
  that.
- **Mic-sample preset in the note path.** `engine/voices.c` special-cases
  `SYNTH_SOUND_MIC_SAMPLE` per note and the PCM preset 1024 is written in
  three places; resolve the effective runtime once when the sound or sample
  changes.
- **Drum oscillators.** `engine/drum_kits.c` includes `engine/internal.h`
  only for `synth_amy_drum_hit_at`; the drum oscillator allocation could move
  into `drum_kits.c`.

## Small cleanups

- Three int16 saturate functions with different rounding (`looper_take.c`
  float with rounding, `mic_dsp.c` int64, the synth-bus conversion in
  `engine/engine.c` truncating). Unifying changes output bits slightly.
- Frame/millisecond conversions are written inline in several places (ui.c
  does it in 32 bits, looper.c in 64); the dB/gain conversions likewise.
- The OLED text width (21 columns) is a magic number in buffers and `%.21s`
  formats; `display_rowf` could truncate to it.
- `synth_amy_set_volume(percent / 100.0f)` is written twice in app.
- `control_bus_call` creates and deletes a semaphore per call (about 60/s);
  a task notification would avoid the heap traffic.
- `synth_metronome_sample` does 64-bit division per sample while a click
  runs; the beat phase could be stepped per sample instead.
- The virtual-input API in `board/controls.h` is test-only but always
  compiled (the linker drops it in normal builds).
- Placeholder scales (`MAJ PEN`, `MIN PEN`, `BLUES`) and play modes are kept
  unavailable to mirror the chord UI; removing them is a product decision.
