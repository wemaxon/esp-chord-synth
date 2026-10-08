#include "engine/engine.h"

#include <string.h>

#include "domain/level_gain.h"
#include "engine/internal.h"
#include "esp_log.h"

static const char *TAG = "SYNTH_AMY";

static const float RAW_NOTE_AMP = 0.62f;
static const float RAW_STEREO_PAIR_AMP_SCALE = 0.62f;

static uint8_t main_osc_for_voice(uint8_t voice)
{
    return voice;
}

static uint8_t pair_osc_for_voice(uint8_t voice)
{
    return (uint8_t)(voice + AMY_STEREO_PAIR_OFFSET);
}

float engine_main_pan_for_voice(uint8_t voice)
{
    if (!g_engine.stereo_enabled || voice >= AMY_MUSICAL_VOICE_COUNT) {
        return 0.5f;
    }
    return amy_voice_map_main_pan(voice);
}

float engine_pair_pan_for_voice(uint8_t voice)
{
    return 1.0f - engine_main_pan_for_voice(voice);
}

static float raw_amp_scale_for_runtime(const amy_sound_runtime_t *runtime)
{
    return g_engine.stereo_enabled ?
               RAW_STEREO_PAIR_AMP_SCALE : 1.0f;
}

uint16_t engine_active_osc_count(void)
{
    const amy_sound_runtime_t *runtime = amy_runtime_for_sound(g_engine.sound);
    uint16_t active = 0;

    for (uint8_t voice = 0; voice < AMY_MUSICAL_VOICE_COUNT; ++voice) {
        if (g_engine.voices[voice].active) {
            if (g_engine.voices[voice].backend == AMY_SOUND_BACKEND_PATCH) {
                active = (uint16_t)(active + runtime->oscs_per_voice *
                                             (g_engine.voices[voice].pair_active ? 2U : 1U));
            } else {
                active = (uint16_t)(active + 1U + (g_engine.voices[voice].pair_active ? 1U : 0U));
            }
        }
    }
    return active;
}

uint16_t engine_allocated_patch_osc_count(void)
{
    uint16_t allocated = SYNTH_AMY_DRUM_OSC_COUNT;
    if (!g_engine.patch_loaded) {
        return allocated;
    }
    uint16_t synth_count = (uint16_t)(1U + (g_engine.patch_pair_loaded ? 1U : 0U));
    return (uint16_t)(allocated +
                      ((uint16_t)g_engine.patch_voice_count * (uint16_t)g_engine.patch_oscs_per_voice * synth_count));
}

static void raw_profile_envelope(const amy_sound_runtime_t *runtime, synth_envelope_t *envelope)
{
    if (runtime == NULL || envelope == NULL) {
        return;
    }

    envelope->attack_ms = runtime->raw.attack_ms;
    envelope->decay_ms = runtime->raw.decay_ms;
    envelope->sustain_level = runtime->raw.sustain_level;
    envelope->release_ms = runtime->raw.release_ms;
}

static const synth_envelope_t *effective_raw_envelope(const amy_sound_runtime_t *runtime,
                                                      synth_envelope_t *profile_envelope)
{
    if (g_engine.envelope_override_enabled) {
        return &g_engine.envelope;
    }

    raw_profile_envelope(runtime, profile_envelope);
    return profile_envelope;
}

static amy_filter_controls_t current_filter_controls(void)
{
    return (amy_filter_controls_t){
        .enabled = g_engine.filter_enabled,
        .cutoff_hz = g_engine.filter_cutoff_hz,
        .minimum_hz = FILTER_CUTOFF_MIN_HZ,
        .maximum_hz = FILTER_CUTOFF_MAX_HZ,
    };
}

static void amy_note_off_raw_osc(uint16_t osc)
{
    amy_event event;
    amy_event_build_raw_note_off(&event, osc);
    amy_add_event(&event);
}

static float raw_amp_for_voice(uint8_t voice, const amy_sound_runtime_t *runtime, float amp_scale)
{
    if (voice >= AMY_MUSICAL_VOICE_COUNT || runtime == NULL) {
        return 0.0f;
    }
    return RAW_NOTE_AMP * runtime->raw.amp * amy_voice_map_role_amp(voice) * amp_scale *
           synth_level_gain_sound(g_engine.sound);
}

