#ifndef CHORD_THEORY_H
#define CHORD_THEORY_H

#include <stddef.h>
#include <stdint.h>

#include "esp_chord_synth_joystick.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CHORD_CHORD_BUTTON_COUNT 7
#define CHORD_MAX_CHORD_NOTES    8

typedef enum {
    CHORD_QUALITY_DIATONIC = 0,
    CHORD_QUALITY_TOGGLE_MAJOR_MINOR,
    CHORD_QUALITY_SEVENTH,
    CHORD_QUALITY_NINTH,
    CHORD_QUALITY_SIXTH,
    CHORD_QUALITY_SUS2,
    CHORD_QUALITY_SUS4,
    CHORD_QUALITY_DIMINISHED,
    CHORD_QUALITY_AUGMENTED,
} chord_quality_t;

typedef struct {
    uint8_t notes[CHORD_MAX_CHORD_NOTES];
    uint8_t note_count;
    chord_quality_t quality;
} chord_chord_t;

const char *chord_quality_name(chord_quality_t quality);
chord_quality_t chord_quality_from_joystick(esp_chord_synth_joystick_direction_t direction);
int chord_chord_for_degree(uint8_t key_root_midi, uint8_t degree, chord_quality_t quality, chord_chord_t *chord);

#ifdef __cplusplus
}
#endif

#endif
