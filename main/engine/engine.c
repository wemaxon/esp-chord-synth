#include "engine/engine.h"

#include <inttypes.h>
#include <math.h>
#include <string.h>

#include "board/board.h"
#include "domain/level_gain.h"
#include "engine/audio.h"
#include "engine/beat.h"
#include "engine/flanger.h"
#include "engine/internal.h"
#include "engine/looper.h"
#include "engine/mic.h"
#include "engine/perf.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/task.h"

static const char *TAG = "SYNTH_AMY";

/* Oscillators: the largest patch set (DX7: 8 per voice, two synths for the
 * stereo pairs), the reserved drum oscillators and headroom for raw voices. */
#define AMY_MAX_OSCS 160
_Static_assert(AMY_MAX_OSCS >= AMY_MUSICAL_VOICE_COUNT * AMY_DX7_OSCS_PER_VOICE * AMY_PATCH_SYNTH_COUNT + 16 + 20,
               "AMY oscillator pool too small");

static const uint16_t AMY_DRUM_OSC_RESERVATION_OWNER = UINT16_MAX - 1U;
static const float SYNTH_AMY_DRUM_AMP = 0.56f;

static uint8_t clamp_voice_count(uint8_t count)
{
    if (count == 0) {
        return 1;
    }
    if (count > AMY_MUSICAL_VOICE_COUNT) {
        return AMY_MUSICAL_VOICE_COUNT;
    }
    return count;
}

engine_state_t g_engine = {
    .voice_limit = AMY_MUSICAL_VOICE_COUNT,
    .envelope = {
        .attack_ms = 25,
        .decay_ms = 260,
        .sustain_level = 0.66f,
        .release_ms = 450,
    },
    .sound = SYNTH_SOUND_SAW,
    .patch_level_gain = 1.0f,
    .filter_enabled = true,
    .filter_cutoff_hz = FILTER_CUTOFF_MAX_HZ,
    .stereo_enabled = true,
    .mic_sample_preset = 1024U,
};

/* The synth bus as it reaches the output (int16, interleaved), without the
 * drum bus. The looper records this, so a running beat stays live on its own
 * bus instead of being baked into loops. */
static int16_t s_synth_bus_block[AMY_BLOCK_SIZE * AMY_NCHANS];

static int16_t synth_bus_output_sample(float value)
{
    /* AMY's final mix: 0.1 x bus volume, S8.23 -> 15-bit, then the ESP-IDF
     * one-bit headroom shift. Soft clipping is approximated by saturation. */
    float scaled = value * 0.1f * amy_global.volume[AMY_SYNTH_BUS] * 16384.0f;
    if (scaled > 32767.0f) {
        return 32767;
    }
    if (scaled < -32768.0f) {
        return -32768;
    }
    return (int16_t)scaled;
}

static void amy_bus_postprocess(uint16_t bus, SAMPLE *buf, uint16_t len)
{
    if (bus != AMY_SYNTH_BUS) {
        return;
    }
    synth_amy_flanger_process(buf, len);
    uint16_t frames = len < AMY_BLOCK_SIZE ? len : AMY_BLOCK_SIZE;
    for (uint16_t i = 0; i < frames; ++i) {
        for (uint16_t c = 0; c < AMY_NCHANS; ++c) {
            s_synth_bus_block[i * AMY_NCHANS + c] = synth_bus_output_sample(S2F(buf[c * len + i]));
        }
    }
}

static const int16_t *synth_bus_block(void)
{
    return s_synth_bus_block;
}

void engine_graph_lock(void)
{
    xSemaphoreTake(g_engine.graph_lock, portMAX_DELAY);
}

void engine_graph_unlock(void)
{
    xSemaphoreGive(g_engine.graph_lock);
}

static void reserve_drum_oscillators(void)
{
    if (osc_to_voice == NULL) {
        return;
    }

    for (uint8_t i = 0; i < SYNTH_AMY_DRUM_OSC_COUNT; ++i) {
        osc_to_voice[g_engine.drum_osc_base + i] = AMY_DRUM_OSC_RESERVATION_OWNER;
    }
}