static void amy_note_on_raw_osc(uint8_t voice,
                                uint8_t osc,
                                uint8_t midi_note,
                                const amy_sound_runtime_t *runtime,
                                float pan,
                                float detune_semitones,
                                float amp_scale)
{
    if (voice >= AMY_MUSICAL_VOICE_COUNT || runtime == NULL) {
        return;
    }

    synth_envelope_t profile_envelope = {0};
    amy_raw_note_event_config_t config = {
        .amplitude = raw_amp_for_voice(voice, runtime, amp_scale),
        .pan = pan,
        .detune_semitones = detune_semitones,
        .tremolo_enabled = g_engine.tremolo_enabled,
        .lfo_enabled = g_engine.lfo_enabled,
        .portamento_ms = g_engine.portamento_ms,
        .filter = current_filter_controls(),
        .envelope = effective_raw_envelope(runtime, &profile_envelope),
    };
    amy_sound_runtime_t effective_runtime = *runtime;
    if (g_engine.sound == SYNTH_SOUND_MIC_SAMPLE && runtime->backend == AMY_SOUND_BACKEND_PCM) {
        effective_runtime.pcm_preset = (int16_t)g_engine.mic_sample_preset;
    }
    amy_event event;
    amy_event_build_raw_note(&event, osc, midi_note, &effective_runtime, &config);
    amy_add_event(&event);
}

static void amy_note_on_raw(uint8_t voice, uint8_t midi_note, const amy_sound_runtime_t *runtime)
{
    float amp_scale = raw_amp_scale_for_runtime(runtime);
    amy_note_on_raw_osc(voice,
                        main_osc_for_voice(voice),
                        midi_note,
                        runtime,
                        engine_main_pan_for_voice(voice),
                        0.0f,
                        amp_scale);

    g_engine.voices[voice].pair_active = false;
    if (g_engine.stereo_enabled) {
        amy_note_on_raw_osc(voice,
                            pair_osc_for_voice(voice),
                            midi_note,
                            runtime,
                            engine_pair_pan_for_voice(voice),
                            RAW_STEREO_PAIR_DETUNE_SEMITONES,
                            amp_scale);
        g_engine.voices[voice].pair_active = true;
    }
}

void engine_note_on_patch_synth(uint8_t synth_id,
                                float midi_note,
                                const amy_sound_runtime_t *runtime)
{
    amy_event event;
    amy_event_build_patch_note(&event, synth_id, midi_note, runtime, g_engine.portamento_ms);
    amy_add_event(&event);
}

bool engine_note_on_patch(uint8_t midi_note, const amy_sound_runtime_t *runtime)
{
    engine_note_on_patch_synth(AMY_PATCH_MAIN_SYNTH, (float)midi_note, runtime);
    if (g_engine.stereo_enabled && g_engine.patch_pair_loaded) {
        engine_note_on_patch_synth(AMY_PATCH_PAIR_SYNTH,
                                   (float)midi_note + RAW_STEREO_PAIR_DETUNE_SEMITONES,
                                   runtime);
        return true;
    }
    return false;
}

static void amy_note_off_patch_synth(uint8_t synth_id, uint8_t midi_note)
{
    amy_event event;
    amy_event_build_patch_note_off(&event, synth_id, midi_note);
    amy_add_event(&event);
}

static void amy_note_off_patch(uint8_t midi_note)
{
    amy_note_off_patch_synth(AMY_PATCH_MAIN_SYNTH, midi_note);
    if (g_engine.patch_pair_loaded) {
        amy_note_off_patch_synth(AMY_PATCH_PAIR_SYNTH, midi_note);
    }
}

void engine_apply_raw_filter(uint8_t voice)
{
    const amy_sound_runtime_t *runtime = amy_runtime_for_sound(g_engine.sound);
    if (voice >= AMY_MUSICAL_VOICE_COUNT ||
        (runtime->backend != AMY_SOUND_BACKEND_RAW && runtime->backend != AMY_SOUND_BACKEND_PCM)) {
        return;
    }

    amy_event event = amy_default_event();
    amy_filter_controls_t controls = current_filter_controls();
    amy_event_apply_filter(&event, &runtime->raw, &controls);
    amy_event_send_raw_control(&event, main_osc_for_voice(voice),
                               pair_osc_for_voice(voice), g_engine.voices[voice].pair_active);
}

void engine_apply_raw_lfo(uint8_t voice)
{
    if (voice >= AMY_MUSICAL_VOICE_COUNT) {
        return;
    }
    amy_event event = amy_default_event();
    event.freq_coefs[COEF_EXT0] = g_engine.lfo_enabled ? 1.0f : 0.0f;
    amy_event_send_raw_control(&event, main_osc_for_voice(voice),
                               pair_osc_for_voice(voice), g_engine.voices[voice].pair_active);
}

void engine_apply_raw_envelope(uint8_t voice)
{
    if (voice >= AMY_MUSICAL_VOICE_COUNT) {
        return;
    }

    const amy_sound_runtime_t *runtime = amy_runtime_for_sound(g_engine.sound);
    synth_envelope_t profile_envelope = {0};
    const synth_envelope_t *envelope = effective_raw_envelope(runtime, &profile_envelope);

    amy_event event = amy_default_event();
    amy_event_apply_envelope(&event, envelope);
    amy_event_send_raw_control(&event, main_osc_for_voice(voice),
                               pair_osc_for_voice(voice), g_engine.voices[voice].pair_active);
}

void engine_apply_raw_portamento(uint8_t voice)
{
    if (voice >= AMY_MUSICAL_VOICE_COUNT) {
        return;
    }
    amy_event event = amy_default_event();
    event.portamento_ms = g_engine.portamento_ms;
    amy_event_send_raw_control(&event, main_osc_for_voice(voice),
                               pair_osc_for_voice(voice), g_engine.voices[voice].pair_active);
}

void engine_apply_raw_tremolo(uint8_t voice)
{
    if (voice >= AMY_MUSICAL_VOICE_COUNT) {
        return;
    }
    amy_event event = amy_default_event();
    event.amp_coefs[COEF_EXT1] = g_engine.tremolo_enabled ? 1.0f : 0.0f;
    amy_event_send_raw_control(&event, main_osc_for_voice(voice),
                               pair_osc_for_voice(voice), g_engine.voices[voice].pair_active);
}

void engine_apply_raw_stereo_state(uint8_t voice, const amy_sound_runtime_t *runtime)
{
    if (voice >= AMY_MUSICAL_VOICE_COUNT || runtime == NULL ||
        (runtime->backend != AMY_SOUND_BACKEND_RAW && runtime->backend != AMY_SOUND_BACKEND_PCM) ||
        !g_engine.voices[voice].active) {
        return;
    }

    bool pairs_enabled = g_engine.stereo_enabled;
    float amp_scale = pairs_enabled ? RAW_STEREO_PAIR_AMP_SCALE : 1.0f;

    amy_event main_event = amy_default_event();
    main_event.osc = main_osc_for_voice(voice);
    main_event.amp_coefs[COEF_CONST] = raw_amp_for_voice(voice, runtime, amp_scale);
    main_event.pan_coefs[COEF_CONST] = pairs_enabled ? engine_main_pan_for_voice(voice) : 0.5f;
    amy_add_event(&main_event);

    if (pairs_enabled) {
        if (!g_engine.voices[voice].pair_active) {
            amy_note_on_raw_osc(voice,
                                pair_osc_for_voice(voice),
                                g_engine.voices[voice].note,
                                runtime,
                                engine_pair_pan_for_voice(voice),
                                RAW_STEREO_PAIR_DETUNE_SEMITONES,
                                amp_scale);
            g_engine.voices[voice].pair_active = true;
        }
    } else if (g_engine.voices[voice].pair_active) {
        amy_note_off_raw_osc(pair_osc_for_voice(voice));
        g_engine.voices[voice].pair_active = false;
    }
}

static void release_voice(uint8_t voice)
{
    if (voice >= AMY_MUSICAL_VOICE_COUNT || !g_engine.voices[voice].active) {
        return;
    }

    if (g_engine.voices[voice].backend == AMY_SOUND_BACKEND_PATCH) {
        amy_note_off_patch(g_engine.voices[voice].note);
    } else {
        amy_note_off_raw_osc(main_osc_for_voice(voice));
        if (g_engine.voices[voice].pair_active) {
            amy_note_off_raw_osc(pair_osc_for_voice(voice));
        }
    }

    g_engine.voices[voice].pair_active = false;
    g_engine.voices[voice].active = false;
}

static void release_slot_voices(uint8_t slot)
{
    for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
        if (g_engine.voices[i].active && g_engine.voices[i].slot == slot) {
            release_voice(i);
        }
    }
}

