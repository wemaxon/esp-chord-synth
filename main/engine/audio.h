#ifndef ENGINE_AUDIO_H
#define ENGINE_AUDIO_H

#include <stdint.h>

#include "driver/i2s_types.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Engine-private: the audio task. Each block it schedules the beat hits,
 * renders AMY under the graph lock, runs the looper, writes the DAC and
 * hands the microphone input to the sampler. */

uint32_t synth_amy_audio_block_us(void);
esp_err_t synth_amy_audio_start(i2s_chan_handle_t i2s_tx, i2s_chan_handle_t i2s_rx);

#ifdef __cplusplus
}
#endif

#endif
