#include "board/encoder.h"

#include "board/pins.h"
#include "driver/gpio.h"
#include "esp_check.h"

static const char *TAG = "ENCODER";
static const int PCNT_LOW_LIMIT = -32767;
static const int PCNT_HIGH_LIMIT = 32767;

esp_err_t encoder_init(encoder_t *encoder)
{
    *encoder = (encoder_t){0};
    pcnt_unit_config_t unit_config = {
        .low_limit = PCNT_LOW_LIMIT,
        .high_limit = PCNT_HIGH_LIMIT,
        .flags.accum_count = true,
    };
    ESP_RETURN_ON_ERROR(pcnt_new_unit(&unit_config, &encoder->unit), TAG, "PCNT unit allocation failed");

    pcnt_glitch_filter_config_t filter_config = {
        .max_glitch_ns = BOARD_ENCODER_GLITCH_FILTER_NS,
    };
    ESP_RETURN_ON_ERROR(pcnt_unit_set_glitch_filter(encoder->unit, &filter_config), TAG, "PCNT glitch filter failed");

    /* The phases have external pull-ups. */
    ESP_RETURN_ON_ERROR(gpio_set_pull_mode(BOARD_ENCODER_PHASE_A_GPIO, GPIO_FLOATING), TAG, "phase A pull failed");
    ESP_RETURN_ON_ERROR(gpio_set_pull_mode(BOARD_ENCODER_PHASE_B_GPIO, GPIO_FLOATING), TAG, "phase B pull failed");

    /* Full quadrature: each phase counts on its edges, the other phase
     * giving the direction. */
    pcnt_chan_config_t channel_config = {
        .edge_gpio_num = BOARD_ENCODER_PHASE_A_GPIO,
        .level_gpio_num = BOARD_ENCODER_PHASE_B_GPIO,
    };
    ESP_RETURN_ON_ERROR(pcnt_new_channel(encoder->unit, &channel_config, &encoder->phase_a_channel),
                        TAG, "phase A PCNT channel failed");
    channel_config.edge_gpio_num = BOARD_ENCODER_PHASE_B_GPIO;
    channel_config.level_gpio_num = BOARD_ENCODER_PHASE_A_GPIO;
    ESP_RETURN_ON_ERROR(pcnt_new_channel(encoder->unit, &channel_config, &encoder->phase_b_channel),
                        TAG, "phase B PCNT channel failed");

    ESP_RETURN_ON_ERROR(pcnt_channel_set_edge_action(encoder->phase_a_channel,
                                                     PCNT_CHANNEL_EDGE_ACTION_DECREASE,
                                                     PCNT_CHANNEL_EDGE_ACTION_INCREASE),
                        TAG, "phase A edge action failed");
    ESP_RETURN_ON_ERROR(pcnt_channel_set_level_action(encoder->phase_a_channel,
                                                      PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                                      PCNT_CHANNEL_LEVEL_ACTION_INVERSE),
                        TAG, "phase A level action failed");
    ESP_RETURN_ON_ERROR(pcnt_channel_set_edge_action(encoder->phase_b_channel,
                                                     PCNT_CHANNEL_EDGE_ACTION_INCREASE,
                                                     PCNT_CHANNEL_EDGE_ACTION_DECREASE),
                        TAG, "phase B edge action failed");
    ESP_RETURN_ON_ERROR(pcnt_channel_set_level_action(encoder->phase_b_channel,
                                                      PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                                      PCNT_CHANNEL_LEVEL_ACTION_INVERSE),
                        TAG, "phase B level action failed");

    ESP_RETURN_ON_ERROR(pcnt_unit_add_watch_point(encoder->unit, PCNT_LOW_LIMIT), TAG, "PCNT low limit failed");
    ESP_RETURN_ON_ERROR(pcnt_unit_add_watch_point(encoder->unit, PCNT_HIGH_LIMIT), TAG, "PCNT high limit failed");
    ESP_RETURN_ON_ERROR(pcnt_unit_enable(encoder->unit), TAG, "PCNT unit enable failed");
    ESP_RETURN_ON_ERROR(pcnt_unit_clear_count(encoder->unit), TAG, "PCNT counter clear failed");
    return pcnt_unit_start(encoder->unit);
}

esp_err_t encoder_get_position(encoder_t *encoder, int32_t *position)
{
    int count = 0;
    esp_err_t err = pcnt_unit_get_count(encoder->unit, &count);
    if (err != ESP_OK) {
        return err;
    }
    int32_t delta_counts = count - encoder->last_count;
    encoder->last_count = count;
    *position = input_detents_advance(&encoder->detents, delta_counts, BOARD_ENCODER_COUNTS_PER_DETENT);
    return ESP_OK;
}
