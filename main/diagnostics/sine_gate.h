#ifndef DIAGNOSTICS_SINE_GATE_H
#define DIAGNOSTICS_SINE_GATE_H

#include "esp_err.h"
#include "esp_chord_synth.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t diagnostics_sine_gate_start(const esp_chord_synth_hw_t *hw);

#ifdef __cplusplus
}
#endif

#endif
