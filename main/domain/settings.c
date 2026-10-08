#include "domain/settings.h"

#include <math.h>
#include <stddef.h>

static const char *const SETTING_NAMES[SYNTH_SETTING_COUNT] = {
    [SYNTH_SETTING_REVERB] = "REVERB",
    [SYNTH_SETTING_DELAY] = "DELAY",
    [SYNTH_SETTING_CHORUS] = "CHORUS",
    [SYNTH_SETTING_STEREO] = "STEREO",
    [SYNTH_SETTING_FILTER] = "FILTER",
    [SYNTH_SETTING_TREMOLO] = "TREMOLO",
    [SYNTH_SETTING_FLANGER] = "FLANGER",
    [SYNTH_SETTING_LFO] = "LFO",
    [SYNTH_SETTING_JOYSTICK] = "JOYSTICK",
    [SYNTH_SETTING_VOICE_LEADING] = "VOICE LEAD",
    [SYNTH_SETTING_BASS_MODE] = "BASS MODE",
    [SYNTH_SETTING_VOICE_COUNT] = "VOICES",
    [SYNTH_SETTING_ADSR] = "ADSR",
    [SYNTH_SETTING_GLIDE] = "GLIDE",
    [SYNTH_SETTING_SCALE] = "SCALE",
};

typedef struct {
    const char *name;
    synth_envelope_t envelope;
} adsr_preset_def_t;

static const adsr_preset_def_t ADSR_PRESETS[SYNTH_ADSR_PRESET_COUNT] = {
    [SYNTH_ADSR_PRESET_LONG] = {"LONG", {800, 1000, 0.70f, 2000}},
    [SYNTH_ADSR_PRESET_SHORT] = {"SHORT", {100, 100, 1.00f, 120}},
    [SYNTH_ADSR_PRESET_SWELL] = {"SWELL", {800, 300, 0.80f, 2000}},
    [SYNTH_ADSR_PRESET_PLUCK] = {"PLUCK", {5, 80, 0.00f, 180}},
    [SYNTH_ADSR_PRESET_TOUCH] = {"TOUCH", {25, 260, 0.66f, 450}},
    [SYNTH_ADSR_PRESET_SUSTAIN] = {"SUSTAIN", {200, 300, 0.85f, 3000}},
};

static const float LFO_DEPTH_SEMITONES[] = {
    0.0f, 0.12f, 0.35f, 0.75f,
};

static const uint16_t GLIDE_LEVEL_MS[] = {
    0, 60, 140, 300,
};

static const char *GLIDE_LEVEL_NAMES[] = {
    "OFF", "FAST", "MED", "SLOW",
};

static const char *DELAY_LEVEL_NAMES[] = {
    "OFF", "1/4", "1/8", "1/16", "1/16T",
};

static const float DELAY_LEVEL_DIVISORS[] = {
    0.0f, 1.0f, 2.0f, 4.0f, 6.0f,
};

static const char *TREMOLO_LEVEL_NAMES[] = {
    "OFF", "1/4", "1/8", "1/16", "1/16T", "1/32",
};

static const float TREMOLO_LEVEL_DIVISORS[] = {
    0.0f, 1.0f, 2.0f, 4.0f, 6.0f, 8.0f,
};

static const uint8_t VOICE_LIMITS[] = {
    6, 4, 2, 1,
};

static const char *VOICE_LEVEL_NAMES[] = {
    "8", "4", "2", "1",
};

static const uint32_t ATTACK_MIN_MS = 1;
static const uint32_t ATTACK_MAX_MS = 2000;
static const uint32_t RELEASE_MIN_MS = 1;
static const uint32_t RELEASE_MAX_MS = 5000;
static const uint32_t REPEAT_RELEASE_CAP_MS = 200;
static const float TREMOLO_DEPTH = 0.78f;

static uint8_t count_of_size(size_t count)
{
    return count > UINT8_MAX ? UINT8_MAX : (uint8_t)count;
}

static uint8_t normalize_index(uint8_t index, size_t count)
{
    if (count == 0 || index >= count) {
        return 0;
    }
    return index;
}

static uint8_t clamp_percent(uint8_t percent)
{
    return percent > 100U ? 100U : percent;
}

