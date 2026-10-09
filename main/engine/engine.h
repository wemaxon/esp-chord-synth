#ifndef ENGINE_ENGINE_H
#define ENGINE_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2s_types.h"
#include "esp_err.h"
#include "domain/envelope.h"
#include "domain/chords.h"
#include "domain/sound.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Starts AMY, the looper, the mic sampler and the audio task. The master
 * volume stays at AMY's default until synth_amy_set_volume. */
esp_err_t synth_amy_init(i2s_chan_handle_t i2s_tx, i2s_chan_handle_t i2s_rx);
/* Exclusive-mode reset: discard pending events and restore a fresh AMY graph. */
esp_err_t synth_amy_reset_exclusive(void);
esp_err_t synth_amy_set_sound(synth_sound_t sound);
esp_err_t synth_amy_install_mic_sample(const int16_t *samples,
                                       uint32_t frames,
                                       float reference_midi_note);
bool synth_amy_mic_sample_ready(void);
/* Master volume, 0..100 % (both buses). */
esp_err_t synth_amy_set_volume(uint8_t percent);
esp_err_t synth_amy_set_filter_enabled(bool enabled);
esp_err_t synth_amy_set_filter_cutoff(float cutoff_hz);
esp_err_t synth_amy_set_reverb_enabled(bool enabled);
esp_err_t synth_amy_set_chorus_enabled(bool enabled);
esp_err_t synth_amy_set_delay_enabled(bool enabled, float delay_ms);
esp_err_t synth_amy_set_tremolo_enabled(bool enabled);
esp_err_t synth_amy_set_tremolo_amount(float amount);
esp_err_t synth_amy_set_flanger_enabled(bool enabled);
esp_err_t synth_amy_set_stereo_enabled(bool enabled);
esp_err_t synth_amy_set_lfo_enabled(bool enabled);
esp_err_t synth_amy_set_lfo_pitch(float semitones);
esp_err_t synth_amy_set_voice_limit(uint8_t voices);
esp_err_t synth_amy_set_envelope(const synth_envelope_t *envelope);
esp_err_t synth_amy_set_portamento(uint16_t portamento_ms);
esp_err_t synth_amy_chord_on(uint8_t slot, const synth_chord_t *chord);
esp_err_t synth_amy_chord_voice_on(uint8_t slot, const synth_chord_t *chord, uint8_t voice_index);
esp_err_t synth_amy_chord_off(uint8_t slot);
esp_err_t synth_amy_musical_all_off(void);
esp_err_t synth_amy_all_off(void);

/* Where in the audio task's block a tap is called. */
typedef enum {
    SYNTH_AMY_AUDIO_BLOCK_BEGIN = 0, /* before beat scheduling and rendering; no samples */
    SYNTH_AMY_AUDIO_DRY,             /* rendered synth and drum buses, before loop playback */
    SYNTH_AMY_AUDIO_OUTPUT,          /* final: exactly what goes to the DAC */
} synth_amy_audio_stage_t;

/* One block as seen by an audio tap. */
typedef struct {
    uint64_t frame;            /* looper audio-frame index of the block */
    uint32_t frames;
    uint8_t channels;
    const int16_t *samples;    /* interleaved, at this stage (NULL at BLOCK_BEGIN) */
    const int16_t *synth_bus;  /* interleaved synth bus alone (no drums, no loops) */
} synth_amy_audio_tap_block_t;

/* Called in the audio task at every stage of every block; must not block. */
typedef void (*synth_amy_audio_tap_t)(synth_amy_audio_stage_t stage, const synth_amy_audio_tap_block_t *block);

/* Installs (or with NULL removes) the tap. Returns once the audio task no
 * longer uses the previous one (within a block); never call it from a tap. */
void synth_amy_audio_set_tap(synth_amy_audio_tap_t tap);


#ifdef __cplusplus
}
#endif

#endif
