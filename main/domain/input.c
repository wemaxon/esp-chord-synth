#include "domain/input.h"

#include <math.h>

static const char *const SWITCH_NAMES[CONTROL_SWITCH_COUNT] = {
    "1", "2", "3", "4", "5", "6", "7", "J", "K", "M", "S",
};

static const char *const DIRECTION_NAMES[] = {
    [CONTROL_JOYSTICK_CENTER] = "CENTER",
    [CONTROL_JOYSTICK_UP] = "UP",
    [CONTROL_JOYSTICK_UP_RIGHT] = "UP_RIGHT",
    [CONTROL_JOYSTICK_RIGHT] = "RIGHT",
    [CONTROL_JOYSTICK_DOWN_RIGHT] = "DOWN_RIGHT",
    [CONTROL_JOYSTICK_DOWN] = "DOWN",
    [CONTROL_JOYSTICK_DOWN_LEFT] = "DOWN_LEFT",
    [CONTROL_JOYSTICK_LEFT] = "LEFT",
    [CONTROL_JOYSTICK_UP_LEFT] = "UP_LEFT",
};

const char *control_switch_name(control_switch_t sw)
{
    return sw < CONTROL_SWITCH_COUNT ? SWITCH_NAMES[sw] : "?";
}

const char *control_joystick_direction_name(control_joystick_direction_t direction)
{
    return direction <= CONTROL_JOYSTICK_UP_LEFT ? DIRECTION_NAMES[direction] : "?";
}

input_debounce_result_t input_debounce_sample(input_debounce_t *state,
                                              bool pressed,
                                              uint32_t now_ms,
                                              uint32_t delay_ms)
{
    if (pressed != state->sampled_pressed) {
        state->sampled_pressed = pressed;
        state->changed_at_ms = now_ms;
        return INPUT_DEBOUNCE_SAMPLED;
    }
    if (pressed != state->stable_pressed && (uint32_t)(now_ms - state->changed_at_ms) >= delay_ms) {
        return INPUT_DEBOUNCE_READY;
    }
    return INPUT_DEBOUNCE_UNCHANGED;
}

/* The eight modifiers sit on a circle around the center, so the center is a
 * circle too and each direction owns an equal 45-degree sector. A direction
 * engages at ENTER radius and holds down to EXIT radius; a held direction also
 * extends its sector by the hysteresis angle so edge wobble cannot flap it. */
static const float DIRECTION_ENTER_RADIUS = 0.70f;
static const float DIRECTION_EXIT_RADIUS = 0.55f;
static const float DIRECTION_SECTOR_HALF_DEG = 22.5f;
static const float DIRECTION_HYSTERESIS_DEG = 8.0f;
static const float RAD_TO_DEG = 57.2957795f;

/* Counter-clockwise from +x (right); up is +y. */
static const control_joystick_direction_t SECTOR_DIRECTIONS[8] = {
    CONTROL_JOYSTICK_RIGHT, CONTROL_JOYSTICK_UP_RIGHT, CONTROL_JOYSTICK_UP, CONTROL_JOYSTICK_UP_LEFT,
    CONTROL_JOYSTICK_LEFT, CONTROL_JOYSTICK_DOWN_LEFT, CONTROL_JOYSTICK_DOWN, CONTROL_JOYSTICK_DOWN_RIGHT,
};

static float direction_angle_deg(control_joystick_direction_t direction)
{
    for (unsigned sector = 0; sector < 8; ++sector) {
        if (SECTOR_DIRECTIONS[sector] == direction) {
            return (float)sector * 45.0f;
        }
    }
    return NAN;
}

control_joystick_direction_t input_joystick_direction(control_joystick_direction_t previous, float x, float y)
{
    float radius = sqrtf(x * x + y * y);
    bool held = previous != CONTROL_JOYSTICK_CENTER;
    if (!(radius >= (held ? DIRECTION_EXIT_RADIUS : DIRECTION_ENTER_RADIUS))) {
        return CONTROL_JOYSTICK_CENTER;
    }

    float angle = atan2f(y, x) * RAD_TO_DEG;
    if (angle < 0.0f) {
        angle += 360.0f;
    }
    if (held) {
        float distance = fabsf(remainderf(angle - direction_angle_deg(previous), 360.0f));
        if (distance <= DIRECTION_SECTOR_HALF_DEG + DIRECTION_HYSTERESIS_DEG) {
            return previous;
        }
    }
    unsigned sector = (unsigned)floorf((angle + DIRECTION_SECTOR_HALF_DEG) / 45.0f) % 8U;
    return SECTOR_DIRECTIONS[sector];
}

void input_event_queue_reset(input_event_queue_t *queue)
{
    *queue = (input_event_queue_t){0};
}

void input_event_queue_push(input_event_queue_t *queue, control_switch_t sw, bool pressed)
{
    size_t next_head = (queue->head + 1U) % INPUT_EVENT_QUEUE_CAPACITY;
    if (next_head == queue->tail) {
        queue->tail = (queue->tail + 1U) % INPUT_EVENT_QUEUE_CAPACITY;
        if (queue->overwritten < UINT32_MAX) {
            ++queue->overwritten;
        }
    }
    queue->events[queue->head].sw = sw;
    queue->events[queue->head].type =
        pressed ? CONTROL_EVENT_SWITCH_PRESSED : CONTROL_EVENT_SWITCH_RELEASED;
    queue->head = next_head;
}

bool input_event_queue_pop(input_event_queue_t *queue, control_event_t *event)
{
    if (queue->tail == queue->head) {
        return false;
    }
    *event = queue->events[queue->tail];
    queue->tail = (queue->tail + 1U) % INPUT_EVENT_QUEUE_CAPACITY;
    return true;
}

static float clamp_signed_unit(float value)
{
    if (value < -1.0f) {
        return -1.0f;
    }
    if (value > 1.0f) {
        return 1.0f;
    }
    return value;
}

float input_axis_normalize(int16_t raw, int16_t min_raw, int16_t center_raw, int16_t max_raw, bool invert)
{
    int32_t centered = (int32_t)raw - center_raw;
    int32_t span = centered > 0 ? (int32_t)max_raw - center_raw : (int32_t)center_raw - min_raw;
    float value = span > 0 ? clamp_signed_unit((float)centered / (float)span) : 0.0f;
    return invert ? -value : value;
}

void input_radial_deadzone(float *x, float *y, float deadzone)
{
    float radius = sqrtf(*x * *x + *y * *y);
    if (!(radius > deadzone) || !(deadzone < 1.0f)) {
        *x = 0.0f;
        *y = 0.0f;
        return;
    }
    if (deadzone <= 0.0f) {
        return;
    }
    float scale = ((radius - deadzone) / (1.0f - deadzone)) / radius;
    *x *= scale;
    *y *= scale;
}

int32_t input_detents_advance(input_detents_t *state, int32_t delta_counts, uint8_t counts_per_detent)
{
    state->pending_counts += delta_counts;
    int32_t detents = state->pending_counts / counts_per_detent;
    state->pending_counts -= detents * counts_per_detent;
    state->position += detents;
    return state->position;
}
