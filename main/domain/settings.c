#include "domain/settings.h"

#include <math.h>
#include <stddef.h>

#include "domain/numeric.h"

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

typedef struct {
    const char *name;
    float value;
} level_t;

#define LEVEL_COUNT(levels) ((uint8_t)(sizeof(levels) / sizeof((levels)[0])))

/* LFO depth in semitones. */
static const level_t LFO_LEVELS[] = {
    {"OFF", 0.0f}, {"LOW", 0.12f}, {"MED", 0.35f}, {"HIGH", 0.75f},
};

/* Glide time in ms. */
static const level_t GLIDE_LEVELS[] = {
    {"OFF", 0.0f}, {"FAST", 60.0f}, {"MED", 140.0f}, {"SLOW", 300.0f},
};

/* Delay: beat divisor. */
static const level_t DELAY_LEVELS[] = {
    {"OFF", 0.0f}, {"1/4", 1.0f}, {"1/8", 2.0f}, {"1/16", 4.0f}, {"1/16T", 6.0f},
};

/* Tremolo: beat multiplier. */
static const level_t TREMOLO_LEVELS[] = {
    {"OFF", 0.0f}, {"1/4", 1.0f}, {"1/8", 2.0f}, {"1/16", 4.0f}, {"1/16T", 6.0f}, {"1/32", 8.0f},
};

/* Voice limit. */
static const level_t VOICE_LEVELS[] = {
    {"8", 6.0f}, {"4", 4.0f}, {"2", 2.0f}, {"1", 1.0f},
};

static const uint32_t ATTACK_MIN_MS = 1;
static const uint32_t ATTACK_MAX_MS = 2000;
static const uint32_t RELEASE_MIN_MS = 1;
static const uint32_t RELEASE_MAX_MS = 5000;
static const uint32_t REPEAT_RELEASE_CAP_MS = 200;
static const float TREMOLO_DEPTH = 0.78f;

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
    return ADSR_PRESETS[preset].name;
}

