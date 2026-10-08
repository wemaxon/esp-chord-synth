#include "test_check.h"
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "domain/input.h"

int32_t host_vector_debounce_bounce_and_hold(void)
{
    input_debounce_t state = {0};
    if (input_debounce_sample(&state, true, 100, 20) != INPUT_DEBOUNCE_SAMPLED ||
        input_debounce_sample(&state, false, 105, 20) != INPUT_DEBOUNCE_SAMPLED ||
        input_debounce_sample(&state, true, 110, 20) != INPUT_DEBOUNCE_SAMPLED ||
        input_debounce_sample(&state, true, 129, 20) != INPUT_DEBOUNCE_UNCHANGED ||
        input_debounce_sample(&state, true, 130, 20) != INPUT_DEBOUNCE_READY ||
        state.stable_pressed) {
        return 0;
    }
    state.stable_pressed = true; /* Production publishes this under its lock. */
    return input_debounce_sample(&state, true, 900, 20) == INPUT_DEBOUNCE_UNCHANGED;
}

int32_t host_vector_debounce_release_wrap(void)
{
    input_debounce_t state = {.stable_pressed = true, .sampled_pressed = true};
    return input_debounce_sample(&state, false, UINT32_MAX - 9U, 20) == INPUT_DEBOUNCE_SAMPLED &&
           input_debounce_sample(&state, false, 9, 20) == INPUT_DEBOUNCE_UNCHANGED &&
           input_debounce_sample(&state, false, 10, 20) == INPUT_DEBOUNCE_READY;
}

static control_joystick_direction_t classify(float x, float y)
{
    return input_joystick_direction(CONTROL_JOYSTICK_CENTER, x, y);
}

static void fill_overflowing_queue(input_event_queue_t *queue)
{
    input_event_queue_push(queue, CONTROL_CHORD_1, true);
    input_event_queue_push(queue, CONTROL_CHORD_2, true);
    input_event_queue_push(queue, CONTROL_CHORD_3, true);
    input_event_queue_push(queue, CONTROL_CHORD_4, true);
    input_event_queue_push(queue, CONTROL_CHORD_5, true);
    input_event_queue_push(queue, CONTROL_CHORD_6, true);
    input_event_queue_push(queue, CONTROL_CHORD_7, true);
    input_event_queue_push(queue, CONTROL_JOYSTICK_CLICK, true);
    input_event_queue_push(queue, CONTROL_KEY_MENU, true);
    input_event_queue_push(queue, CONTROL_MODE_MENU, true);
    input_event_queue_push(queue, CONTROL_SOUND_MENU, true);
    input_event_queue_push(queue, CONTROL_CHORD_1, true);
    input_event_queue_push(queue, CONTROL_CHORD_2, true);
    input_event_queue_push(queue, CONTROL_CHORD_3, true);
    input_event_queue_push(queue, CONTROL_CHORD_4, true);
    input_event_queue_push(queue, CONTROL_CHORD_5, true);
    input_event_queue_push(queue, CONTROL_CHORD_6, true);
}

int32_t host_vector_direction_center(void)
{
    return classify(0.4f, -0.4f);
}

int32_t host_vector_direction_up(void)
{
    return classify(0.1f, 0.9f);
}

int32_t host_vector_direction_down_left(void)
{
    return classify(-0.6f, -0.8f);
}

int32_t host_vector_direction_right_boundary(void)
{
    return classify(0.75f, 0.2f);
}

/* Center is a circle: equal travel activates every direction. */
int32_t host_vector_direction_diagonal_same_travel(void)
{
    /* r = 0.73 both ways; the old square zone left the diagonal at CENTER. */
    return classify(0.73f, 0.0f) == CONTROL_JOYSTICK_RIGHT &&
           classify(0.52f, 0.52f) == CONTROL_JOYSTICK_UP_RIGHT &&
           classify(-0.52f, -0.52f) == CONTROL_JOYSTICK_DOWN_LEFT &&
           classify(0.0f, -0.73f) == CONTROL_JOYSTICK_DOWN &&
           classify(0.6f, 0.0f) == CONTROL_JOYSTICK_CENTER &&
           classify(0.43f, 0.43f) == CONTROL_JOYSTICK_CENTER;
}

