#ifndef DIAGNOSTICS_LEVEL_CALIBRATION_H
#define DIAGNOSTICS_LEVEL_CALIBRATION_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exclusive, deterministic on-device fixture sweep (CONFIG_SYNTH_LEVEL_CALIBRATION
 * firmware only). Starts the synth engine; the app reuses it afterwards. */
esp_err_t diagnostics_level_calibration_run(void);

#ifdef __cplusplus
}
#endif

#endif