esp_err_t synth_amy_set_sound(synth_sound_t sound)
{
    if (sound >= SYNTH_SOUND_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }
    if (sound == SYNTH_SOUND_MIC_SAMPLE && !g_engine.mic_sample_ready) {
        return ESP_ERR_INVALID_STATE;
    }

    const amy_sound_runtime_t *runtime = amy_runtime_for_sound(sound);
    if (g_engine.initialized && sound == g_engine.sound &&
        (runtime->backend != AMY_SOUND_BACKEND_PATCH || g_engine.patch_loaded)) {
        return ESP_OK;
    }

    if (g_engine.initialized) {
        engine_graph_lock();
    }

    if (g_engine.initialized) {
        esp_err_t err = synth_amy_musical_all_off();
        if (err != ESP_OK) {
            engine_graph_unlock();
            ESP_LOGE(TAG, "musical all off failed: %s", esp_err_to_name(err));
            return err;
        }
        engine_release_patch_synth();
        engine_reset_synth_bus_fx();
    }

    g_engine.sound = sound;

    if (g_engine.initialized && runtime->backend == AMY_SOUND_BACKEND_PATCH) {
        engine_configure_patch_synth(runtime);
    }

    if (g_engine.initialized) {
        engine_graph_unlock();
    }

    ESP_LOGI(TAG,
             "sound=%s engine=%s backend=%s velocity=%.2f stack_min_free=%u%s%s",
             synth_sound_name(sound),
             synth_sound_engine_name(sound),
             amy_runtime_backend_name(runtime->backend),
             runtime->velocity,
             (unsigned)uxTaskGetStackHighWaterMark(NULL),
             runtime->patch_label != NULL ? " patch=" : "",
             runtime->patch_label != NULL ? runtime->patch_label : "");
    return ESP_OK;
}

esp_err_t synth_amy_drum_hit_at(uint8_t pcm_preset,
                                uint8_t midi_note,
                                uint8_t velocity,
                                float level_gain,
                                uint16_t sample_offset)
{
    if (!g_engine.initialized || SYNTH_AMY_DRUM_OSC_COUNT == 0) {
        return ESP_ERR_INVALID_STATE;
    }
    if (pcm_preset >= pcm_samples || !isfinite(level_gain) || level_gain < 0.0f) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t slot = (uint8_t)(atomic_fetch_add_explicit(&g_engine.drum_next_osc, 1U, memory_order_relaxed) %
                             SYNTH_AMY_DRUM_OSC_COUNT);
    uint16_t osc = (uint16_t)(g_engine.drum_osc_base + slot);

    amy_event event;
    amy_event_build_drum_hit(&event,
                             osc,
                             pcm_preset,
                             midi_note,
                             clamp_float((float)velocity / 127.0f, 0.0f, 1.0f),
                             SYNTH_AMY_DRUM_AMP * level_gain,
                             sample_offset);
    amy_add_event(&event);
    return ESP_OK;
}

esp_err_t synth_amy_install_mic_sample(const int16_t *samples,
                                       uint32_t frames,
                                       float reference_midi_note)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    if (samples == NULL || frames == 0 || !isfinite(reference_midi_note)) {
        return ESP_ERR_INVALID_ARG;
    }

    const uint16_t destination = g_engine.mic_sample_ready
                                     ? (g_engine.mic_sample_preset == 1024U ? 1025U : 1024U)
                                     : 1024U;
    engine_graph_lock();
    int16_t *amy_samples = pcm_load(destination,
                                    frames,
                                    AMY_SAMPLE_RATE,
                                    1,
                                    reference_midi_note,
                                    0,
                                    frames - 1U);
    if (amy_samples == NULL) {
        engine_graph_unlock();
        return ESP_ERR_NO_MEM;
    }
    memcpy(amy_samples, samples, (size_t)frames * sizeof(*samples));
    g_engine.mic_sample_preset = destination;
    g_engine.mic_sample_ready = true;
    engine_graph_unlock();

    ESP_LOGI(TAG,
             "mic sample installed preset=%u frames=%" PRIu32 " reference_note=%.2f",
             (unsigned)destination,
             frames,
             reference_midi_note);
    return ESP_OK;
}

bool synth_amy_mic_sample_ready(void)
{
    return g_engine.mic_sample_ready;
}

esp_err_t synth_amy_set_voice_limit(uint8_t voices)
{
    uint8_t limit = clamp_voice_count(voices);
    if (g_engine.voice_limit == limit) {
        return ESP_OK;
    }

    g_engine.voice_limit = limit;
    if (!g_engine.initialized) {
        return ESP_OK;
    }

    engine_graph_lock();
    esp_err_t err = synth_amy_musical_all_off();
    if (err == ESP_OK && g_engine.patch_loaded) {
        engine_configure_patch_synth(amy_runtime_for_sound(g_engine.sound));
    }
    engine_graph_unlock();

    ESP_LOGI(TAG, "voice limit=%u", (unsigned)g_engine.voice_limit);
    return err;
}

/* Beat hits for the block about to be rendered, at their exact sample. */
static void schedule_block_events(void)
{
    synth_beat_render_block(synth_looper_next_block_frame(), AMY_BLOCK_SIZE, AMY_SAMPLE_RATE);
}

static int16_t *render_audio_block(void)
{
    engine_graph_lock();
    int16_t *block = amy_update();
    engine_graph_unlock();
    return block;
}