/* Eight equal 45-degree sectors centred on the directions. */
int32_t host_vector_direction_sectors(void)
{
    static const struct { float degrees; control_joystick_direction_t expected; } cases[] = {
        {0.0f, CONTROL_JOYSTICK_RIGHT}, {22.0f, CONTROL_JOYSTICK_RIGHT},
        {23.0f, CONTROL_JOYSTICK_UP_RIGHT}, {67.0f, CONTROL_JOYSTICK_UP_RIGHT},
        {68.0f, CONTROL_JOYSTICK_UP}, {112.0f, CONTROL_JOYSTICK_UP},
        {113.0f, CONTROL_JOYSTICK_UP_LEFT}, {180.0f, CONTROL_JOYSTICK_LEFT},
        {225.0f, CONTROL_JOYSTICK_DOWN_LEFT}, {270.0f, CONTROL_JOYSTICK_DOWN},
        {315.0f, CONTROL_JOYSTICK_DOWN_RIGHT}, {338.0f, CONTROL_JOYSTICK_RIGHT},
        {-23.0f, CONTROL_JOYSTICK_DOWN_RIGHT},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        float radians = cases[i].degrees * 3.14159265f / 180.0f;
        if (classify(0.9f * cosf(radians), 0.9f * sinf(radians)) !=
            cases[i].expected) {
            return 0;
        }
    }
    return 1;
}

/* Hysteresis: a held direction survives small wobble at ring and sector edges. */
int32_t host_vector_direction_hysteresis(void)
{
    float r = 0.9f;
    float a70 = 70.0f * 3.14159265f / 180.0f;
    float a80 = 80.0f * 3.14159265f / 180.0f;
    return /* 70 degrees: UP from rest, but a held UP_RIGHT is kept */
           input_joystick_direction(CONTROL_JOYSTICK_CENTER, r * cosf(a70), r * sinf(a70)) ==
               CONTROL_JOYSTICK_UP &&
           input_joystick_direction(CONTROL_JOYSTICK_UP_RIGHT, r * cosf(a70), r * sinf(a70)) ==
               CONTROL_JOYSTICK_UP_RIGHT &&
           /* beyond the hysteresis band the new sector wins */
           input_joystick_direction(CONTROL_JOYSTICK_UP_RIGHT, r * cosf(a80), r * sinf(a80)) ==
               CONTROL_JOYSTICK_UP &&
           /* ring: 0.6 does not engage from rest but holds an active direction */
           input_joystick_direction(CONTROL_JOYSTICK_CENTER, 0.6f, 0.0f) == CONTROL_JOYSTICK_CENTER &&
           input_joystick_direction(CONTROL_JOYSTICK_RIGHT, 0.6f, 0.0f) == CONTROL_JOYSTICK_RIGHT &&
           input_joystick_direction(CONTROL_JOYSTICK_RIGHT, 0.5f, 0.0f) == CONTROL_JOYSTICK_CENTER &&
           /* an inner-ring sector change from an active direction is allowed */
           input_joystick_direction(CONTROL_JOYSTICK_RIGHT, 0.0f, 0.6f) == CONTROL_JOYSTICK_UP &&
           input_joystick_direction(CONTROL_JOYSTICK_RIGHT, NAN, 0.9f) == CONTROL_JOYSTICK_CENTER;
}

int32_t host_vector_queue_overwritten(void)
{
    input_event_queue_t queue;
    input_event_queue_reset(&queue);
    fill_overflowing_queue(&queue);
    return queue.overwritten;
}

int32_t host_vector_queue_first_retained(void)
{
    input_event_queue_t queue;
    control_event_t event = {0};
    input_event_queue_reset(&queue);
    fill_overflowing_queue(&queue);
    input_event_queue_pop(&queue, &event);
    return event.sw;
}

int32_t host_vector_queue_empty_result(void)
{
    input_event_queue_t queue;
    control_event_t event = {0};
    input_event_queue_reset(&queue);
    return input_event_queue_pop(&queue, &event) ? 1 : 0;
}

int32_t host_vector_axis_center(void)
{
    return (int32_t)(input_axis_normalize(500, 0, 500, 1000, false) * 1000.0f);
}

int32_t host_vector_axis_positive(void)
{
    return (int32_t)(input_axis_normalize(800, 0, 500, 1000, false) * 1000.0f);
}

int32_t host_vector_axis_negative(void)
{
    return (int32_t)(input_axis_normalize(200, 0, 500, 1000, false) * 1000.0f);
}

int32_t host_vector_axis_inverted_clamped(void)
{
    return (int32_t)(input_axis_normalize(1200, 0, 500, 1000, true) * 1000.0f);
}

int32_t host_vector_axis_asymmetric_spans(void)
{
    /* Each side scales by its own half span. */
    return (int32_t)(input_axis_normalize(100, 0, 200, 1000, false) * 1000.0f) * 10000 +
           (int32_t)(input_axis_normalize(600, 0, 200, 1000, false) * 1000.0f);
}