static uint32_t wheel_to_range_ms(uint8_t percent, uint32_t min_ms, uint32_t max_ms)
{
    percent = clamp_percent(percent);
    uint32_t span = max_ms - min_ms;
    return min_ms + ((span * (uint32_t)percent + 50U) / 100U);
}

static uint8_t range_ms_to_wheel(uint32_t value_ms, uint32_t min_ms, uint32_t max_ms)
{
    if (value_ms <= min_ms) {
        return 0;
    }
    if (value_ms >= max_ms) {
        return 100;
    }
    uint32_t span = max_ms - min_ms;
    return (uint8_t)((((value_ms - min_ms) * 100U) + (span / 2U)) / span);
}

const char *synth_setting_name(synth_setting_t setting)
{
    return setting < SYNTH_SETTING_COUNT ? SETTING_NAMES[setting] : "?";
}

const char *synth_adsr_preset_name(uint8_t preset)
{
    preset = normalize_index(preset, SYNTH_ADSR_PRESET_COUNT);
    return ADSR_PRESETS[preset].name;
}

synth_envelope_t synth_adsr_preset_envelope(uint8_t preset)
{
    if (preset >= SYNTH_ADSR_PRESET_COUNT) {
        preset = SYNTH_ADSR_DEFAULT_PRESET;
    }
    return ADSR_PRESETS[preset].envelope;
}

static uint32_t synth_adsr_repeat_release_cap_ms(void)
{
    return REPEAT_RELEASE_CAP_MS;
}

uint32_t synth_attack_ms_from_wheel(uint8_t percent)
{
    return wheel_to_range_ms(percent, ATTACK_MIN_MS, ATTACK_MAX_MS);
}

uint32_t synth_release_ms_from_wheel(uint8_t percent)
{
    return wheel_to_range_ms(percent, RELEASE_MIN_MS, RELEASE_MAX_MS);
}

uint8_t synth_attack_wheel_percent(uint32_t attack_ms)
{
    return range_ms_to_wheel(attack_ms, ATTACK_MIN_MS, ATTACK_MAX_MS);
}

uint8_t synth_release_wheel_percent(uint32_t release_ms)
{
    return range_ms_to_wheel(release_ms, RELEASE_MIN_MS, RELEASE_MAX_MS);
}

float synth_filter_cutoff_hz_from_wheel(uint8_t percent)
{
    float t = (float)clamp_percent(percent) / 100.0f;
    return 20.0f * powf(1000.0f, t);
}

static uint8_t synth_lfo_level_count(void)
{
    return count_of_size(sizeof(LFO_DEPTH_SEMITONES) / sizeof(LFO_DEPTH_SEMITONES[0]));
}

float synth_lfo_depth_semitones(uint8_t level)
{
    level = normalize_index(level, sizeof(LFO_DEPTH_SEMITONES) / sizeof(LFO_DEPTH_SEMITONES[0]));
    return LFO_DEPTH_SEMITONES[level];
}

static uint8_t synth_glide_level_count(void)
{
    return count_of_size(sizeof(GLIDE_LEVEL_MS) / sizeof(GLIDE_LEVEL_MS[0]));
}

const char *synth_glide_level_name(uint8_t level)
{
    level = normalize_index(level, sizeof(GLIDE_LEVEL_NAMES) / sizeof(GLIDE_LEVEL_NAMES[0]));
    return GLIDE_LEVEL_NAMES[level];
}

uint16_t synth_glide_ms(uint8_t level)
{
    level = normalize_index(level, sizeof(GLIDE_LEVEL_MS) / sizeof(GLIDE_LEVEL_MS[0]));
    return GLIDE_LEVEL_MS[level];
}

static uint8_t synth_delay_level_count(void)
{
    return count_of_size(sizeof(DELAY_LEVEL_DIVISORS) / sizeof(DELAY_LEVEL_DIVISORS[0]));
}

const char *synth_delay_level_name(uint8_t level)
{
    level = normalize_index(level, sizeof(DELAY_LEVEL_NAMES) / sizeof(DELAY_LEVEL_NAMES[0]));
    return DELAY_LEVEL_NAMES[level];
}

