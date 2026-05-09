#ifndef DIAGNOSTICS_DIGITAL_SILENCE_H
#define DIAGNOSTICS_DIGITAL_SILENCE_H

#include "esp_err.h"
#include "esp_chord_synth.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t diagnostics_digital_silence_start(const esp_chord_synth_hw_t *hw);

#ifdef __cplusplus
}
#endif

#endif
