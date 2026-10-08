#ifndef DOMAIN_SETTINGS_H
#define DOMAIN_SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#include "domain/envelope.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Sound/FX settings: menu rows, level tables (ADSR, glide, delay, tremolo,
 * LFO, voices), wheel ranges, the effects state and LFO/tremolo phase. */

/* Sound/FX menu rows (effects, then settings). */
typedef enum {
    SYNTH_SETTING_REVERB = 0,
    SYNTH_SETTING_DELAY,
    SYNTH_SETTING_CHORUS,
    SYNTH_SETTING_STEREO,
    SYNTH_SETTING_FILTER,
    SYNTH_SETTING_TREMOLO,
    SYNTH_SETTING_FLANGER,
    SYNTH_SETTING_LFO,
    SYNTH_SETTING_JOYSTICK,
    SYNTH_SETTING_VOICE_LEADING,
    SYNTH_SETTING_BASS_MODE,
    SYNTH_SETTING_VOICE_COUNT,
    SYNTH_SETTING_ADSR,
    SYNTH_SETTING_GLIDE,
    SYNTH_SETTING_SCALE,
    SYNTH_SETTING_COUNT,
} synth_setting_t;

typedef enum {
    SYNTH_ADSR_PRESET_LONG = 0,
    SYNTH_ADSR_PRESET_SHORT,
    SYNTH_ADSR_PRESET_SWELL,
    SYNTH_ADSR_PRESET_PLUCK,
    SYNTH_ADSR_PRESET_TOUCH,
    SYNTH_ADSR_PRESET_SUSTAIN,
    SYNTH_ADSR_PRESET_COUNT,
} synth_adsr_preset_t;

#define SYNTH_ADSR_DEFAULT_PRESET SYNTH_ADSR_PRESET_TOUCH
#define SYNTH_ADSR_DEFAULT_ATTACK_MS 25U
#define SYNTH_ADSR_DEFAULT_RELEASE_MS 450U

const char *synth_setting_name(synth_setting_t setting);
const char *synth_adsr_preset_name(uint8_t preset);
synth_envelope_t synth_adsr_preset_envelope(uint8_t preset);
uint32_t synth_adsr_repeat_release_cap_ms(void);
uint32_t synth_attack_ms_from_wheel(uint8_t percent);
uint32_t synth_release_ms_from_wheel(uint8_t percent);
uint8_t synth_attack_wheel_percent(uint32_t attack_ms);
uint8_t synth_release_wheel_percent(uint32_t release_ms);
float synth_filter_cutoff_hz_from_wheel(uint8_t percent);

uint8_t synth_lfo_level_count(void);
float synth_lfo_depth_semitones(uint8_t level);

uint8_t synth_glide_level_count(void);
const char *synth_glide_level_name(uint8_t level);
uint16_t synth_glide_ms(uint8_t level);

uint8_t synth_delay_level_count(void);
const char *synth_delay_level_name(uint8_t level);
float synth_delay_ms_for_level(uint8_t level, uint16_t bpm);

uint8_t synth_tremolo_level_count(void);
const char *synth_tremolo_level_name(uint8_t level);
float synth_tremolo_rate_hz(uint8_t level, uint16_t bpm);
float synth_tremolo_depth(void);

uint8_t synth_voice_level_count(void);
const char *synth_voice_level_name(uint8_t level);
uint8_t synth_voice_limit(uint8_t level);

#define SYNTH_EFFECTS_INITIALIZER \
    { \
        .effect_index = SYNTH_SETTING_JOYSTICK, \
        .enabled = { \
            [SYNTH_SETTING_FILTER] = true, \
            [SYNTH_SETTING_STEREO] = true, \
        }, \
        .adsr_preset = SYNTH_ADSR_DEFAULT_PRESET, \
        .attack_ms = SYNTH_ADSR_DEFAULT_ATTACK_MS, \
        .release_ms = SYNTH_ADSR_DEFAULT_RELEASE_MS, \
        .filter_percent = 100, \
    }

typedef struct {
    uint8_t effect_index;
    bool enabled[SYNTH_SETTING_COUNT];
    uint8_t lfo_level;
    uint8_t delay_level;
    uint8_t tremolo_level;
    uint8_t voice_level;
    uint8_t adsr_preset;
    bool adsr_modified;
    uint32_t attack_ms;
    uint32_t release_ms;
    uint8_t filter_percent;
    uint8_t glide_level;
} synth_effects_t;

synth_setting_t synth_effects_selected(const synth_effects_t *effects);
void synth_effects_step_selected(synth_effects_t *effects, int8_t steps);
void synth_effects_toggle_enabled(synth_effects_t *effects, synth_setting_t effect);
void synth_effects_step_lfo_level(synth_effects_t *effects);
void synth_effects_step_delay_level(synth_effects_t *effects);
void synth_effects_step_tremolo_level(synth_effects_t *effects);
void synth_effects_step_voice_level(synth_effects_t *effects);
void synth_effects_step_adsr_preset(synth_effects_t *effects);
void synth_effects_step_glide_level(synth_effects_t *effects);
void synth_effects_set_attack_ms(synth_effects_t *effects, uint32_t attack_ms);
void synth_effects_set_release_ms(synth_effects_t *effects, uint32_t release_ms);
synth_envelope_t synth_effects_envelope(const synth_effects_t *effects,
                                        bool repeat_mode);
uint16_t synth_effects_glide_ms(const synth_effects_t *effects);

#define SYNTH_MODULATION_INITIALIZER {0}

typedef struct {
    float phase;
    uint32_t last_ms;
} synth_modulation_t;

void synth_modulation_reset(synth_modulation_t *modulation, uint32_t now_ms);
bool synth_lfo_pitch(synth_modulation_t *modulation,
                     uint8_t level,
                     uint32_t now_ms,
                     float *pitch_semitones);
bool synth_tremolo_amount(synth_modulation_t *modulation,
                          uint8_t level,
                          uint16_t bpm,
                          uint32_t now_ms,
                          float *amount);

#ifdef __cplusplus
}
#endif

#endif