static void play_voice(uint8_t slot, uint8_t role, uint8_t note, const amy_sound_runtime_t *runtime)
{
    if (role >= AMY_MUSICAL_VOICE_COUNT || runtime == NULL) {
        return;
    }

    release_voice(role);

    bool pair_active = false;
    if (runtime->backend == AMY_SOUND_BACKEND_PATCH) {
        pair_active = engine_note_on_patch(note, runtime);
    } else {
        amy_note_on_raw(role, note, runtime);
        pair_active = g_engine.voices[role].pair_active;
    }

    g_engine.voices[role].active = true;
    g_engine.voices[role].pair_active = pair_active;
    g_engine.voices[role].backend = runtime->backend;
    g_engine.voices[role].slot = slot;
    g_engine.voices[role].note = note;
    g_engine.voices[role].age = ++g_engine.voice_age;
}

esp_err_t synth_amy_chord_off(uint8_t slot)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    release_slot_voices(slot);
    return ESP_OK;
}

esp_err_t synth_amy_chord_on(uint8_t slot, const synth_chord_t *chord)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    if (slot >= SYNTH_CHORD_BUTTON_COUNT || chord == NULL || chord->note_count == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    release_slot_voices(slot);

    const amy_sound_runtime_t *runtime = amy_runtime_for_sound(g_engine.sound);
    if (runtime->backend == AMY_SOUND_BACKEND_PATCH && !g_engine.patch_loaded) {
        engine_configure_patch_synth(runtime);
    }

    amy_voice_assignment_t assignments[AMY_MUSICAL_VOICE_COUNT];
    amy_voice_map_build_assignment(chord, assignments);

    const uint8_t *priority = amy_voice_map_role_priority(runtime->backend);
    uint8_t limit = g_engine.voice_limit;
    uint8_t played = 0;

    for (uint8_t index = 0; index < AMY_MUSICAL_VOICE_COUNT; ++index) {
        uint8_t role = priority[index];
        if (role >= AMY_MUSICAL_VOICE_COUNT) {
            continue;
        }
        if (!assignments[role].enabled) {
            continue;
        }
        if (played >= limit) {
            continue;
        }
        play_voice(slot, role, assignments[role].note, runtime);
        ++played;
    }

    return ESP_OK;
}

esp_err_t synth_amy_chord_voice_on(uint8_t slot, const synth_chord_t *chord, uint8_t voice_index)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    if (slot >= SYNTH_CHORD_BUTTON_COUNT || chord == NULL || chord->note_count == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    const amy_sound_runtime_t *runtime = amy_runtime_for_sound(g_engine.sound);
    if (runtime->backend == AMY_SOUND_BACKEND_PATCH && !g_engine.patch_loaded) {
        engine_configure_patch_synth(runtime);
    }

    amy_voice_assignment_t assignments[AMY_MUSICAL_VOICE_COUNT];
    amy_voice_map_build_assignment(chord, assignments);

    const uint8_t *priority = amy_voice_map_role_priority(runtime->backend);
    uint8_t limit = g_engine.voice_limit;
    uint8_t played = 0;
    uint8_t available = 0;

    for (uint8_t index = 0; index < AMY_MUSICAL_VOICE_COUNT; ++index) {
        uint8_t role = priority[index];
        if (role >= AMY_MUSICAL_VOICE_COUNT || !assignments[role].enabled) {
            continue;
        }
        if (available == voice_index) {
            if (played >= limit) {
                return ESP_ERR_NOT_SUPPORTED;
            }
            play_voice(slot, role, assignments[role].note, runtime);
            ESP_LOGD(TAG,
                     "voice on slot=%u role=%s note=%u active_oscs=%u alloc_oscs=%u",
                     slot + 1,
                     amy_voice_map_role_name(role),
                     assignments[role].note,
                     (unsigned)engine_active_osc_count(),
                     (unsigned)engine_allocated_patch_osc_count());
            return ESP_OK;
        }
        ++available;
        if (played < limit) {
            ++played;
        }
    }

    return ESP_ERR_NOT_FOUND;
}

esp_err_t synth_amy_musical_all_off(void)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
        release_voice(i);
    }
    return ESP_OK;
}

esp_err_t synth_amy_all_off(void)
{
    esp_err_t err = synth_amy_musical_all_off();
    if (err != ESP_OK) {
        return err;
    }
    for (uint8_t i = 0; i < SYNTH_AMY_DRUM_OSC_COUNT; ++i) {
        amy_note_off_raw_osc((uint16_t)(g_engine.drum_osc_base + i));
    }
    return ESP_OK;
}
