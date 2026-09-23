#ifndef DIAGNOSTICS_SINE_OUTPUT_H
#define DIAGNOSTICS_SINE_OUTPUT_H

#include "esp_err.h"
#include "esp_chord_synth.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t diagnostics_sine_output_run(const esp_chord_synth_hw_t *hw);

#ifdef __cplusplus
}
#endif

#endif
