#include "test_check.h"
#include <stdint.h>

#include "synth/app/wheel.h"
#include "synth/app/settings.h"

int32_t host_vector_wheel_initial_no_delta(void)
{
    synth_app_wheel_t wheel = SYNTH_APP_WHEEL_INITIALIZER;
    return synth_app_wheel_delta(&wheel, 12);
}

int32_t host_vector_wheel_accumulates(void)
{
    synth_app_wheel_t wheel = SYNTH_APP_WHEEL_INITIALIZER;
    synth_app_wheel_delta(&wheel, 10);
    return synth_app_wheel_delta(&wheel, 14);
}

int32_t host_vector_wheel_decreases(void)
{
    synth_app_wheel_t wheel = SYNTH_APP_WHEEL_INITIALIZER;
    synth_app_wheel_delta(&wheel, 10);
    return synth_app_wheel_delta(&wheel, 7);
}

int32_t host_vector_wheel_no_motion(void)
{
    synth_app_wheel_t wheel = SYNTH_APP_WHEEL_INITIALIZER;
    synth_app_wheel_delta(&wheel, 25);
    return synth_app_wheel_delta(&wheel, 25);
}

int32_t host_vector_wheel_default_volume(void)
{
    synth_app_wheel_t wheel = SYNTH_APP_WHEEL_INITIALIZER;
    return wheel.volume_percent;
}

int32_t host_vector_wheel_fixed_step(void)
{
    return synth_app_wheel_adjust_percent(40, 3, SYNTH_APP_WHEEL_STEP_PERCENT);
}

int32_t host_vector_wheel_lower_clamp(void)
{
    return synth_app_wheel_adjust_percent(1, -1, SYNTH_APP_WHEEL_STEP_PERCENT);
}

int32_t host_vector_wheel_upper_clamp(void)
{
    return synth_app_wheel_adjust_percent(99, 1, SYNTH_APP_WHEEL_STEP_PERCENT);
}

int32_t host_vector_wheel_attack_round_trip(void)
{
    return synth_app_attack_wheel_percent(synth_app_attack_ms_from_wheel(38));
}

int32_t host_vector_wheel_release_round_trip(void)
{
    return synth_app_release_wheel_percent(synth_app_release_ms_from_wheel(73));
}

int main(void)
{
    CHECK_VECTOR(host_vector_wheel_initial_no_delta, 0);
    CHECK_VECTOR(host_vector_wheel_accumulates, 4);
    CHECK_VECTOR(host_vector_wheel_decreases, -3);
    CHECK_VECTOR(host_vector_wheel_no_motion, 0);
    CHECK_VECTOR(host_vector_wheel_default_volume, 80);
    CHECK_VECTOR(host_vector_wheel_fixed_step, 46);
    CHECK_VECTOR(host_vector_wheel_lower_clamp, 0);
    CHECK_VECTOR(host_vector_wheel_upper_clamp, 100);
    CHECK_VECTOR(host_vector_wheel_attack_round_trip, 38);
    CHECK_VECTOR(host_vector_wheel_release_round_trip, 73);
    return 0;
}
