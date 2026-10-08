#include "test_check.h"
#include <stdint.h>
#include "domain/settings.h"

static int same_name(const char *actual, const char *expected)
{
    for (unsigned i = 0; ; ++i) {
        if (actual[i] != expected[i]) return 0;
        if (!expected[i]) return 1;
    }
}

int32_t host_vector_settings_adsr_preset(void)
{
    return same_name(synth_adsr_preset_name(0), "LONG") &&
           same_name(synth_adsr_preset_name(1), "SHORT") &&
           same_name(synth_adsr_preset_name(2), "SWELL") &&
           same_name(synth_adsr_preset_name(3), "PLUCK") &&
           same_name(synth_adsr_preset_name(4), "TOUCH") &&
           same_name(synth_adsr_preset_name(5), "SUSTAIN") &&
           same_name(synth_adsr_preset_name(6), "LONG") &&
           same_name(synth_adsr_preset_name(255), "LONG");
}

int32_t host_vector_settings_glide_level(void)
{
    return same_name(synth_glide_level_name(0), "OFF") &&
           same_name(synth_glide_level_name(1), "FAST") &&
           same_name(synth_glide_level_name(2), "MED") &&
           same_name(synth_glide_level_name(3), "SLOW") &&
           same_name(synth_glide_level_name(4), "OFF") &&
           same_name(synth_glide_level_name(255), "OFF");
}

int32_t host_vector_settings_delay_level(void)
{
    return same_name(synth_delay_level_name(0), "OFF") &&
           same_name(synth_delay_level_name(1), "1/4") &&
           same_name(synth_delay_level_name(2), "1/8") &&
           same_name(synth_delay_level_name(3), "1/16") &&
           same_name(synth_delay_level_name(4), "1/16T") &&
           same_name(synth_delay_level_name(5), "OFF") &&
           same_name(synth_delay_level_name(255), "OFF");
}

int32_t host_vector_settings_tremolo_level(void)
{
    return same_name(synth_tremolo_level_name(0), "OFF") &&
           same_name(synth_tremolo_level_name(1), "1/4") &&
           same_name(synth_tremolo_level_name(2), "1/8") &&
           same_name(synth_tremolo_level_name(3), "1/16") &&
           same_name(synth_tremolo_level_name(4), "1/16T") &&
           same_name(synth_tremolo_level_name(5), "1/32") &&
           same_name(synth_tremolo_level_name(6), "OFF") &&
           same_name(synth_tremolo_level_name(255), "OFF");
}

int32_t host_vector_settings_voice_level(void)
{
    return same_name(synth_voice_level_name(0), "8") &&
           same_name(synth_voice_level_name(1), "4") &&
           same_name(synth_voice_level_name(2), "2") &&
           same_name(synth_voice_level_name(3), "1") &&
           same_name(synth_voice_level_name(4), "8") &&
           same_name(synth_voice_level_name(255), "8");
}

/* Exact chord tables: ADSR presets, glide times, voice caps (8/4/2/1 maps
 * to engine limits 6/4/2/1), the Repeat-mode release cap, wheel ranges. */
static int envelope_is(synth_envelope_t e, uint32_t a, uint32_t d, float s, uint32_t r)
{
    return e.attack_ms == a && e.decay_ms == d && e.sustain_level == s && e.release_ms == r;
}

int32_t host_vector_settings_tables(void)
{
    if (!envelope_is(synth_adsr_preset_envelope(SYNTH_ADSR_PRESET_LONG), 800, 1000, 0.70f, 2000) ||
        !envelope_is(synth_adsr_preset_envelope(SYNTH_ADSR_PRESET_SHORT), 100, 100, 1.00f, 120) ||
        !envelope_is(synth_adsr_preset_envelope(SYNTH_ADSR_PRESET_SWELL), 800, 300, 0.80f, 2000) ||
        !envelope_is(synth_adsr_preset_envelope(SYNTH_ADSR_PRESET_PLUCK), 5, 80, 0.00f, 180) ||
        !envelope_is(synth_adsr_preset_envelope(SYNTH_ADSR_PRESET_TOUCH), 25, 260, 0.66f, 450) ||
        !envelope_is(synth_adsr_preset_envelope(SYNTH_ADSR_PRESET_SUSTAIN), 200, 300, 0.85f, 3000)) return 0;
    if (synth_glide_ms(0) != 0 || synth_glide_ms(1) != 60 || synth_glide_ms(2) != 140 || synth_glide_ms(3) != 300) return 0;
    if (synth_voice_limit(0) != 6 || synth_voice_limit(1) != 4 || synth_voice_limit(2) != 2 || synth_voice_limit(3) != 1) return 0;
    synth_effects_t fx = SYNTH_EFFECTS_INITIALIZER;
    fx.release_ms = 3000;
    if (synth_effects_envelope(&fx, true).release_ms != 200 || synth_effects_envelope(&fx, false).release_ms != 3000) return 0;
    return synth_attack_ms_from_wheel(0) == 1 && synth_attack_ms_from_wheel(100) == 2000 &&
           synth_release_ms_from_wheel(0) == 1 && synth_release_ms_from_wheel(100) == 5000;
}

int main(void)
{
    CHECK_VECTOR(host_vector_settings_adsr_preset, 1);
    CHECK_VECTOR(host_vector_settings_glide_level, 1);
    CHECK_VECTOR(host_vector_settings_delay_level, 1);
    CHECK_VECTOR(host_vector_settings_tremolo_level, 1);
    CHECK_VECTOR(host_vector_settings_voice_level, 1);
    CHECK_VECTOR(host_vector_settings_tables, 1);
    return 0;
}
