#ifndef BOARD_CONTROLS_H
#define BOARD_CONTROLS_H

#include <stdbool.h>
#include <stdint.h>

#include "domain/input.h"
#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Input acquisition: the eleven switches (PCF8575, interrupt plus slow poll,
 * debounced into events), the joystick (ADS1115, calibrated, classified)
 * and the wheel (PCNT encoder). Scanned every 20 ms on its own task. */

typedef struct {
    int16_t raw;
    float value; /* -1..1, right and up positive */
} control_axis_t;

typedef struct {
    control_axis_t x;
    control_axis_t y;
    control_joystick_direction_t direction;
} control_joystick_t;

esp_err_t controls_start(i2c_master_bus_handle_t bus);

bool controls_switch_is_pressed(control_switch_t sw);
uint32_t controls_pressed_mask(void);
bool controls_pop_event(control_event_t *event);
void controls_joystick_read(control_joystick_t *joystick);
/* Wheel detents since start, clockwise positive. */
int32_t controls_wheel_position(void);

/* Virtual input (hardware tests): a virtual press is OR'ed with the physical
 * switch before debounce; an active virtual joystick position (x, y in -1..1,
 * up = +y) replaces the measured one before direction classification. */
void controls_set_virtual_switch(control_switch_t sw, bool pressed);
void controls_set_virtual_joystick(bool active, float x, float y);

#ifdef __cplusplus
}
#endif

#endif
