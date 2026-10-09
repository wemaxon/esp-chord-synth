#ifndef APP_PLAYBACK_H
#define APP_PLAYBACK_H

#include <stdint.h>

#include "domain/chords.h"

/* Plays the strum, arpeggio and repeat clocks of domain/play on the engine;
 * application task only. */
void app_playback_update(void);
void app_playback_start_strum(uint8_t slot, const synth_chord_t *chord);
void app_playback_stop_strum(void);
void app_playback_stop_arp(void);
void app_playback_stop_repeat(void);

#endif
