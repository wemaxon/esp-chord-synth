#ifndef BOARD_ENCODER_H
#define BOARD_ENCODER_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/pulse_cnt.h"
#include "esp_err.h"
#include "domain/input.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The wheel: a quadrature encoder decoded by PCNT into detents. */
typedef struct {
    pcnt_unit_handle_t unit;
    pcnt_channel_handle_t phase_a_channel;
    pcnt_channel_handle_t phase_b_channel;
    int last_count;
    input_detents_t detents;
} encoder_t;

esp_err_t encoder_init(encoder_t *encoder);
/* Detents turned since start (clockwise positive). */
esp_err_t encoder_get_position(encoder_t *encoder, int32_t *position);

#ifdef __cplusplus
}
#endif

#endif
