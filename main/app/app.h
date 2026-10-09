#ifndef APP_APP_H
#define APP_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "domain/input.h"
#include "domain/beat.h"
#include "domain/chords.h"
#include "domain/play.h"
#include "domain/settings.h"
#include "domain/sound.h"
#include "pocket_oled.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A consistent copy of the application state, taken on the application task. */
typedef struct {
    synth_play_mode_t mode;
    synth_key_t key;
    synth_scale_t scale;
    int8_t global_octave;
    int8_t button_octave[SYNTH_CHORD_BUTTON_COUNT];
    uint8_t held_mask;
    uint8_t focus_slot;
    char chord_name[16];
    bool focused_chord_valid; /* the focused button is held with a chord */
    synth_chord_t focused_chord;
    synth_chord_modifier_t modifier;
    control_joystick_direction_t joystick_direction;
    synth_joystick_mode_t joystick_mode;
    synth_setting_t selected_setting;
    bool voice_leading;
    synth_bass_mode_t bass_mode;
    synth_sound_t sound;
    uint16_t bpm;
    char status[POCKET_OLED_TEXT_COLUMNS + 1];
    synth_beat_config_t beat;
    uint32_t stack_free_bytes;
} synth_app_snapshot_t;

/* Starts the synth engine, the OLED UI and the application task. */
esp_err_t synth_app_start(void);
/* Fills snapshot within one application update (20 ms). One caller at a time. */
esp_err_t synth_app_snapshot(synth_app_snapshot_t *snapshot, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif
