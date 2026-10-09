# Follow-ups

Known problems and deferred work. Add an entry instead of a TODO in code;
delete it when it is done. Newest at the top of each section.

## Deferred design work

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

- The virtual-input API in `board/controls.h` is test-only but always
  compiled (the linker drops it in normal builds).
