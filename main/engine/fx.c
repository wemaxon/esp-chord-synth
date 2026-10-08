#include "engine/engine.h"

#include <math.h>

#include "engine/flanger.h"
#include "engine/internal.h"
#include "esp_log.h"
#include "freertos/task.h"

#define SYNTH_DELAY_MAX_SAMPLES 32768U
#define SYNTH_DELAY_MAX_MS (((float)SYNTH_DELAY_MAX_SAMPLES * 1000.0f) / (float)AMY_SAMPLE_RATE)

static const char *TAG = "SYNTH_AMY";

static const float MASTER_VOLUME_MIN_DB = -56.0f;
static const float MASTER_VOLUME_MAX_DB = -3.0f;
static const float MASTER_VOLUME_MUTE_THRESHOLD = 0.005f;
static const float AMY_GLOBAL_VOLUME_UNITY = 10.0f;
static const float SYNTH_REVERB_LEVEL = 0.28f;
static const float SYNTH_REVERB_LIVENESS = 0.85f;
static const float SYNTH_REVERB_DAMPING = 0.45f;
static const float SYNTH_REVERB_XOVER_HZ = 3000.0f;
static const float SYNTH_CHORUS_LEVEL = 0.30f;
static const float SYNTH_CHORUS_LFO_HZ = 0.55f;
static const float SYNTH_CHORUS_DEPTH = 0.55f;
/* Before AMY 1.2.171 the modulation used the full 512-sample line even when
 * max_delay was 320. Request that span explicitly to preserve the chorus sound. */
static const float SYNTH_CHORUS_MAX_DELAY_SAMPLES = 512.0f;
static const float SYNTH_DELAY_LEVEL = 0.28f;
static const float SYNTH_DELAY_FEEDBACK = 0.32f;
static const float SYNTH_DELAY_FILTER_COEF = 0.28f;
static const float SYNTH_TREMOLO_MAX_DEPTH = 0.95f;
static const float LFO_MAX_PITCH_SEMITONES = 2.0f;
static const uint32_t ENVELOPE_ATTACK_MIN_MS = 1;
static const uint32_t ENVELOPE_ATTACK_MAX_MS = 2000;
static const uint32_t ENVELOPE_DECAY_MIN_MS = 1;
static const uint32_t ENVELOPE_DECAY_MAX_MS = 5000;
static const uint32_t ENVELOPE_RELEASE_MIN_MS = 1;
static const uint32_t ENVELOPE_RELEASE_MAX_MS = 5000;
static const uint16_t PORTAMENTO_MAX_MS = 1000;

float engine_external_coef(uint16_t channel)
{
    switch (channel) {
    case 0:
        return g_engine.lfo_pitch_octaves;
    case 1:
        return g_engine.tremolo_amp_offset;
    default:
        return 0.0f;
    }
}

static float db_to_gain(float db)
{
    return powf(10.0f, db / 20.0f);
}

static float master_volume_to_amy_volume(float normalized_volume)
{
    float normalized = clamp_float(normalized_volume, 0.0f, 1.0f);
    if (normalized <= MASTER_VOLUME_MUTE_THRESHOLD) {
        return 0.0f;
    }

    float shaped = sqrtf(normalized);
    float db = MASTER_VOLUME_MIN_DB + shaped * (MASTER_VOLUME_MAX_DB - MASTER_VOLUME_MIN_DB);
    return AMY_GLOBAL_VOLUME_UNITY * db_to_gain(db);
}

static void enqueue_master_volume(float normalized_volume)
{
    amy_event_send_volume(master_volume_to_amy_volume(normalized_volume));
}

static void set_chorus_fields(amy_event *event, bool enabled)
{
    event->chorus_level = enabled ? SYNTH_CHORUS_LEVEL : 0.0f;
    if (enabled) {
        event->chorus_max_delay = SYNTH_CHORUS_MAX_DELAY_SAMPLES;
        event->chorus_lfo_freq = SYNTH_CHORUS_LFO_HZ;
        event->chorus_depth = SYNTH_CHORUS_DEPTH;
    }
}

void engine_send_chorus(bool enabled)
{
    amy_event event;
    amy_clear_event(&event);
    event.bus = AMY_SYNTH_BUS;
    set_chorus_fields(&event, enabled);
    amy_add_event(&event);
}

/* Juno patches carry EQ and chorus; AMY applies them to the synth bus when the
 * patch loads. Clear the previous patch's colour first so other sounds start
 * flat, and let an enabled user Chorus win over the patch's own setting.
 * One event only: amy_event is 876 bytes and this runs on the app task stack. */
void engine_reset_synth_bus_fx(void)
{
    amy_event event;
    amy_event_build_synth_bus_reset(&event);
    if (g_engine.chorus_enabled) {
        set_chorus_fields(&event, true);
    }
    amy_add_event(&event);
}

esp_err_t synth_amy_set_volume(float normalized_volume)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    enqueue_master_volume(normalized_volume);
    return ESP_OK;
}

