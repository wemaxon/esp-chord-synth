#ifndef HMI_DIAGNOSTIC_UI_H
#define HMI_DIAGNOSTIC_UI_H

#include "esp_chord_synth.h"

#ifdef __cplusplus
extern "C" {
#endif

void diagnostic_ui_run(const esp_chord_synth_hw_t *hw);

#ifdef __cplusplus
}
#endif

#endif