static void capture_audio_input(const int16_t *interleaved, uint32_t frames, uint8_t channels)
{
    synth_mic_sample_process_input(interleaved,
                                   frames,
                                   channels,
                                   BOARD_MIC_CHANNEL);
}

esp_err_t synth_amy_init(i2s_chan_handle_t i2s_tx, i2s_chan_handle_t i2s_rx)
{
    if (g_engine.initialized) {
        return ESP_OK;
    }

    amy_config_t config = amy_default_config();
    config.audio = AMY_AUDIO_IS_NONE;
    config.midi = AMY_MIDI_IS_NONE;
    config.features.default_synths = 0;
    config.features.startup_bleep = 0;
    config.features.reverb = 1;
    config.features.chorus = 1;
    config.features.echo = 1;
    config.features.partials = 1;
    config.features.custom = 0;
    config.platform.multicore = 1;
    config.platform.multithread = 0;
    config.max_oscs = AMY_MAX_OSCS;
    config.max_voices = AMY_MUSICAL_VOICE_COUNT * AMY_PATCH_SYNTH_COUNT;
    config.max_synths = AMY_PATCH_SYNTH_COUNT;
    config.max_buses = AMY_BUS_COUNT;
    config.max_memory_patches = 4;
    config.max_sequencer_tags = 8;
    config.amy_external_coef_hook = engine_external_coef;
    config.amy_external_bus_postprocess_hook = amy_bus_postprocess;
    config.ram_caps_sample = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    g_engine.drum_osc_base = (uint16_t)(config.max_oscs - SYNTH_AMY_DRUM_OSC_COUNT);
    g_engine.drum_next_osc = 0;
    amy_start(config);
    reserve_drum_oscillators();
    synth_amy_perf_reset();
    ESP_RETURN_ON_ERROR(synth_looper_init(AMY_SAMPLE_RATE),
                        TAG,
                        "looper init failed");
    ESP_RETURN_ON_ERROR(synth_mic_sample_init(AMY_SAMPLE_RATE, SYNTH_MIC_SAMPLE_MAX_SECONDS),
                        TAG,
                        "mic sampler init failed");
    g_engine.graph_lock = xSemaphoreCreateMutex();
    if (g_engine.graph_lock == NULL) {
        return ESP_ERR_NO_MEM;
    }

    const synth_amy_audio_config_t audio_config = {
        .i2s_tx = i2s_tx,
        .i2s_rx = i2s_rx,
        .before_render = schedule_block_events,
        .render = render_audio_block,
        .record_source = synth_bus_block,
        .active_osc_count = engine_active_osc_count,
        .allocated_patch_osc_count = engine_allocated_patch_osc_count,
        .input = capture_audio_input,
        .capture_mutes_output = synth_mic_sample_is_recording,
    };
    ESP_RETURN_ON_ERROR(synth_amy_audio_start(&audio_config), TAG, "audio task start failed");

    g_engine.initialized = true;
    ESP_LOGI(TAG,
             "AMY synth started: %d Hz, %d channels, block=%d (%u us), max_oscs=%u synth_voices=%u drum_oscs=%u",
             AMY_SAMPLE_RATE,
             AMY_NCHANS,
             AMY_BLOCK_SIZE,
             synth_amy_audio_block_us(),
             (unsigned)config.max_oscs,
             (unsigned)config.max_voices,
             (unsigned)SYNTH_AMY_DRUM_OSC_COUNT);
    return ESP_OK;
}

esp_err_t synth_amy_reset_exclusive(void)
{
    if (!g_engine.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    engine_graph_lock();
    amy_deltas_reset();
    amy_reset_oscs();
    reserve_drum_oscillators();

    memset(g_engine.voices, 0, sizeof(g_engine.voices));
    g_engine.voice_age = 0;
    g_engine.voice_limit = AMY_MUSICAL_VOICE_COUNT;
    g_engine.envelope_override_enabled = false;
    g_engine.portamento_ms = 0;
    g_engine.sound = SYNTH_SOUND_SAW;
    g_engine.patch_loaded = false;
    g_engine.patch_pair_loaded = false;
    g_engine.patch_number = 0;
    g_engine.patch_voice_count = 0;
    g_engine.patch_oscs_per_voice = 0;
    g_engine.patch_level_gain = 1.0f;
    g_engine.drum_next_osc = 0;
    g_engine.filter_enabled = true;
    g_engine.filter_cutoff_hz = FILTER_CUTOFF_MAX_HZ;
    g_engine.lfo_enabled = false;
    g_engine.lfo_pitch_octaves = 0.0f;
    g_engine.tremolo_enabled = false;
    g_engine.tremolo_amp_offset = 0.0f;
    g_engine.chorus_enabled = false;
    g_engine.stereo_enabled = true;
    engine_graph_unlock();
    return ESP_OK;
}
