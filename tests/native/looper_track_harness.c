#include "test_check.h"
#include <stdint.h>

#include "domain/looper_track.h"

/* Recording advances the grid only; audio is written by the looper take. */
int32_t host_vector_looper_grid_only(void)
{
    int16_t samples[4] = {9, 9, 9, 9};
    synth_looper_track_t track = {
        .samples = samples,
        .volume_percent = 100,
    };
    synth_looper_track_start_recording(&track, 4);
    synth_looper_track_advance_recording(&track, 4);
    synth_looper_track_advance_recording(&track, 4);
    return track.record_position == 2 && samples[0] == 9 && samples[1] == 9;
}

int32_t host_vector_looper_exact_wrap(void)
{
    int16_t samples[] = {1, 2, 3, 4};
    synth_looper_track_t track = {
        .samples = samples,
        .state = SYNTH_LOOPER_TRACK_LOOPING,
        .length_frames = 4,
        .volume_percent = 100,
    };
    int32_t result = 0;
    for (uint8_t i = 0; i < 8; ++i) {
        int32_t mixed = 0;
        synth_looper_track_mix_playback(&track, true, &mixed);
        result = (result * 10) + mixed;
    }
    return result;
}

int32_t host_vector_looper_muted_advances(void)
{
    int16_t samples[] = {1, 2, 3, 4};
    synth_looper_track_t track = {
        .samples = samples,
        .state = SYNTH_LOOPER_TRACK_LOOPING,
        .length_frames = 4,
        .volume_percent = 100,
    };
    int32_t mixed = 0;
    synth_looper_track_mix_playback(&track, false, &mixed);
    synth_looper_track_mix_playback(&track, false, &mixed);
    synth_looper_track_mix_playback(&track, false, &mixed);
    return (int32_t)track.play_position;
}

int32_t host_vector_looper_target_completion(void)
{
    int16_t samples[8] = {0};
    synth_looper_track_t track = {
        .samples = samples,
        .volume_percent = 100,
    };
    synth_looper_track_start_recording(&track, 4);
    int32_t completed_at = 0;
    for (int32_t position = 1; position <= 8; ++position) {
        if (synth_looper_track_advance_recording(&track, 8)) {
            completed_at = position;
            break;
        }
    }
    return completed_at;
}

int32_t host_vector_encode_positive(void)
{
    return synth_looper_dsp_encode_sample(40000);
}

int32_t host_vector_encode_negative(void)
{
    return synth_looper_dsp_encode_sample(-40000);
}

int32_t host_vector_gain_q8(void)
{
    return synth_looper_dsp_apply_gain_q8(1000, 192);
}

int32_t host_vector_percent_gain(void)
{
    return synth_looper_dsp_apply_percent_gain(1000, 85);
}

int32_t host_vector_bus_gain_six(void)
{
    return synth_looper_dsp_bus_gain_q8(6);
}

int32_t host_vector_bus_gain_one(void)
{
    return synth_looper_dsp_bus_gain_q8(1);
}

int32_t host_vector_bus_gain_clamped(void)
{
    return synth_looper_dsp_bus_gain_q8(99);
}

int32_t host_vector_limit_threshold(void)
{
    return synth_looper_dsp_encode_sample(24576);
}

int32_t host_vector_limit_positive(void)
{
    return synth_looper_dsp_encode_sample(40000);
}

int32_t host_vector_limit_negative(void)
{
    return synth_looper_dsp_encode_sample(-40000);
}

int main(void)
{
    CHECK_VECTOR(host_vector_looper_grid_only, 1);
    CHECK_VECTOR(host_vector_looper_exact_wrap, 12341234);
    CHECK_VECTOR(host_vector_looper_muted_advances, 3);
    CHECK_VECTOR(host_vector_looper_target_completion, 4);
    CHECK_VECTOR(host_vector_encode_positive, 32767);
    CHECK_VECTOR(host_vector_encode_negative, -32768);
    CHECK_VECTOR(host_vector_gain_q8, 750);
    CHECK_VECTOR(host_vector_percent_gain, 850);
    CHECK_VECTOR(host_vector_bus_gain_one, 256);
    CHECK_VECTOR(host_vector_bus_gain_six, 110);
    CHECK_VECTOR(host_vector_bus_gain_clamped, 110);
    CHECK_VECTOR(host_vector_limit_threshold, 24576);
    CHECK_VECTOR(host_vector_limit_positive, 32767);
    CHECK_VECTOR(host_vector_limit_negative, -32768);
    return 0;
}
