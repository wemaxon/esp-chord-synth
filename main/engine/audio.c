#include "engine/audio.h"

#include <stdatomic.h>
#include <stddef.h>
#include <string.h>

#include "amy.h"
#include "driver/i2s_std.h"
#include "board/board.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_task.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "engine/flanger.h"
#include "engine/perf.h"
#include "engine/beat.h"
#include "engine/engine.h"
#include "engine/internal.h"
#include "engine/looper.h"
#include "engine/mic.h"

#if BOARD_SAMPLE_RATE_HZ != AMY_SAMPLE_RATE
#error "BOARD_SAMPLE_RATE_HZ must match AMY_SAMPLE_RATE"
#endif

#if AMY_NCHANS != 2
#error "Mic sampling requires stereo I2S blocks"
#endif

#define SYNTH_AUDIO_BLOCK_US (((uint32_t)AMY_BLOCK_SIZE * 1000000U) / (uint32_t)AMY_SAMPLE_RATE)

static const char *TAG = "SYNTH_AMY";

static const uint32_t AUDIO_TASK_STACK_SIZE = 8192;
static const BaseType_t AUDIO_TASK_CORE = 1;

static i2s_chan_handle_t s_i2s_tx;
static i2s_chan_handle_t s_i2s_rx;
static TaskHandle_t s_audio_task;
static _Atomic(synth_amy_audio_tap_t) s_tap;
static _Atomic uint32_t s_blocks_done;
static int16_t s_input_block[AMY_BLOCK_SIZE * AMY_NCHANS];

static void audio_task(void *arg)
{
    (void)arg;

    while (true) {
        int64_t render_start_us = esp_timer_get_time();
        synth_amy_audio_tap_t tap = atomic_load_explicit(&s_tap, memory_order_acquire);
        synth_amy_audio_tap_block_t tapped = {
            .frame = synth_looper_next_block_frame(),
            .frames = AMY_BLOCK_SIZE,
            .channels = AMY_NCHANS,
            .synth_bus = engine_synth_bus_block(),
        };
        if (tap != NULL) {
            tap(SYNTH_AMY_AUDIO_BLOCK_BEGIN, &tapped);
        }
        /* Beat hits for this block, at their exact sample. */
        synth_beat_render_block(synth_looper_next_block_frame(), AMY_BLOCK_SIZE, AMY_SAMPLE_RATE);
        engine_graph_lock();
        int16_t *block = amy_update();
        engine_graph_unlock();
        int64_t amy_done_us = esp_timer_get_time();
        /* The flanger runs inside AMY's render on the synth bus. */
        uint32_t flanger_us = synth_amy_flanger_last_process_us();
        tapped.samples = block;
        if (tap != NULL) {
            tap(SYNTH_AMY_AUDIO_DRY, &tapped);
        }
        synth_looper_process_audio(block, tapped.synth_bus, AMY_BLOCK_SIZE, AMY_NCHANS);
        int64_t looper_done_us = esp_timer_get_time();
        synth_looper_record_process_time((uint32_t)(looper_done_us - amy_done_us),
                                         SYNTH_AUDIO_BLOCK_US);
        int64_t render_done_us = esp_timer_get_time();
        if (synth_mic_sample_is_recording()) {
            memset(block, 0, AMY_BLOCK_SIZE * AMY_NCHANS * sizeof(*block));
        }
        if (tap != NULL) {
            tap(SYNTH_AMY_AUDIO_OUTPUT, &tapped);
        }
        size_t bytes_written = 0;
        esp_err_t err = i2s_channel_write(
            s_i2s_tx,
            block,
            AMY_BLOCK_SIZE * AMY_NCHANS * sizeof(int16_t),
            &bytes_written,
            portMAX_DELAY
        );
        uint32_t input_us = 0;
        bool input_error = false;
        size_t bytes_read = 0;
        int64_t read_start_us = esp_timer_get_time();
        esp_err_t read_err = i2s_channel_read(
            s_i2s_rx,
            s_input_block,
            sizeof(s_input_block),
            &bytes_read,
            portMAX_DELAY
        );
        input_us = (uint32_t)(esp_timer_get_time() - read_start_us);
        if (read_err == ESP_OK && bytes_read == sizeof(s_input_block)) {
            synth_mic_sample_process_input(s_input_block, AMY_BLOCK_SIZE, AMY_NCHANS, BOARD_MIC_CHANNEL);
        } else {
            input_error = true;
        }
        int64_t write_done_us = esp_timer_get_time();
        synth_amy_perf_record_block((uint32_t)(render_done_us - render_start_us),
                                    (uint32_t)(amy_done_us - render_start_us) - flanger_us,
                                    flanger_us,
                                    (uint32_t)(looper_done_us - amy_done_us),
                                    (uint32_t)(write_done_us - render_done_us),
                                    input_us,
                                    input_error,
                                    write_done_us,
                                    engine_active_osc_count(),
                                    engine_allocated_patch_osc_count(),
                                    SYNTH_AUDIO_BLOCK_US);
        if (err != ESP_OK || bytes_written != AMY_BLOCK_SIZE * AMY_NCHANS * sizeof(int16_t)) {
            ESP_LOGW(TAG, "AMY I2S write failed: %s bytes=%u",
                     esp_err_to_name(err),
                     (unsigned)bytes_written);
            vTaskDelay(pdMS_TO_TICKS(5));
        }
        atomic_fetch_add_explicit(&s_blocks_done, 1, memory_order_release);
    }
}

uint32_t synth_amy_audio_block_us(void)
{
    return SYNTH_AUDIO_BLOCK_US;
}

void synth_amy_audio_set_tap(synth_amy_audio_tap_t tap)
{
    atomic_store_explicit(&s_tap, tap, memory_order_release);
    /* The block in flight may hold the previous tap; it is done with it when
     * the block completes. */
    uint32_t blocks = atomic_load_explicit(&s_blocks_done, memory_order_acquire);
    while (atomic_load_explicit(&s_blocks_done, memory_order_acquire) == blocks) {
        vTaskDelay(1);
    }
}

esp_err_t synth_amy_audio_start(i2s_chan_handle_t i2s_tx, i2s_chan_handle_t i2s_rx)
{
    s_i2s_tx = i2s_tx;
    s_i2s_rx = i2s_rx;
    BaseType_t task_created = xTaskCreatePinnedToCore(
        audio_task,
        "amy_audio",
        AUDIO_TASK_STACK_SIZE,
        NULL,
        AMY_FILL_BUFFER_TASK_PRIORITY,
        &s_audio_task,
        AUDIO_TASK_CORE
    );
    return task_created == pdPASS ? ESP_OK : ESP_FAIL;
}
