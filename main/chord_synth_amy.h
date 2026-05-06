#ifndef CHORD_SYNTH_AMY_H
#define CHORD_SYNTH_AMY_H

#include "esp_err.h"
#include "esp_chord_synth.h"
#include "chord_theory.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t chord_synth_amy_init(const esp_chord_synth_hw_t *hw);
esp_err_t chord_synth_amy_play_chord(const chord_chord_t *chord);
esp_err_t chord_synth_amy_release_chord(void);

#ifdef __cplusplus
}
#endif

#endif
