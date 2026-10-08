#ifndef ENGINE_DRUM_KITS_H
#define ENGINE_DRUM_KITS_H

#include <stdint.h>

#include "domain/drums.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Plays one drum voice of a kit on the drum bus (AMY PCM samples, kit level
 * and calibrated gain), sample_offset frames into the next rendered block. */
esp_err_t synth_drum_kit_play(synth_drum_kit_t kit,
                              synth_drum_voice_t voice,
                              uint8_t velocity,
                              uint16_t sample_offset);

#ifdef __cplusplus
}
#endif

#endif