esp_err_t synth_amy_set_filter_enabled(bool enabled)
{
    bool old_patch_override = engine_patch_filter_override_active();
    g_engine.filter_enabled = enabled;
    bool new_patch_override = engine_patch_filter_override_active();
    if (!g_engine.initialized) {
        return ESP_OK;
    }

    if (g_engine.patch_loaded) {
        if (new_patch_override) {
            engine_apply_patch_filter();
        } else if (old_patch_override) {
            engine_reload_patch_synth_preserving_notes();
        }
        return ESP_OK;
    }

    for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
        if (g_engine.voices[i].active) {
            engine_apply_raw_filter(i);
        }
    }
    return ESP_OK;
}

esp_err_t synth_amy_set_filter_cutoff(float cutoff_hz)
{
    bool old_patch_override = engine_patch_filter_override_active();
    g_engine.filter_cutoff_hz = clamp_float(cutoff_hz, FILTER_CUTOFF_MIN_HZ, FILTER_CUTOFF_MAX_HZ);
    bool new_patch_override = engine_patch_filter_override_active();
    if (!g_engine.initialized) {
        return ESP_OK;
    }

    if (g_engine.patch_loaded) {
        if (new_patch_override) {
            engine_apply_patch_filter();
        } else if (old_patch_override) {
            engine_reload_patch_synth_preserving_notes();
        }
        return ESP_OK;
    }

    for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
        if (g_engine.voices[i].active) {
            engine_apply_raw_filter(i);
        }
    }
    return ESP_OK;
}

esp_err_t synth_amy_set_reverb_enabled(bool enabled)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    amy_event event = amy_default_event();
    event.bus = AMY_SYNTH_BUS;
    event.reverb_level = enabled ? SYNTH_REVERB_LEVEL : 0.0f;
    if (enabled) {
        event.reverb_liveness = SYNTH_REVERB_LIVENESS;
        event.reverb_damping = SYNTH_REVERB_DAMPING;
        event.reverb_xover_hz = SYNTH_REVERB_XOVER_HZ;
    }
    amy_add_event(&event);
    ESP_LOGI(TAG, "reverb %s", enabled ? "on" : "off");
    return ESP_OK;
}

esp_err_t synth_amy_set_chorus_enabled(bool enabled)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    g_engine.chorus_enabled = enabled;
    engine_send_chorus(enabled);
    ESP_LOGI(TAG, "chorus %s", enabled ? "on" : "off");
    return ESP_OK;
}

esp_err_t synth_amy_set_delay_enabled(bool enabled, float delay_ms)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    delay_ms = clamp_float(delay_ms, 1.0f, SYNTH_DELAY_MAX_MS);
    amy_event event = amy_default_event();
    event.bus = AMY_SYNTH_BUS;
    event.echo_max_delay_ms = SYNTH_DELAY_MAX_MS;
    event.echo_level = enabled ? SYNTH_DELAY_LEVEL : 0.0f;
    if (enabled) {
        event.echo_delay_ms = delay_ms;
        event.echo_feedback = SYNTH_DELAY_FEEDBACK;
        event.echo_filter_coef = SYNTH_DELAY_FILTER_COEF;
    }
    amy_add_event(&event);
    ESP_LOGI(TAG, "delay %s %.1f ms", enabled ? "on" : "off", delay_ms);
    return ESP_OK;
}

esp_err_t synth_amy_set_tremolo_enabled(bool enabled)
{
    g_engine.tremolo_enabled = enabled;
    if (!enabled) {
        g_engine.tremolo_amp_offset = 0.0f;
    }
    if (!g_engine.initialized) {
        return ESP_OK;
    }

    if (g_engine.patch_loaded) {
        engine_apply_patch_tremolo();
    } else {
        for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
            if (g_engine.voices[i].active) {
                engine_apply_raw_tremolo(i);
            }
        }
    }
    ESP_LOGI(TAG, "tremolo %s", enabled ? "on" : "off");
    return ESP_OK;
}

esp_err_t synth_amy_set_tremolo_amount(float amount)
{
    amount = clamp_float(amount, 0.0f, SYNTH_TREMOLO_MAX_DEPTH);
    g_engine.tremolo_amp_offset = -amount;
    return ESP_OK;
}

esp_err_t synth_amy_set_flanger_enabled(bool enabled)
{
    synth_amy_flanger_set_enabled(enabled);
    ESP_LOGI(TAG, "flanger %s", enabled ? "on" : "off");
    return ESP_OK;
}

