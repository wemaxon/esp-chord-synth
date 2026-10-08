#include "board/board.h"

#include "board/control_bus.h"
#include "board/controls.h"
#include "board/internal.h"
#include "board/pins.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "es8390.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "BOARD";

static struct {
    i2s_chan_handle_t i2s_tx;
    i2s_chan_handle_t i2s_rx;
    pocket_oled_t display;
} s_board;
static es8390_t s_codec;
static bool s_initialized;
static bool s_amp_enabled;

static esp_err_t init_amp(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << BOARD_AMP_SHDN_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&cfg), TAG, "amp SHDN GPIO config failed");
    return board_amp_set_enabled(true);
}

/* AD1 low selects codec address 0x10; the pin later carries I2S data in. */
static esp_err_t init_codec_address_strap(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << BOARD_CODEC_AD1_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&cfg);
}

static i2s_std_config_t i2s_config(void)
{
    i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(BOARD_SAMPLE_RATE_HZ),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = BOARD_I2S_MCLK_GPIO,
            .bclk = BOARD_I2S_BCLK_GPIO,
            .ws = BOARD_I2S_WS_GPIO,
            .dout = BOARD_I2S_DOUT_GPIO,
            .din = BOARD_I2S_DIN_GPIO,
        },
    };
    config.clk_cfg.clk_src = I2S_CLK_SRC_APLL;
    return config;
}

static esp_err_t init_i2s(void)
{
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(BOARD_I2S_PORT, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    chan_cfg.dma_desc_num = BOARD_I2S_DMA_DESC_NUM;
    chan_cfg.dma_frame_num = BOARD_I2S_DMA_FRAME_NUM;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan_cfg, &s_board.i2s_tx, &s_board.i2s_rx), TAG, "I2S channel init failed");

    i2s_std_config_t std_cfg = i2s_config();
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_board.i2s_tx, &std_cfg), TAG, "I2S TX init failed");
    return i2s_channel_enable(s_board.i2s_tx);
}

static esp_err_t init_codec(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = BOARD_CODEC_I2C_PORT,
        .sda_io_num = BOARD_CODEC_I2C_SDA_GPIO,
        .scl_io_num = BOARD_CODEC_I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus = NULL;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_cfg, &bus), TAG, "codec I2C bus init failed");
    ESP_RETURN_ON_ERROR(i2c_master_probe(bus, BOARD_CODEC_I2C_ADDR, BOARD_CODEC_I2C_TIMEOUT_MS),
                        TAG, "ES8390 not detected at 0x%02x", BOARD_CODEC_I2C_ADDR);
    ESP_RETURN_ON_ERROR(es8390_init(&s_codec,
                                    bus,
                                    BOARD_CODEC_I2C_ADDR,
                                    BOARD_CODEC_I2C_CLK_HZ,
                                    BOARD_CODEC_I2C_TIMEOUT_MS,
                                    BOARD_SAMPLE_RATE_HZ,
                                    16),
                        TAG, "codec init failed");
    ESP_RETURN_ON_ERROR(es8390_start(&s_codec), TAG, "codec start failed");
    ESP_RETURN_ON_ERROR(es8390_configure_rin1_input(&s_codec), TAG, "codec mic input failed");
    ESP_RETURN_ON_ERROR(es8390_set_volume(&s_codec, BOARD_CODEC_VOLUME_PERCENT), TAG, "codec volume failed");

    i2s_std_config_t std_cfg = i2s_config();
    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_board.i2s_rx, &std_cfg), TAG, "I2S RX init failed");
    return i2s_channel_enable(s_board.i2s_rx);
}

static esp_err_t init_display(void *ctx)
{
    i2c_master_bus_handle_t bus = ctx;
    ESP_RETURN_ON_ERROR(i2c_master_probe(bus, BOARD_OLED_ADDR, BOARD_CONTROL_I2C_TIMEOUT_MS),
                        TAG, "OLED not detected at 0x%02x", BOARD_OLED_ADDR);
    ESP_RETURN_ON_ERROR(pocket_oled_init(&s_board.display, bus, BOARD_OLED_ADDR, BOARD_OLED_I2C_CLK_HZ),
                        TAG, "OLED init failed");
    pocket_oled_draw_text_row(&s_board.display, 0, "ESP-CHORD SYNTH");
    pocket_oled_draw_text_row(&s_board.display, 2, "HARDWARE READY");
    pocket_oled_draw_text_row(&s_board.display, 4, "CONTROLS READY");
    return pocket_oled_flush(&s_board.display);
}

static esp_err_t init_controls_and_display(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = BOARD_CONTROL_I2C_PORT,
        .sda_io_num = BOARD_CONTROL_I2C_SDA_GPIO,
        .scl_io_num = BOARD_CONTROL_I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus = NULL;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_cfg, &bus), TAG, "control I2C bus init failed");
    ESP_RETURN_ON_ERROR(control_bus_start(), TAG, "control bus service failed");
    ESP_RETURN_ON_ERROR(controls_start(bus), TAG, "controls init failed");
    return control_bus_call(CONTROL_BUS_LOW, init_display, bus, pdMS_TO_TICKS(500));
}

esp_err_t board_init(void)
{
    if (s_initialized) {
        return ESP_OK;
    }
    ESP_RETURN_ON_ERROR(init_amp(), TAG, "amp init failed");
    ESP_RETURN_ON_ERROR(init_codec_address_strap(), TAG, "codec address strap failed");
    ESP_RETURN_ON_ERROR(init_i2s(), TAG, "I2S init failed");
    ESP_RETURN_ON_ERROR(init_codec(), TAG, "codec bring-up failed");
    ESP_RETURN_ON_ERROR(init_controls_and_display(), TAG, "controls bring-up failed");
    s_initialized = true;
    ESP_LOGI(TAG, "WT0132P4-A1 ready");
    return ESP_OK;
}

i2s_chan_handle_t board_i2s_tx(void)
{
    return s_board.i2s_tx;
}

i2s_chan_handle_t board_i2s_rx(void)
{
    return s_board.i2s_rx;
}

pocket_oled_t *board_display(void)
{
    return &s_board.display;
}

esp_err_t board_amp_set_enabled(bool enabled)
{
    /* SHDN is active low: high enables the amplifier. */
    ESP_RETURN_ON_ERROR(gpio_set_level(BOARD_AMP_SHDN_GPIO, enabled ? 1 : 0), TAG, "amp SHDN set failed");
    s_amp_enabled = enabled;
    ESP_LOGI(TAG, "speaker amp %s", enabled ? "enabled" : "shutdown");
    return ESP_OK;
}

bool board_amp_is_enabled(void)
{
    return s_amp_enabled;
}

esp_err_t board_mic_set_gain_db(float requested_db, float *applied_db)
{
    return es8390_set_rin1_gain_db(&s_codec, requested_db, applied_db);
}

esp_err_t board_codec_dump_registers(const char *tag)
{
    return es8390_dump_registers(&s_codec, tag);
}
