#ifndef ENGINE_INTERNAL_H
#define ENGINE_INTERNAL_H

/* Shared by engine files only. */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "amy.h"
#include "domain/envelope.h"
#include "domain/numeric.h"
#include "domain/sound.h"
#include "engine/events.h"
#include "engine/programs.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const float RAW_STEREO_PAIR_DETUNE_SEMITONES = 0.07f;
static const float FILTER_CUTOFF_MIN_HZ = 20.0f;
static const float FILTER_CUTOFF_MAX_HZ = 20000.0f;
/* Beat hits rotate through these. sample_offset only applies to a fresh start,
 * so an oscillator must have finished its last hit before it comes round again
 * (16 covers ~5 busy sixteenth steps of hats + kick + snare). */
static const uint8_t SYNTH_AMY_DRUM_OSC_COUNT = 16;

typedef struct {
    bool active;
    bool pair_active;
    amy_sound_backend_t backend;
    uint8_t slot;
    uint8_t note;
    uint32_t age;
} amy_voice_t;

typedef struct {
    SemaphoreHandle_t graph_lock;
    bool initialized;
    amy_voice_t voices[AMY_MUSICAL_VOICE_COUNT];
    uint32_t voice_age;
    uint8_t voice_limit;
    synth_envelope_t envelope;
    bool envelope_override_enabled;
    uint16_t portamento_ms;
    synth_sound_t sound;
    bool patch_loaded;
    bool patch_pair_loaded;
    uint16_t drum_osc_base;
    /* Drum hits come from the audio task (beat) and the app task (pads). */
    _Atomic uint8_t drum_next_osc;
    uint16_t patch_number;
    uint8_t patch_voice_count;
    uint8_t patch_oscs_per_voice;
    float patch_level_gain;
    bool filter_enabled;
    float filter_cutoff_hz;
    bool lfo_enabled;
    volatile float lfo_pitch_octaves;
    bool tremolo_enabled;
    bool chorus_enabled;
    volatile float tremolo_amp_offset;
    bool stereo_enabled;
    bool mic_sample_ready;
    uint16_t mic_sample_preset;
} engine_state_t;

extern engine_state_t g_engine;

/* engine.c */
/* Starts sample_offset frames into the next rendered block (audio task). */
esp_err_t synth_amy_drum_hit_at(uint8_t pcm_preset,
                                uint8_t midi_note,
                                uint8_t velocity,
                                float level_gain,
                                uint16_t sample_offset);
void engine_graph_lock(void);
void engine_graph_unlock(void);

/* voices.c */
float engine_main_pan_for_voice(uint8_t voice);
float engine_pair_pan_for_voice(uint8_t voice);
uint16_t engine_active_osc_count(void);
uint16_t engine_allocated_patch_osc_count(void);
/* The synth bus of the block just rendered (int16, interleaved), without
 * the drum bus: what the looper records. */
const int16_t *engine_synth_bus_block(void);
void engine_note_on_patch_synth(uint8_t synth_id,
                                float midi_note,
                                const amy_sound_runtime_t *runtime);
bool engine_note_on_patch(uint8_t midi_note, const amy_sound_runtime_t *runtime);
void engine_apply_raw_filter(uint8_t voice);
void engine_apply_raw_lfo(uint8_t voice);
void engine_apply_raw_envelope(uint8_t voice);
void engine_apply_raw_portamento(uint8_t voice);
void engine_apply_raw_tremolo(uint8_t voice);
void engine_apply_raw_stereo_state(uint8_t voice, const amy_sound_runtime_t *runtime);

/* patches.c */
void engine_apply_patch_pan(void);
bool engine_patch_filter_override_active(void);
void engine_apply_patch_filter(void);
void engine_apply_patch_lfo(void);
void engine_apply_patch_tremolo(void);
void engine_apply_patch_envelope(void);
void engine_apply_patch_portamento(void);
void engine_apply_patch_runtime_controls(bool force_filter);
void engine_configure_patch_synth_instance(uint8_t synth_id,
                                           const amy_sound_runtime_t *runtime,
                                           float level_gain);
void engine_configure_patch_synth(const amy_sound_runtime_t *runtime);
void engine_reload_patch_synth_preserving_notes(void);
void engine_release_patch_synth_instance(uint8_t synth_id);
void engine_release_patch_synth(void);

/* fx.c */
float engine_external_coef(uint16_t channel);
void engine_send_chorus(bool enabled);
void engine_reset_synth_bus_fx(void);

/* Engine lifecycle and audio-task entry points of the mic, looper and beat
 * services (their app-facing API is in their own headers). */
esp_err_t synth_mic_sample_init(uint32_t sample_rate_hz, uint32_t max_seconds);
void synth_mic_sample_process_input(const int16_t *interleaved,
                                    uint32_t frames,
                                    uint8_t channels,
                                    uint8_t input_channel);
esp_err_t synth_looper_init(uint32_t sample_rate_hz);
/* Audio task: applies queued commands, then mixes and records one block. */
void synth_looper_process_audio(int16_t *block, const int16_t *record_block, uint32_t frames, uint8_t channels);
/* Audio task: the frame index of the next block to be processed. */
uint64_t synth_looper_next_block_frame(void);
void synth_looper_record_process_time(uint32_t process_us, uint32_t audio_block_budget_us);
/* Audio task, right before rendering the block starting at block_start_frame:
 * sends that block's drum hits with their sample offsets. */
void synth_beat_render_block(uint64_t block_start_frame, uint32_t frames, uint32_t sample_rate);

#endif
