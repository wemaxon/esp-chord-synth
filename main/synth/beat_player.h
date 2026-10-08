#ifndef SYNTH_BEAT_PLAYER_H
#define SYNTH_BEAT_PLAYER_H

#include <stdint.h>

#include "domain/beat.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Application task (single writer); lock-free. */
void synth_beat_publish(const synth_beat_config_t *config);
/* Audio task, right before rendering the block starting at block_start_frame:
 * sends that block's drum hits with their sample offsets. */
void synth_beat_render_block(uint64_t block_start_frame, uint32_t frames, uint32_t sample_rate);

#ifdef __cplusplus
}
#endif

#endif
