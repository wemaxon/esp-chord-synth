#ifndef ESP_CHORD_SYNTH_JOYSTICK_H
#define ESP_CHORD_SYNTH_JOYSTICK_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ESP_CHORD_SYNTH_JOYSTICK_CENTER = 0,
    ESP_CHORD_SYNTH_JOYSTICK_UP,
    ESP_CHORD_SYNTH_JOYSTICK_UP_RIGHT,
    ESP_CHORD_SYNTH_JOYSTICK_RIGHT,
    ESP_CHORD_SYNTH_JOYSTICK_DOWN_RIGHT,
    ESP_CHORD_SYNTH_JOYSTICK_DOWN,
    ESP_CHORD_SYNTH_JOYSTICK_DOWN_LEFT,
    ESP_CHORD_SYNTH_JOYSTICK_LEFT,
    ESP_CHORD_SYNTH_JOYSTICK_UP_LEFT,
} esp_chord_synth_joystick_direction_t;

esp_chord_synth_joystick_direction_t esp_chord_synth_joystick_direction_from_axes(float x, float y);
const char *esp_chord_synth_joystick_direction_name(esp_chord_synth_joystick_direction_t direction);

#ifdef __cplusplus
}
#endif

#endif