float synth_delay_ms_for_level(uint8_t level, uint16_t bpm)
{
    level = normalize_index(level, sizeof(DELAY_LEVEL_DIVISORS) / sizeof(DELAY_LEVEL_DIVISORS[0]));
    if (level == 0 || bpm == 0) {
        return 0.0f;
    }

    return (60000.0f / (float)bpm) / DELAY_LEVEL_DIVISORS[level];
}

static uint8_t synth_tremolo_level_count(void)
{
    return count_of_size(sizeof(TREMOLO_LEVEL_DIVISORS) / sizeof(TREMOLO_LEVEL_DIVISORS[0]));
}

const char *synth_tremolo_level_name(uint8_t level)
{
    level = normalize_index(level, sizeof(TREMOLO_LEVEL_NAMES) / sizeof(TREMOLO_LEVEL_NAMES[0]));
    return TREMOLO_LEVEL_NAMES[level];
}

float synth_tremolo_rate_hz(uint8_t level, uint16_t bpm)
{
    level = normalize_index(level, sizeof(TREMOLO_LEVEL_DIVISORS) / sizeof(TREMOLO_LEVEL_DIVISORS[0]));
    if (level == 0) {
        return 0.0f;
    }

    return ((float)bpm / 60.0f) * TREMOLO_LEVEL_DIVISORS[level];
}

static float synth_tremolo_depth(void)
{
    return TREMOLO_DEPTH;
}

static uint8_t synth_voice_level_count(void)
{
    return count_of_size(sizeof(VOICE_LIMITS) / sizeof(VOICE_LIMITS[0]));
}

const char *synth_voice_level_name(uint8_t level)
{
    level = normalize_index(level, sizeof(VOICE_LEVEL_NAMES) / sizeof(VOICE_LEVEL_NAMES[0]));
    return VOICE_LEVEL_NAMES[level];
}

uint8_t synth_voice_limit(uint8_t level)
{
    level = normalize_index(level, sizeof(VOICE_LIMITS) / sizeof(VOICE_LIMITS[0]));
    return VOICE_LIMITS[level];
}

static uint8_t next_level(uint8_t current, uint8_t count)
{
    if (count == 0) {
        return 0;
    }
    return (uint8_t)((current + 1U) % count);
}

synth_setting_t synth_effects_selected(const synth_effects_t *effects)
{
    if (effects == NULL) {
        return SYNTH_SETTING_REVERB;
    }
    return (synth_setting_t)(effects->effect_index % SYNTH_SETTING_COUNT);
}

void synth_effects_step_selected(synth_effects_t *effects, int8_t steps)
{
    if (effects == NULL) {
        return;
    }

    int value = (int)effects->effect_index + steps;
    while (value < 0) {
        value += SYNTH_SETTING_COUNT;
    }
    effects->effect_index = (uint8_t)(value % SYNTH_SETTING_COUNT);
}

void synth_effects_toggle_enabled(synth_effects_t *effects, synth_setting_t effect)
{
    if (effects == NULL || effect >= SYNTH_SETTING_COUNT) {
        return;
    }
    effects->enabled[effect] = !effects->enabled[effect];
}

void synth_effects_step_lfo_level(synth_effects_t *effects)
{
    if (effects == NULL) {
        return;
    }
    effects->lfo_level = next_level(effects->lfo_level, synth_lfo_level_count());
    effects->enabled[SYNTH_SETTING_LFO] = effects->lfo_level > 0;
}

void synth_effects_step_delay_level(synth_effects_t *effects)
{
    if (effects == NULL) {
        return;
    }
    effects->delay_level = next_level(effects->delay_level, synth_delay_level_count());
    effects->enabled[SYNTH_SETTING_DELAY] = effects->delay_level > 0;
}

void synth_effects_step_tremolo_level(synth_effects_t *effects)
{
    if (effects == NULL) {
        return;
    }
    effects->tremolo_level = next_level(effects->tremolo_level, synth_tremolo_level_count());
    effects->enabled[SYNTH_SETTING_TREMOLO] = effects->tremolo_level > 0;
}

void synth_effects_step_voice_level(synth_effects_t *effects)
{
    if (effects == NULL) {
        return;
    }
    effects->voice_level = next_level(effects->voice_level, synth_voice_level_count());
}

