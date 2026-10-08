#include "engine/internal.h"

#include "domain/level_gain.h"
#include "esp_log.h"

static const char *TAG = "SYNTH_AMY";

static bool patch_voice_base_osc(uint16_t voice, uint16_t *base_osc)
{
    if (osc_to_voice == NULL || base_osc == NULL) {
        return false;
    }

    for (uint16_t osc = 0; osc < AMY_OSCS; ++osc) {
        if (osc_to_voice[osc] == voice) {
            *base_osc = osc;
            return true;
        }
    }
    return false;
}

static void apply_patch_pan_to_voice(uint16_t voice, float pan)
{
    uint16_t base_osc = 0;
    if (!patch_voice_base_osc(voice, &base_osc)) {
        return;
    }

    for (uint8_t osc = 0; osc < g_engine.patch_oscs_per_voice; ++osc) {
        uint16_t target_osc = (uint16_t)(base_osc + osc);
        if (target_osc >= AMY_OSCS) {
            break;
        }

        amy_event event = amy_default_event();
        event.osc = target_osc;
        event.pan_coefs[COEF_CONST] = clamp_float(pan, 0.0f, 1.0f);
        amy_add_event(&event);
    }
}

static void apply_patch_pan_to_synth(uint8_t synth_id, bool pair)
{
    uint16_t voices[MAX_VOICES_PER_INSTRUMENT];
    int voice_count = instrument_get_num_voices(synth_id, voices);
    if (voice_count <= 0) {
        return;
    }

    for (uint8_t role = 0; role < (uint8_t)voice_count && role < AMY_MUSICAL_VOICE_COUNT; ++role) {
        float pan = g_engine.stereo_enabled ?
            (pair ? engine_pair_pan_for_voice(role) : engine_main_pan_for_voice(role)) :
            0.5f;
        apply_patch_pan_to_voice(voices[role], pan);
    }
}

void engine_apply_patch_pan(void)
{
    if (!g_engine.patch_loaded) {
        return;
    }
    apply_patch_pan_to_synth(AMY_PATCH_MAIN_SYNTH, false);
    if (g_engine.patch_pair_loaded) {
        apply_patch_pan_to_synth(AMY_PATCH_PAIR_SYNTH, true);
    }
}

bool engine_patch_filter_override_active(void)
{
    return g_engine.filter_enabled && g_engine.filter_cutoff_hz < (FILTER_CUTOFF_MAX_HZ - 1.0f);
}

void engine_apply_patch_filter(void)
{
    if (!g_engine.patch_loaded) {
        return;
    }

    amy_event event = amy_default_event();
    event.filter_type = FILTER_LPF;
    event.filter_freq_coefs[COEF_CONST] = g_engine.filter_cutoff_hz;
    event.resonance = 0.55f;
    amy_event_send_patch_control(&event, g_engine.patch_oscs_per_voice, g_engine.patch_pair_loaded);
}

void engine_apply_patch_lfo(void)
{
    if (!g_engine.patch_loaded) {
        return;
    }

    amy_event event = amy_default_event();
    event.freq_coefs[COEF_EXT0] = g_engine.lfo_enabled ? 1.0f : 0.0f;
    amy_event_send_patch_control(&event, g_engine.patch_oscs_per_voice, g_engine.patch_pair_loaded);
}

void engine_apply_patch_tremolo(void)
{
    if (!g_engine.patch_loaded) {
        return;
    }

    amy_event event = amy_default_event();
    event.amp_coefs[COEF_EXT1] = g_engine.tremolo_enabled ? 1.0f : 0.0f;
    amy_event_send_patch_control(&event, g_engine.patch_oscs_per_voice, g_engine.patch_pair_loaded);
}

void engine_apply_patch_envelope(void)
{
    if (!g_engine.patch_loaded) {
        return;
    }

    amy_event event = amy_default_event();
    amy_event_apply_envelope(&event, &g_engine.envelope);
    amy_event_send_patch_control(&event, g_engine.patch_oscs_per_voice, g_engine.patch_pair_loaded);
}

void engine_apply_patch_portamento(void)
{
    if (!g_engine.patch_loaded) {
        return;
    }

    amy_event event = amy_default_event();
    event.portamento_ms = g_engine.portamento_ms;
    amy_event_send_patch_control(&event, g_engine.patch_oscs_per_voice, g_engine.patch_pair_loaded);
}

