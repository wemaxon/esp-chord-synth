#ifndef ENGINE_BEAT_H
#define ENGINE_BEAT_H

#include <stdint.h>

#include "domain/beat.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Application task (single writer); lock-free. */
void synth_beat_publish(const synth_beat_config_t *config);

#ifdef __cplusplus
}
#endif

#endif