void synth_effects_step_adsr_preset(synth_effects_t *effects)
{
    if (effects == NULL) {
        return;
    }
    effects->adsr_preset = next_level(effects->adsr_preset, SYNTH_ADSR_PRESET_COUNT);
    synth_envelope_t preset = synth_adsr_preset_envelope(effects->adsr_preset);
    effects->attack_ms = preset.attack_ms;
    effects->release_ms = preset.release_ms;
    effects->adsr_modified = true;
}

void synth_effects_step_glide_level(synth_effects_t *effects)
{
    if (effects == NULL) {
        return;
    }
    effects->glide_level = next_level(effects->glide_level, synth_glide_level_count());
}

void synth_effects_set_attack_ms(synth_effects_t *effects, uint32_t attack_ms)
{
    if (effects == NULL) {
        return;
    }
    effects->attack_ms = attack_ms;
    effects->adsr_modified = true;
}

void synth_effects_set_release_ms(synth_effects_t *effects, uint32_t release_ms)
{
    if (effects == NULL) {
        return;
    }
    effects->release_ms = release_ms;
    effects->adsr_modified = true;
}

synth_envelope_t synth_effects_envelope(const synth_effects_t *effects,
                                        bool repeat_mode)
{
    uint8_t preset = effects != NULL ? effects->adsr_preset : SYNTH_ADSR_DEFAULT_PRESET;
    synth_envelope_t envelope = synth_adsr_preset_envelope(preset);
    if (effects != NULL) {
        envelope.attack_ms = effects->attack_ms;
        envelope.release_ms = effects->release_ms;
    }

    uint32_t repeat_cap_ms = synth_adsr_repeat_release_cap_ms();
    if (repeat_mode && envelope.release_ms > repeat_cap_ms) {
        envelope.release_ms = repeat_cap_ms;
    }
    return envelope;
}

uint16_t synth_effects_glide_ms(const synth_effects_t *effects)
{
    return synth_glide_ms(effects != NULL ? effects->glide_level : 0);
}

static const float LFO_RATE_HZ = 5.0f;
static const float TWO_PI = 6.283185307f;

static bool advance_phase(synth_modulation_t *modulation,
                          float rate_hz,
                          uint32_t now_ms)
{
    if (modulation == NULL || rate_hz <= 0.0f) {
        return false;
    }
    if (modulation->last_ms == 0) {
        modulation->last_ms = now_ms;
        return false;
    }

    uint32_t elapsed_ms = now_ms - modulation->last_ms;
    modulation->last_ms = now_ms;
    if (elapsed_ms == 0) {
        return false;
    }

    float elapsed_seconds = (float)elapsed_ms / 1000.0f;
    modulation->phase += TWO_PI * rate_hz * elapsed_seconds;
    while (modulation->phase >= TWO_PI) {
        modulation->phase -= TWO_PI;
    }
    return true;
}

void synth_modulation_reset(synth_modulation_t *modulation, uint32_t now_ms)
{
    if (modulation == NULL) {
        return;
    }
    modulation->phase = 0.0f;
    modulation->last_ms = now_ms;
}

bool synth_lfo_pitch(synth_modulation_t *modulation,
                     uint8_t level,
                     uint32_t now_ms,
                     float *pitch_semitones)
{
    if (pitch_semitones == NULL ||
        level == 0 ||
        level >= synth_lfo_level_count() ||
        !advance_phase(modulation, LFO_RATE_HZ, now_ms)) {
        return false;
    }

    *pitch_semitones = sinf(modulation->phase) * synth_lfo_depth_semitones(level);
    return true;
}

bool synth_tremolo_amount(synth_modulation_t *modulation,
                          uint8_t level,
                          uint16_t bpm,
                          uint32_t now_ms,
                          float *amount)
{
    if (amount == NULL ||
        level == 0 ||
        level >= synth_tremolo_level_count() ||
        !advance_phase(modulation, synth_tremolo_rate_hz(level, bpm), now_ms)) {
        return false;
    }

    *amount = synth_tremolo_depth() * (0.5f + 0.5f * sinf(modulation->phase));
    return true;
}
