#ifndef DOMAIN_WHEEL_H
#define DOMAIN_WHEEL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The wheel is a relative encoder: each detent moves the target by a step. */
#define SYNTH_WHEEL_DEFAULT_VOLUME_PERCENT 80
#define SYNTH_WHEEL_STEP_PERCENT 2

typedef enum {
    SYNTH_WHEEL_TARGET_NONE = 0,
    SYNTH_WHEEL_TARGET_VOLUME,
    SYNTH_WHEEL_TARGET_ATTACK,
    SYNTH_WHEEL_TARGET_RELEASE,
    SYNTH_WHEEL_TARGET_FILTER,
    SYNTH_WHEEL_TARGET_MIC_GAIN,
    SYNTH_WHEEL_TARGET_LOOPER_TRACK,
} synth_wheel_target_t;

#define SYNTH_WHEEL_INITIALIZER \
    { \
        .volume_percent = SYNTH_WHEEL_DEFAULT_VOLUME_PERCENT, \
    }

typedef struct {
    uint8_t volume_percent;
    bool position_valid;
    int32_t position;
} synth_wheel_t;

/* Detents since the previous call; the first call only takes the reference. */
int32_t synth_wheel_delta(synth_wheel_t *wheel, int32_t position);
uint8_t synth_wheel_adjust_percent(uint8_t current_percent,
                                   int32_t delta_detents,
                                   uint8_t step_percent);

#ifdef __cplusplus
}
#endif

#endif
