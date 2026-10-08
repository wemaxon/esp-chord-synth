#ifndef APP_INTERNAL_H
#define APP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "board/controls.h"
#include "domain/chord_pad.h"
#include "domain/chords.h"
#include "domain/drum_modes.h"
#include "domain/menu.h"
#include "domain/mixer.h"
#include "domain/play.h"
#include "domain/settings.h"
#include "domain/sound.h"
#include "domain/tempo.h"
#include "domain/wheel.h"
#include "engine/engine.h"
#include "engine/mic.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "app/ui.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Shared by the application modules only (app/). */

/*
 * Private aggregate owned by the application task.  Keeping this definition
 * out of the coordinator lets focused application modules consume explicit
 * state without introducing another singleton or widening the public API.
 */
typedef struct {
    synth_key_t key;
    synth_scale_t scale;
    int8_t global_octave_shift;
    int8_t button_octave_shift[SYNTH_CHORD_BUTTON_COUNT];
    synth_chord_modifier_t modifier;
    synth_joystick_mode_t joystick_mode;
    synth_bass_mode_t bass_mode;
    bool voice_leading_enabled;
    synth_chord_pad_t chords;
    synth_sound_selection_t sound;
    synth_play_mode_t mode;
    synth_tempo_t tempo;
    synth_effects_t fx;
    synth_modulation_t lfo;
    synth_modulation_t tremolo;
    synth_wheel_t wheel;
    uint8_t mic_gain_percent;
    float mic_digital_gain;
    bool mic_record_button_down;
    uint32_t mic_last_ui_ms;
    synth_mic_sample_snapshot_t mic_sample;
    control_joystick_direction_t last_menu_direction;
    control_joystick_direction_t last_play_direction;
    control_joystick_direction_t joystick_direction;
    uint8_t slash_bass_slot;
    synth_looper_nav_t looper;
    synth_mixer_t mixer;
    synth_drum_modes_t drums;
    /* Beat grid last sent to the looper (it aligns new recordings to it). */
    bool beat_grid_sent;
    uint64_t beat_grid_origin;
    uint16_t beat_grid_bpm;
    /* Beat last published to the audio-side scheduler. */
    synth_beat_config_t beat_published;
    bool mode_bpm_submenu;
    synth_play_state_t play;
    bool drone_active;
    uint8_t drone_slot;
    char chord_name[16];
    char status[22];
    TaskHandle_t task;
} synth_app_state_t;

extern synth_app_state_t g_app;

static inline uint32_t app_now_ms(void)
{
    return pdTICKS_TO_MS(xTaskGetTickCount());
}


/* ui.c */
void synth_app_ui_render(play_ui_screen_t screen);

/* app.c */
uint16_t app_current_bpm(void);
void app_set_status(const char *status);
void app_update_ui(void);
synth_audio_clock_t app_audio_clock(void);
void app_publish_beat_grid(void);

/* play.c */
esp_err_t app_apply_mic_gain(uint8_t percent);
void app_warn_unimplemented_mode(synth_play_mode_t mode);
void app_play_degree(uint8_t degree);
void app_refresh_held_chords(void);
void app_apply_mixer_result(const synth_mixer_result_t *result);
void app_play_drum_hits(uint8_t hits);
void app_apply_drum_result(const synth_drum_result_t *result);
void app_release_degree(uint8_t degree);
void app_apply_sound_button_combo(uint8_t degree);
void app_apply_mode_button_combo(uint8_t degree);
void app_handle_chord_event(const control_event_t *event);
void app_update_mic_sample(void);

/* sound_fx.c */
void app_apply_current_envelope(void);
void app_apply_current_envelope_if_modified(void);
void app_apply_current_glide(void);
void app_update_lfo(void);
void app_update_tremolo(void);
void app_apply_sound_immediately(synth_sound_t sound);
void app_apply_pending_sound_now(void);
void app_update_pending_sound(void);
void app_step_sound(int8_t steps);
void app_step_effect(int8_t steps);
void app_apply_delay_level(void);
void app_toggle_current_effect(void);

/* menus.c */
void app_update_wheel(void);
void app_step_mode(int8_t steps);
void app_update_looper_periodic_ui(void);
void app_update_joystick(void);
void app_handle_menu_event(const control_event_t *event);

#ifdef __cplusplus
}
#endif

#endif
