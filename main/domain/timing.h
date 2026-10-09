#ifndef DOMAIN_TIMING_H
#define DOMAIN_TIMING_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* True once now_ms has reached deadline_ms; correct across the 32-bit
 * millisecond wrap as long as the two are within 24 days. */
static inline bool synth_time_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return (int32_t)(now_ms - deadline_ms) >= 0;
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
