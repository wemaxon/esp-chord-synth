#ifndef DOMAIN_TEMPO_H
#define DOMAIN_TEMPO_H

#include <stdbool.h>
#include <stdint.h>


#ifdef __cplusplus
extern "C" {
#endif

#define SYNTH_TEMPO_DEFAULT_BPM 120
#define SYNTH_TEMPO_MIN_BPM 40
#define SYNTH_TEMPO_MAX_BPM 300

#define SYNTH_TEMPO_INITIALIZER \
    { \
        .bpm = SYNTH_TEMPO_DEFAULT_BPM, \
    }

typedef struct {
    uint16_t bpm;
    uint8_t tap_count;
    uint32_t tap_first_ms;
    uint32_t tap_last_ms;
} synth_tempo_t;

typedef struct {
    bool changed;
    uint16_t bpm;
    uint8_t tap_count;
} synth_tempo_tap_result_t;

uint16_t synth_tempo_bpm(const synth_tempo_t *tempo);
bool synth_tempo_step(synth_tempo_t *tempo, int16_t delta);
/* Three or more taps less than 2 s apart set the tempo from their average. */
synth_tempo_tap_result_t synth_tempo_tap(synth_tempo_t *tempo, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif
