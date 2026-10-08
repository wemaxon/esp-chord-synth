#ifndef DOMAIN_ENVELOPE_H
#define DOMAIN_ENVELOPE_H

#include <stdint.h>

/* Amplitude envelope of a synth voice. */
typedef struct {
    uint32_t attack_ms;
    uint32_t decay_ms;
    float sustain_level;
    uint32_t release_ms;
} synth_envelope_t;

#endif
