#ifndef BOARD_JOYSTICK_CAL_H
#define BOARD_JOYSTICK_CAL_H

#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The active joystick calibration: the board defaults, or the one saved in
 * NVS (namespace "joy_cal", key "data"). Thread-safe. */
esp_err_t joystick_cal_init(void);
/* Maps raw ADC counts to -1..1 per axis (up and right positive), then applies
 * a circular dead band so directions keep their angle near the center. */
void joystick_cal_normalize(int16_t raw_x, int16_t raw_y, float *x, float *y);

/* Calibration capture: begin with the stick centered, move it through its
 * full travel, then save (or reset to the board defaults). */
void joystick_cal_begin(int16_t raw_x, int16_t raw_y);
void joystick_cal_observe(int16_t raw_x, int16_t raw_y);
esp_err_t joystick_cal_save(void);
esp_err_t joystick_cal_reset(void);

#ifdef __cplusplus
}
#endif

#endif