esp_err_t synth_amy_set_stereo_enabled(bool enabled)
{
    g_engine.stereo_enabled = enabled;
    if (!g_engine.initialized) {
        return ESP_OK;
    }

    engine_graph_lock();
    const amy_sound_runtime_t *runtime = amy_runtime_for_sound(g_engine.sound);
    if (runtime->backend == AMY_SOUND_BACKEND_PATCH) {
        if (g_engine.patch_loaded && g_engine.stereo_enabled && !g_engine.patch_pair_loaded) {
            engine_configure_patch_synth_instance(AMY_PATCH_PAIR_SYNTH, runtime, g_engine.patch_level_gain);
            g_engine.patch_pair_loaded = true;
            engine_apply_patch_pan();
            engine_apply_patch_runtime_controls(false);
            for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
                if (g_engine.voices[i].active && g_engine.voices[i].backend == AMY_SOUND_BACKEND_PATCH) {
                    engine_note_on_patch_synth(AMY_PATCH_PAIR_SYNTH,
                                               (float)g_engine.voices[i].note + RAW_STEREO_PAIR_DETUNE_SEMITONES,
                                               runtime);
                    g_engine.voices[i].pair_active = true;
                }
            }
        } else if (g_engine.patch_loaded && !g_engine.stereo_enabled && g_engine.patch_pair_loaded) {
            engine_release_patch_synth_instance(AMY_PATCH_PAIR_SYNTH);
            g_engine.patch_pair_loaded = false;
            for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
                if (g_engine.voices[i].backend == AMY_SOUND_BACKEND_PATCH) {
                    g_engine.voices[i].pair_active = false;
                }
            }
            engine_apply_patch_pan();
        } else if (g_engine.patch_loaded) {
            engine_apply_patch_pan();
        }
    } else {
        for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
            engine_apply_raw_stereo_state(i, runtime);
        }
    }
    engine_graph_unlock();

    ESP_LOGI(TAG,
             "stereo pairs %s backend=%s detune=%.1f cents alloc_oscs=%u",
             g_engine.stereo_enabled ? "on" : "off",
             amy_runtime_backend_name(runtime->backend),
             g_engine.stereo_enabled ? RAW_STEREO_PAIR_DETUNE_SEMITONES * 100.0f : 0.0f,
             (unsigned)engine_allocated_patch_osc_count());
    return ESP_OK;
}

esp_err_t synth_amy_set_lfo_enabled(bool enabled)
{
    g_engine.lfo_enabled = enabled;
    if (!enabled) {
        g_engine.lfo_pitch_octaves = 0.0f;
    }
    if (!g_engine.initialized) {
        return ESP_OK;
    }

    if (g_engine.patch_loaded) {
        engine_apply_patch_lfo();
    } else {
        for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
            if (g_engine.voices[i].active) {
                engine_apply_raw_lfo(i);
            }
        }
    }
    ESP_LOGI(TAG, "pitch lfo %s", enabled ? "on" : "off");
    return ESP_OK;
}

esp_err_t synth_amy_set_lfo_pitch(float semitones)
{
    semitones = clamp_float(semitones, -LFO_MAX_PITCH_SEMITONES, LFO_MAX_PITCH_SEMITONES);
    g_engine.lfo_pitch_octaves = semitones / 12.0f;
    return ESP_OK;
}

esp_err_t synth_amy_set_envelope(const synth_envelope_t *envelope)
{
    if (envelope == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    synth_envelope_t next = {
        .attack_ms = clamp_u32(envelope->attack_ms,
                               ENVELOPE_ATTACK_MIN_MS,
                               ENVELOPE_ATTACK_MAX_MS),
        .decay_ms = clamp_u32(envelope->decay_ms,
                              ENVELOPE_DECAY_MIN_MS,
                              ENVELOPE_DECAY_MAX_MS),
        .sustain_level = clamp_float(envelope->sustain_level, 0.0f, 1.0f),
        .release_ms = clamp_u32(envelope->release_ms,
                                ENVELOPE_RELEASE_MIN_MS,
                                ENVELOPE_RELEASE_MAX_MS),
    };

    g_engine.envelope = next;
    g_engine.envelope_override_enabled = true;

    if (!g_engine.initialized) {
        return ESP_OK;
    }

    if (g_engine.patch_loaded) {
        engine_apply_patch_envelope();
    } else {
        for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
            if (g_engine.voices[i].active) {
                engine_apply_raw_envelope(i);
            }
        }
    }

    ESP_LOGI(TAG,
             "envelope attack=%lu decay=%lu sustain=%.2f release=%lu",
             (unsigned long)g_engine.envelope.attack_ms,
             (unsigned long)g_engine.envelope.decay_ms,
             g_engine.envelope.sustain_level,
             (unsigned long)g_engine.envelope.release_ms);
    return ESP_OK;
}

esp_err_t synth_amy_set_portamento(uint16_t portamento_ms)
{
    if (portamento_ms > PORTAMENTO_MAX_MS) {
        portamento_ms = PORTAMENTO_MAX_MS;
    }
    if (g_engine.portamento_ms == portamento_ms) {
        return ESP_OK;
    }

    g_engine.portamento_ms = portamento_ms;
    if (!g_engine.initialized) {
        return ESP_OK;
    }

    if (g_engine.patch_loaded) {
        engine_apply_patch_portamento();
    } else {
        for (uint8_t i = 0; i < AMY_MUSICAL_VOICE_COUNT; ++i) {
            if (g_engine.voices[i].active) {
                engine_apply_raw_portamento(i);
            }
        }
    }

    ESP_LOGI(TAG, "portamento=%ums", (unsigned)g_engine.portamento_ms);
    return ESP_OK;
}
