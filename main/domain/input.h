#ifndef DOMAIN_INPUT_H
#define DOMAIN_INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Input vocabulary and pure input processing: switch identities and events,
 * debounce, the event queue, the joystick direction classifier, joystick
 * calibration math and encoder detents. */

typedef enum {
    CONTROL_CHORD_1 = 0,
    CONTROL_CHORD_2,
    CONTROL_CHORD_3,
    CONTROL_CHORD_4,
    CONTROL_CHORD_5,
    CONTROL_CHORD_6,
    CONTROL_CHORD_7,
    CONTROL_JOYSTICK_CLICK,
    CONTROL_KEY_MENU,   /* gray */
    CONTROL_MODE_MENU,  /* red */
    CONTROL_SOUND_MENU, /* yellow */
    CONTROL_SWITCH_COUNT,
} control_switch_t;

typedef enum {
    CONTROL_EVENT_SWITCH_PRESSED = 0,
    CONTROL_EVENT_SWITCH_RELEASED,
} control_event_type_t;

typedef struct {
    control_event_type_t type;
    control_switch_t sw;
} control_event_t;

typedef enum {
    CONTROL_JOYSTICK_CENTER = 0,
    CONTROL_JOYSTICK_UP,
    CONTROL_JOYSTICK_UP_RIGHT,
    CONTROL_JOYSTICK_RIGHT,
    CONTROL_JOYSTICK_DOWN_RIGHT,
    CONTROL_JOYSTICK_DOWN,
    CONTROL_JOYSTICK_DOWN_LEFT,
    CONTROL_JOYSTICK_LEFT,
    CONTROL_JOYSTICK_UP_LEFT,
} control_joystick_direction_t;

/* Chord buttons 1..7 are slots 0..6. */
static inline bool control_switch_chord_slot(control_switch_t sw, uint8_t *slot)
{
    if (sw > CONTROL_CHORD_7) {
        return false;
    }
    *slot = (uint8_t)sw;
    return true;
}

/* "1".."7", "J" (click), "K" (key), "M" (mode), "S" (sound). */
const char *control_switch_name(control_switch_t sw);
const char *control_joystick_direction_name(control_joystick_direction_t direction);

typedef struct {
    bool stable_pressed;
    bool sampled_pressed;
    uint32_t changed_at_ms;
} input_debounce_t;

typedef enum {
    INPUT_DEBOUNCE_UNCHANGED,
    INPUT_DEBOUNCE_SAMPLED,
    INPUT_DEBOUNCE_READY,
} input_debounce_result_t;

/* READY means pressed has been stable for delay_ms; the caller then
 * publishes it as stable_pressed. */
input_debounce_result_t input_debounce_sample(input_debounce_t *state,
                                              bool pressed,
                                              uint32_t now_ms,
                                              uint32_t delay_ms);

/* Holds CAPACITY - 1 events; when full the oldest is overwritten. */
#define INPUT_EVENT_QUEUE_CAPACITY 16

typedef struct {
    control_event_t events[INPUT_EVENT_QUEUE_CAPACITY];
    size_t head;
    size_t tail;
    uint32_t overwritten;
} input_event_queue_t;

void input_event_queue_reset(input_event_queue_t *queue);
void input_event_queue_push(input_event_queue_t *queue, control_switch_t sw, bool pressed);
bool input_event_queue_pop(input_event_queue_t *queue, control_event_t *event);

/* Circular center and eight equal 45-degree sectors (x right, y up, both
 * -1..1). A direction engages at radius 0.70 and holds down to 0.55; a held
 * direction keeps 8 degrees of extra sector width against wobble. */
control_joystick_direction_t input_joystick_direction(control_joystick_direction_t previous, float x, float y);

/* Raw ADC counts to -1..1 around center, clamped, optionally inverted. */
float input_axis_normalize(int16_t raw, int16_t min_raw, int16_t center_raw, int16_t max_raw, bool invert);
/* Circular dead band on a normalized vector: zero inside deadzone, the rest
 * rescaled to 0..1 with the direction unchanged. */
void input_radial_deadzone(float *x, float *y, float deadzone);

/* Quadrature counts to whole detents; partial detents carry over. */
typedef struct {
    int32_t pending_counts;
    int32_t position;
} input_detents_t;

int32_t input_detents_advance(input_detents_t *state, int32_t delta_counts, uint8_t counts_per_detent);

#ifdef __cplusplus
}
#endif

#endif
