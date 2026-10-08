#include "synth/app/wheel.h"

#include <limits.h>

int32_t synth_app_wheel_delta(synth_app_wheel_t *wheel, int32_t position)
{
    if (!wheel->position_valid) {
        wheel->position = position;
        wheel->position_valid = true;
        return 0;
    }

    int64_t delta = (int64_t)position - wheel->position;
    wheel->position = position;
    if (delta > INT32_MAX) {
        delta = INT32_MAX;
    } else if (delta < INT32_MIN) {
        delta = INT32_MIN;
    }
    return (int32_t)delta;
}

uint8_t synth_app_wheel_adjust_percent(uint8_t current_percent,
                                       int32_t delta_detents,
                                       uint8_t step_percent)
{
    int64_t adjusted = current_percent > 100U ? 100 : current_percent;
    adjusted += (int64_t)delta_detents * step_percent;
    if (adjusted < 0) {
        return 0;
    }
    if (adjusted > 100) {
        return 100;
    }
    return (uint8_t)adjusted;
}
