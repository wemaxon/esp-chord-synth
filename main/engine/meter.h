#ifndef ENGINE_METER_H
#define ENGINE_METER_H

#include <stdbool.h>
#include <stdint.h>

#include "engine/engine.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*synth_audio_meter_boundary_hook_t)(void *context);

typedef struct {
    uint32_t session_id;
    synth_amy_audio_stage_t stage; /* SYNTH_AMY_AUDIO_DRY or _OUTPUT */
    uint32_t target_frames;
    uint32_t stop_after_frames;
    synth_audio_meter_boundary_hook_t on_start;
    synth_audio_meter_boundary_hook_t on_stop;
    void *hook_context;
} synth_audio_meter_request_t;

/*
 * Linear measurements are published so the audio task never evaluates
 * logarithms.  Diagnostic/reporting code converts them to dBFS and LUFS.
 */
typedef struct {
    uint32_t session_id;
    synth_amy_audio_stage_t stage;
    uint32_t sample_rate_hz;
    uint64_t measured_frames;
    uint32_t target_frames;
    uint64_t clipped_samples;
    float sample_peak;
    float mean_square;
    float k_weighted_mean_square;
    float max_momentary_k_mean_square;
    float k_weighted_exposure;
    uint32_t process_time_max_us;
    uint32_t process_deadline_misses;
    bool active;
    bool complete;
} synth_audio_meter_result_t;

esp_err_t synth_audio_meter_init(uint32_t sample_rate_hz, uint32_t audio_block_frames);
esp_err_t synth_audio_meter_start(const synth_audio_meter_request_t *request);
void synth_audio_meter_read(synth_audio_meter_result_t *result);

/* The audio tap (synth_amy_audio_set_tap): activates requests and invokes
 * the fixture hooks exactly at a block boundary, and measures the requested
 * stage. Bounded, allocation-free and lock-free. */
void synth_audio_meter_tap(synth_amy_audio_stage_t stage, const synth_amy_audio_tap_block_t *block);

#ifdef __cplusplus
}
#endif

#endif