synth_envelope_t synth_adsr_preset_envelope(uint8_t preset)
{
    return ADSR_PRESETS[preset].envelope;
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

const char *synth_lfo_level_name(uint8_t level)
{
    return LFO_LEVELS[level].name;
}

float synth_lfo_depth_semitones(uint8_t level)
{
    return LFO_LEVELS[level].value;
}

const char *synth_glide_level_name(uint8_t level)
{
    return GLIDE_LEVELS[level].name;
}

uint16_t synth_glide_ms(uint8_t level)
{
    return (uint16_t)GLIDE_LEVELS[level].value;
}

const char *synth_delay_level_name(uint8_t level)
{
    return DELAY_LEVELS[level].name;
}

float synth_delay_ms_for_level(uint8_t level, uint16_t bpm)
{
    if (level == 0 || bpm == 0) {
        return 0.0f;
    }

    return (60000.0f / (float)bpm) / DELAY_LEVELS[level].value;
}

const char *synth_tremolo_level_name(uint8_t level)
{
    return TREMOLO_LEVELS[level].name;
}

float synth_tremolo_rate_hz(uint8_t level, uint16_t bpm)
{
    return ((float)bpm / 60.0f) * TREMOLO_LEVELS[level].value;
}

const char *synth_voice_level_name(uint8_t level)
{
    return VOICE_LEVELS[level].name;
}

uint8_t synth_voice_limit(uint8_t level)
{
    return (uint8_t)VOICE_LEVELS[level].value;
}

static uint8_t next_level(uint8_t current, uint8_t count)
{
    return (uint8_t)((current + 1U) % count);
}

synth_setting_t synth_effects_selected(const synth_effects_t *effects)
{
    return (synth_setting_t)(effects->effect_index % SYNTH_SETTING_COUNT);
}

void synth_effects_step_selected(synth_effects_t *effects, int8_t steps)
{
    effects->effect_index = (uint8_t)wrap_index((int)effects->effect_index, steps, SYNTH_SETTING_COUNT);
}

void synth_effects_toggle_enabled(synth_effects_t *effects, synth_setting_t effect)
{
    if (effect >= SYNTH_SETTING_COUNT) {
        return;
    }
    effects->enabled[effect] = !effects->enabled[effect];
}

void synth_effects_step_lfo_level(synth_effects_t *effects)
{
    effects->lfo_level = next_level(effects->lfo_level, LEVEL_COUNT(LFO_LEVELS));
    effects->enabled[SYNTH_SETTING_LFO] = effects->lfo_level > 0;
}

void synth_effects_step_delay_level(synth_effects_t *effects)
{
    effects->delay_level = next_level(effects->delay_level, LEVEL_COUNT(DELAY_LEVELS));
    effects->enabled[SYNTH_SETTING_DELAY] = effects->delay_level > 0;
}

void synth_effects_step_tremolo_level(synth_effects_t *effects)
{
    effects->tremolo_level = next_level(effects->tremolo_level, LEVEL_COUNT(TREMOLO_LEVELS));
    effects->enabled[SYNTH_SETTING_TREMOLO] = effects->tremolo_level > 0;
}

void synth_effects_step_voice_level(synth_effects_t *effects)
{
    effects->voice_level = next_level(effects->voice_level, LEVEL_COUNT(VOICE_LEVELS));
}

void synth_effects_step_adsr_preset(synth_effects_t *effects)
{
    effects->adsr_preset = next_level(effects->adsr_preset, SYNTH_ADSR_PRESET_COUNT);
    synth_envelope_t preset = synth_adsr_preset_envelope(effects->adsr_preset);
    effects->attack_ms = preset.attack_ms;
    effects->release_ms = preset.release_ms;
    effects->adsr_modified = true;
}

void synth_effects_step_glide_level(synth_effects_t *effects)
{
    effects->glide_level = next_level(effects->glide_level, LEVEL_COUNT(GLIDE_LEVELS));
}

void synth_effects_set_attack_ms(synth_effects_t *effects, uint32_t attack_ms)
{
    effects->attack_ms = attack_ms;
    effects->adsr_modified = true;
}

void synth_effects_set_release_ms(synth_effects_t *effects, uint32_t release_ms)
{
    effects->release_ms = release_ms;
    effects->adsr_modified = true;
}

synth_envelope_t synth_effects_envelope(const synth_effects_t *effects,
                                        bool repeat_mode)
{
    uint8_t preset = effects->adsr_preset;
    synth_envelope_t envelope = synth_adsr_preset_envelope(preset);
    envelope.attack_ms = effects->attack_ms;
    envelope.release_ms = effects->release_ms;

    if (repeat_mode && envelope.release_ms > REPEAT_RELEASE_CAP_MS) {
        envelope.release_ms = REPEAT_RELEASE_CAP_MS;
    }
    return envelope;
}

uint16_t synth_effects_glide_ms(const synth_effects_t *effects)
{
    return synth_glide_ms(effects->glide_level);
}

static const float LFO_RATE_HZ = 5.0f;
static const float TWO_PI = 6.283185307f;

static bool advance_phase(synth_modulation_t *modulation,
                          float rate_hz,
                          uint32_t now_ms)
{
    if (rate_hz <= 0.0f) {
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
    modulation->phase = 0.0f;
    modulation->last_ms = now_ms;
}

bool synth_lfo_pitch(synth_modulation_t *modulation,
                     uint8_t level,
                     uint32_t now_ms,
                     float *pitch_semitones)
{
    if (level == 0 ||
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
    if (level == 0 ||
        !advance_phase(modulation, synth_tremolo_rate_hz(level, bpm), now_ms)) {
        return false;
    }

    *amount = TREMOLO_DEPTH * (0.5f + 0.5f * sinf(modulation->phase));
    return true;
}
