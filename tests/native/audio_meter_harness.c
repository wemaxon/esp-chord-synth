#include "test_check.h"
#include <stdint.h>

#include "engine/meter.h"

/* One audio block through the meter's tap: block begin, then the stages. */
static void feed(const int16_t *samples, synth_amy_audio_stage_t first, synth_amy_audio_stage_t last)
{
    synth_amy_audio_tap_block_t block = {.frames = 256, .channels = 2};
    synth_audio_meter_tap(SYNTH_AMY_AUDIO_BLOCK_BEGIN, &block);
    block.samples = samples;
    for (int stage = first; stage <= (int)last; ++stage) {
        synth_audio_meter_tap((synth_amy_audio_stage_t)stage, &block);
    }
}

static void fill_half_scale(int16_t *samples, uint32_t frames)
{
    for (uint32_t frame = 0; frame < frames; ++frame) {
        samples[frame * 2U] = 16384;
        samples[frame * 2U + 1U] = -16384;
    }
}

int32_t host_vector_audio_meter_peak(void)
{
    int16_t samples[512];
    fill_half_scale(samples, 256);
    if (synth_audio_meter_init(44100, 256) != ESP_OK) {
        return -1;
    }
    synth_audio_meter_request_t request = {
        .session_id = 7,
        .stage = SYNTH_AMY_AUDIO_DRY,
        .target_frames = 256,
    };
    synth_audio_meter_start(&request);
    feed(samples, SYNTH_AMY_AUDIO_DRY, SYNTH_AMY_AUDIO_DRY);
    synth_audio_meter_result_t result = {0};
    synth_audio_meter_read(&result);
    return (int32_t)(result.sample_peak * 1000.0f);
}

int32_t host_vector_audio_meter_rms(void)
{
    int16_t samples[512];
    fill_half_scale(samples, 256);
    synth_audio_meter_init(44100, 256);
    synth_audio_meter_request_t request = {
        .session_id = 8,
        .stage = SYNTH_AMY_AUDIO_DRY,
        .target_frames = 256,
    };
    synth_audio_meter_start(&request);
    feed(samples, SYNTH_AMY_AUDIO_DRY, SYNTH_AMY_AUDIO_DRY);
    synth_audio_meter_result_t result = {0};
    synth_audio_meter_read(&result);
    return (int32_t)(result.mean_square * 1000.0f);
}

int32_t host_vector_audio_meter_completion(void)
{
    int16_t samples[512];
    fill_half_scale(samples, 256);
    synth_audio_meter_init(44100, 256);
    synth_audio_meter_request_t request = {
        .session_id = 9,
        .stage = SYNTH_AMY_AUDIO_OUTPUT,
        .target_frames = 256,
    };
    synth_audio_meter_start(&request);
    feed(samples, SYNTH_AMY_AUDIO_DRY, SYNTH_AMY_AUDIO_OUTPUT);
    synth_audio_meter_result_t result = {0};
    synth_audio_meter_read(&result);
    return (int32_t)(result.session_id * 100U + result.complete * 10U +
                     result.measured_frames / 256U);
}

int32_t host_vector_audio_meter_rejects_overlap(void)
{
    synth_audio_meter_init(44100, 256);
    synth_audio_meter_request_t request = {
        .session_id = 1,
        .stage = SYNTH_AMY_AUDIO_DRY,
        .target_frames = 256,
    };
    if (synth_audio_meter_start(&request) != ESP_OK) {
        return -1;
    }
    return synth_audio_meter_start(&request);
}

int main(void)
{
    CHECK_VECTOR(host_vector_audio_meter_peak, 500);
    CHECK_VECTOR(host_vector_audio_meter_rms, 250);
    CHECK_VECTOR(host_vector_audio_meter_completion, 911);
    CHECK_VECTOR(host_vector_audio_meter_rejects_overlap, 259);
    return 0;
}