void engine_apply_patch_runtime_controls(bool force_filter)
{
    if (!g_engine.patch_loaded) {
        return;
    }

    if (g_engine.envelope_override_enabled) {
        engine_apply_patch_envelope();
    }
    engine_apply_patch_portamento();
    if (force_filter || engine_patch_filter_override_active()) {
        engine_apply_patch_filter();
    }
    if (g_engine.lfo_enabled) {
        engine_apply_patch_lfo();
    }
    if (g_engine.tremolo_enabled) {
        engine_apply_patch_tremolo();
    }
}

void engine_configure_patch_synth_instance(uint8_t synth_id,
                                           const amy_sound_runtime_t *runtime,
                                           float level_gain)
{
    if (runtime == NULL || runtime->backend != AMY_SOUND_BACKEND_PATCH) {
        return;
    }

    amy_event event = amy_default_event();
    event.synth = synth_id;
    event.patch_number = runtime->patch_number;
    event.num_voices = g_engine.voice_limit;
    event.synth_level = level_gain;
    amy_add_event(&event);
}

static void configure_patch_synth_with_gain(const amy_sound_runtime_t *runtime, float level_gain)
{
    if (!g_engine.initialized || runtime == NULL || runtime->backend != AMY_SOUND_BACKEND_PATCH) {
        return;
    }

    uint8_t voices = g_engine.voice_limit;
    engine_configure_patch_synth_instance(AMY_PATCH_MAIN_SYNTH, runtime, level_gain);

    g_engine.patch_loaded = true;
    g_engine.patch_pair_loaded = false;
    g_engine.patch_number = runtime->patch_number;
    g_engine.patch_voice_count = voices;
    g_engine.patch_oscs_per_voice = runtime->oscs_per_voice;
    g_engine.patch_level_gain = level_gain;

    if (g_engine.stereo_enabled) {
        engine_configure_patch_synth_instance(AMY_PATCH_PAIR_SYNTH, runtime, level_gain);
        g_engine.patch_pair_loaded = true;
    }

    if (g_engine.chorus_enabled) {
        engine_send_chorus(true);
    }
    engine_apply_patch_pan();
    engine_apply_patch_runtime_controls(false);
    ESP_LOGI(TAG,
             "patch synths=%u patch=%u %s voices=%u oscs_per_voice=%u level_gain=%.4f alloc_oscs=%u",
             (unsigned)(1U + (g_engine.patch_pair_loaded ? 1U : 0U)),
             runtime->patch_number,
             runtime->patch_label != NULL ? runtime->patch_label : "",
             voices,
             runtime->oscs_per_voice,
             level_gain,
             (unsigned)engine_allocated_patch_osc_count());
}

void engine_configure_patch_synth(const amy_sound_runtime_t *runtime)
{
    configure_patch_synth_with_gain(runtime, synth_level_gain_sound(g_engine.sound));
}

static void replay_active_patch_voices(const amy_sound_runtime_t *runtime)
{
    if (runtime == NULL || runtime->backend != AMY_SOUND_BACKEND_PATCH) {
        return;
    }

    for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
        if (g_engine.voices[i].active && g_engine.voices[i].backend == AMY_SOUND_BACKEND_PATCH) {
            g_engine.voices[i].pair_active = engine_note_on_patch(g_engine.voices[i].note, runtime);
        }
    }
}

void engine_reload_patch_synth_preserving_notes(void)
{
    const amy_sound_runtime_t *runtime = amy_runtime_for_sound(g_engine.sound);
    if (!g_engine.patch_loaded || runtime->backend != AMY_SOUND_BACKEND_PATCH) {
        return;
    }

    engine_configure_patch_synth(runtime);
    replay_active_patch_voices(runtime);
}

void engine_release_patch_synth_instance(uint8_t synth_id)
{
    amy_event event = amy_default_event();
    event.synth = synth_id;
    event.num_voices = 0;
    amy_add_event(&event);
}

void engine_release_patch_synth(void)
{
    if (!g_engine.initialized || !g_engine.patch_loaded) {
        return;
    }

    if (g_engine.patch_pair_loaded) {
        engine_release_patch_synth_instance(AMY_PATCH_PAIR_SYNTH);
    }
    engine_release_patch_synth_instance(AMY_PATCH_MAIN_SYNTH);

    g_engine.patch_loaded = false;
    g_engine.patch_pair_loaded = false;
    g_engine.patch_number = 0;
    g_engine.patch_voice_count = 0;
    g_engine.patch_oscs_per_voice = 0;
    g_engine.patch_level_gain = 1.0f;
}
