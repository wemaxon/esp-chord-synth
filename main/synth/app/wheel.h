#ifndef SYNTH_APP_WHEEL_H
#define SYNTH_APP_WHEEL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The wheel is a relative encoder: each detent moves the target by a step. */
#define SYNTH_APP_WHEEL_DEFAULT_VOLUME_PERCENT 80
#define SYNTH_APP_WHEEL_STEP_PERCENT 2

typedef enum {
    SYNTH_APP_WHEEL_TARGET_NONE = 0,
    SYNTH_APP_WHEEL_TARGET_VOLUME,
    SYNTH_APP_WHEEL_TARGET_ATTACK,
    SYNTH_APP_WHEEL_TARGET_RELEASE,
    SYNTH_APP_WHEEL_TARGET_FILTER,
    SYNTH_APP_WHEEL_TARGET_MIC_GAIN,
    SYNTH_APP_WHEEL_TARGET_LOOPER_TRACK,
} synth_app_wheel_target_t;

#define SYNTH_APP_WHEEL_INITIALIZER \
    { \
        .volume_percent = SYNTH_APP_WHEEL_DEFAULT_VOLUME_PERCENT, \
    }

typedef struct {
    uint8_t volume_percent;
    bool position_valid;
    int32_t position;
} synth_app_wheel_t;

/* Detents since the previous call; the first call only takes the reference. */
int32_t synth_app_wheel_delta(synth_app_wheel_t *wheel, int32_t position);
uint8_t synth_app_wheel_adjust_percent(uint8_t current_percent,
                                       int32_t delta_detents,
                                       uint8_t step_percent);

#ifdef __cplusplus
}
#endif

#endif
