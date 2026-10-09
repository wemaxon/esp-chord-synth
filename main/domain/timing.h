#ifndef DOMAIN_TIMING_H
#define DOMAIN_TIMING_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The audio-frame clock shared by loops and the live beat. frame is at most
 * one audio block old. With a recorded loop, its position-0 frame anchors
 * the beat so both stay on one grid. */
typedef struct {
    uint32_t sample_rate;
    uint64_t frame;
    bool has_loop_anchor;
    uint64_t loop_anchor_frame;
    uint32_t loop_length_frames;
} synth_audio_clock_t;

/* True once now_ms has reached deadline_ms; correct across the 32-bit
 * millisecond wrap as long as the two are within 24 days. */
static inline bool synth_time_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
}

/* Milliseconds and audio frames, through 64 bits; frames_to_ms saturates. */
static inline uint32_t synth_ms_to_frames(uint32_t sample_rate_hz, uint32_t ms)
{
    return (uint32_t)(((uint64_t)ms * sample_rate_hz) / 1000U);
}

static inline uint32_t synth_frames_to_ms(uint32_t sample_rate_hz, uint64_t frames)
{
    uint64_t ms = (frames * 1000U) / sample_rate_hz;
    return ms > UINT32_MAX ? UINT32_MAX : (uint32_t)ms;
}

/* Exact rational tempo grid: no rounding accumulates over steps or bars. */

uint64_t synth_transport_step_offset(uint32_t units_per_second,
                                     uint16_t bpm,
                                     uint32_t step_index,
                                     uint8_t steps_per_beat);
uint32_t synth_transport_bar_span(uint32_t units_per_second,
                                  uint16_t bpm,
                                  uint8_t bars);

#ifdef __cplusplus
}
#endif

#endif
