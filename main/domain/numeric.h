#ifndef DOMAIN_NUMERIC_H
#define DOMAIN_NUMERIC_H

#include <math.h>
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

/* Audio samples to int16 with saturation; floats round to nearest (ties
 * away from zero). */
static inline int16_t saturate_i16(int32_t value)
{
    return (int16_t)clamp_int(value, INT16_MIN, INT16_MAX);
}

static inline int16_t round_saturate_i16(float value)
{
    float rounded = value + (value < 0.0f ? -0.5f : 0.5f);
    return (int16_t)clamp_float(rounded, (float)INT16_MIN, (float)INT16_MAX);
}

/* Amplitude ratio and decibels. */
static inline float gain_to_db(float gain)
{
    return 20.0f * log10f(gain);
}

static inline float db_to_gain(float db)
{
    return powf(10.0f, db / 20.0f);
}

/* value + steps wrapped into 0..count-1; steps may be negative. */
static inline int wrap_index(int value, int steps, int count)
{
    int result = (value % count + steps) % count;
    return result < 0 ? result + count : result;
}

#endif
