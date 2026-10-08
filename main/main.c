#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "board/board.h"
#include "board/controls.h"
#include "diagnostics/diagnostic_ui.h"
#include "esp_err.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#include "synth/app.h"
#if CONFIG_SYNTH_LEVEL_CALIBRATION
#include "diagnostics/level_calibration.h"
#endif
#if CONFIG_HIL_CONSOLE
#include "hil/hil_app.h"
#endif

static const char *TAG = "main";

static const uint32_t STARTUP_TASK_STACK_SIZE = 8192;
static const BaseType_t STARTUP_TASK_CORE = 0;

static void log_setup(void)
{
    esp_log_level_set("*", ESP_LOG_INFO);
    esp_log_level_set("BOARD", ESP_LOG_VERBOSE);
    esp_log_level_set("ES8390", ESP_LOG_VERBOSE);
    esp_log_level_set("POCKET_OLED", ESP_LOG_VERBOSE);
    esp_log_level_set("CONTROLS", ESP_LOG_INFO);
    esp_log_level_set("DIAG_UI", ESP_LOG_VERBOSE);
    esp_log_level_set("JOYSTICK_CAL", ESP_LOG_VERBOSE);
    esp_log_level_set("SYNTH_APP", ESP_LOG_VERBOSE);
    esp_log_level_set("SYNTH_AMY", ESP_LOG_VERBOSE);
    esp_log_level_set("SYNTH_LOOPER", ESP_LOG_VERBOSE);
    esp_log_level_set(TAG, ESP_LOG_VERBOSE);
}

static void init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

static void startup_task(void *arg)
{
    (void)arg;

    log_setup();
    ESP_LOGI(TAG, "esp-chord-synth synth starting");
    init_nvs();
    ESP_ERROR_CHECK(board_init());

#if CONFIG_SYNTH_LEVEL_CALIBRATION
    ESP_LOGI(TAG, "level calibration firmware: starting fixture sweep");
    ESP_ERROR_CHECK(diagnostics_level_calibration_run());
    control_event_t event;
    while (controls_pop_event(&event)) {
    }
#else
    if (controls_switch_is_pressed(CONTROL_MODE_MENU)) {
        ESP_LOGI(TAG, "mode key held on boot, entering diagnostic UI");
        diagnostic_ui_run();
    }
#endif
    ESP_ERROR_CHECK(synth_app_start());
#if CONFIG_HIL_CONSOLE
    ESP_ERROR_CHECK(hil_app_start());
#endif
    vTaskDelete(NULL);
}

void app_main(void)
{
    BaseType_t created = xTaskCreatePinnedToCore(startup_task, "startup", STARTUP_TASK_STACK_SIZE, NULL, 5, NULL,
                                                 STARTUP_TASK_CORE);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_FAIL);
}
