#ifndef DOMAIN_LEVEL_GAIN_H
#define DOMAIN_LEVEL_GAIN_H

#include "domain/drums.h"
#include "domain/sound.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Static, reviewed gains generated from an on-device calibration report. */
float synth_level_gain_sound(synth_sound_t sound);
float synth_level_gain_drum(synth_drum_kit_t kit, synth_drum_voice_t voice);
const char *synth_level_gain_revision(void);

#ifdef __cplusplus
}
#endif

#endif
