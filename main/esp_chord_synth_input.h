#ifndef ESP_CHORD_SYNTH_INPUT_H
#define ESP_CHORD_SYNTH_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_chord_synth_joystick.h"
#include "hal/gpio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ESP_CHORD_SYNTH_SWITCH_CHORD_1 = 0,
    ESP_CHORD_SYNTH_SWITCH_CHORD_2,
    ESP_CHORD_SYNTH_SWITCH_CHORD_3,
    ESP_CHORD_SYNTH_SWITCH_CHORD_4,
    ESP_CHORD_SYNTH_SWITCH_CHORD_5,
    ESP_CHORD_SYNTH_SWITCH_CHORD_6,
    ESP_CHORD_SYNTH_SWITCH_CHORD_7,
    ESP_CHORD_SYNTH_SWITCH_JOYSTICK_CLICK,
    ESP_CHORD_SYNTH_SWITCH_KEY_TEMPO,
    ESP_CHORD_SYNTH_SWITCH_KEY_MODE,
    ESP_CHORD_SYNTH_SWITCH_KEY_SOUND,
    ESP_CHORD_SYNTH_SWITCH_COUNT,
} esp_chord_synth_switch_t;

typedef enum {
    ESP_CHORD_SYNTH_AXIS_X = 0,
    ESP_CHORD_SYNTH_AXIS_Y,
    ESP_CHORD_SYNTH_AXIS_COUNT,
} esp_chord_synth_axis_t;

typedef struct {
    int16_t raw;
    float value;
} esp_chord_synth_axis_state_t;

typedef struct {
    esp_chord_synth_axis_state_t x;
    esp_chord_synth_axis_state_t y;
    esp_chord_synth_joystick_direction_t direction;
} esp_chord_synth_joystick_state_t;

typedef enum {
    ESP_CHORD_SYNTH_INPUT_EVENT_SWITCH_PRESSED = 0,
    ESP_CHORD_SYNTH_INPUT_EVENT_SWITCH_RELEASED,
} esp_chord_synth_input_event_type_t;

typedef struct {
    esp_chord_synth_input_event_type_t type;
    esp_chord_synth_switch_t sw;
} esp_chord_synth_input_event_t;

esp_err_t esp_chord_synth_input_init(i2c_master_bus_handle_t bus);
esp_err_t esp_chord_synth_input_update(void);
bool esp_chord_synth_input_int_is_asserted(void);
gpio_num_t esp_chord_synth_input_int_gpio(void);

bool esp_chord_synth_switch_is_pressed(esp_chord_synth_switch_t sw);
uint32_t esp_chord_synth_switch_pressed_mask(void);
esp_err_t esp_chord_synth_input_pop_event(esp_chord_synth_input_event_t *event);

esp_err_t esp_chord_synth_axis_read(esp_chord_synth_axis_t axis, esp_chord_synth_axis_state_t *state);
esp_err_t esp_chord_synth_joystick_read(esp_chord_synth_joystick_state_t *state);

#ifdef __cplusplus
}
#endif

#endif
