#ifndef DIAGNOSTICS_AMY_PATCH_BROWSER_H
#define DIAGNOSTICS_AMY_PATCH_BROWSER_H

#include "esp_err.h"
#include "esp_chord_synth.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t diagnostics_amy_patch_browser_run(const esp_chord_synth_hw_t *hw);

#ifdef __cplusplus
}
#endif

#endif
