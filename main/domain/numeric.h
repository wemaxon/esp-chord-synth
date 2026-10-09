#ifndef DOMAIN_NUMERIC_H
#define DOMAIN_NUMERIC_H

#include <stdint.h>

/* Small arithmetic helpers shared by every layer. */

static inline float clamp_float(float value, float min_value, float max_value)
{
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

static inline uint32_t clamp_u32(uint32_t value, uint32_t min_value, uint32_t max_value)
{
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

static inline int clamp_int(int value, int min_value, int max_value)
{
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

/* value + steps wrapped into 0..count-1; steps may be negative. */
static inline int wrap_index(int value, int steps, int count)
{
    int result = (value % count + steps) % count;
    return result < 0 ? result + count : result;
}

#endif