/* Circular dead band: zero inside, rescaled outside, direction preserved. */
int32_t host_vector_radial_deadzone(void)
{
    float x = 0.07f, y = -0.07f;
    input_radial_deadzone(&x, &y, 0.1f);
    if (x != 0.0f || y != 0.0f) return 0;
    /* r = 0.5 -> (0.5 - 0.1) / 0.9 = 0.444, same 3:4 direction */
    x = 0.3f; y = 0.4f;
    input_radial_deadzone(&x, &y, 0.1f);
    if (fabsf(x - 0.2667f) > 0.001f || fabsf(y - 0.3556f) > 0.001f) return 0;
    /* full travel stays full travel */
    x = -0.6f; y = 0.8f;
    input_radial_deadzone(&x, &y, 0.1f);
    if (fabsf(x + 0.6f) > 0.001f || fabsf(y - 0.8f) > 0.001f) return 0;
    /* a diagonal just outside the band is not snapped to an axis */
    x = 0.08f; y = 0.08f;
    input_radial_deadzone(&x, &y, 0.1f);
    return x > 0.0f && fabsf(x - y) < 1e-6f;
}

int32_t host_vector_detents_partial(void)
{
    input_detents_t detents = {0};
    input_detents_advance(&detents, 1, 4);
    input_detents_advance(&detents, 1, 4);
    return input_detents_advance(&detents, 1, 4);
}

int32_t host_vector_detents_complete(void)
{
    input_detents_t detents = {0};
    input_detents_advance(&detents, 3, 4);
    return input_detents_advance(&detents, 1, 4);
}

int32_t host_vector_detents_reverse_partial(void)
{
    input_detents_t detents = {0};
    input_detents_advance(&detents, 4, 4);
    return input_detents_advance(&detents, -1, 4);
}

int32_t host_vector_detents_complete_reverse(void)
{
    input_detents_t detents = {0};
    input_detents_advance(&detents, 4, 4);
    input_detents_advance(&detents, -1, 4);
    return input_detents_advance(&detents, -3, 4);
}

int32_t host_vector_names(void)
{
    return control_switch_name(CONTROL_KEY_MENU)[0] == 'K' &&
           control_switch_name(CONTROL_CHORD_7)[0] == '7' &&
           control_joystick_direction_name(CONTROL_JOYSTICK_DOWN_LEFT)[5] == 'L';
}

int32_t host_vector_chord_slots(void)
{
    uint8_t slot = 99;
    return control_switch_chord_slot(CONTROL_CHORD_1, &slot) && slot == 0 &&
           control_switch_chord_slot(CONTROL_CHORD_7, &slot) && slot == 6 &&
           !control_switch_chord_slot(CONTROL_JOYSTICK_CLICK, &slot);
}

int main(void)
{
    CHECK_VECTOR(host_vector_debounce_bounce_and_hold, 1);
    CHECK_VECTOR(host_vector_debounce_release_wrap, 1);
    CHECK_VECTOR(host_vector_direction_center, 0);
    CHECK_VECTOR(host_vector_direction_up, 1);
    CHECK_VECTOR(host_vector_direction_down_left, 6);
    CHECK_VECTOR(host_vector_direction_right_boundary, 3);
    CHECK_VECTOR(host_vector_direction_diagonal_same_travel, 1);
    CHECK_VECTOR(host_vector_direction_sectors, 1);
    CHECK_VECTOR(host_vector_direction_hysteresis, 1);
    CHECK_VECTOR(host_vector_queue_overwritten, 2);
    CHECK_VECTOR(host_vector_queue_first_retained, 2);
    CHECK_VECTOR(host_vector_queue_empty_result, 0);
    CHECK_VECTOR(host_vector_axis_center, 0);
    CHECK_VECTOR(host_vector_axis_positive, 600);
    CHECK_VECTOR(host_vector_axis_negative, -600);
    CHECK_VECTOR(host_vector_axis_inverted_clamped, -1000);
    CHECK_VECTOR(host_vector_axis_asymmetric_spans, -500 * 10000 + 500);
    CHECK_VECTOR(host_vector_radial_deadzone, 1);
    CHECK_VECTOR(host_vector_detents_partial, 0);
    CHECK_VECTOR(host_vector_detents_complete, 1);
    CHECK_VECTOR(host_vector_detents_reverse_partial, 1);
    CHECK_VECTOR(host_vector_detents_complete_reverse, 0);
    CHECK_VECTOR(host_vector_names, 1);
    CHECK_VECTOR(host_vector_chord_slots, 1);
    return 0;
}
