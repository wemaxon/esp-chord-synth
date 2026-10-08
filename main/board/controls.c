#include "board/controls.h"

#include "ads1115.h"
#include "board/control_bus.h"
#include "board/encoder.h"
#include "board/joystick_cal.h"
#include "board/pins.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "pcf8575.h"

static const char *TAG = "CONTROLS";

static const uint32_t TASK_STACK_SIZE = 4096;
static const UBaseType_t TASK_PRIORITY = 4;
static const TickType_t SERVICE_PERIOD_TICKS = pdMS_TO_TICKS(20);
static const uint32_t DEBOUNCE_MS = 25;
/* The expander interrupt line is the primary trigger; a slow poll keeps
 * the switch state right if an edge is ever missed. */
static const uint32_t EXPANDER_SLOW_POLL_MS = 250;
static const uint32_t IO_ERROR_LOG_INTERVAL_MS = 1000;

/* Expander pin of each switch; switches pull their pin low when pressed. */
static const uint8_t SWITCH_PIN[CONTROL_SWITCH_COUNT] = {
    [CONTROL_CHORD_1] = 0,
    [CONTROL_CHORD_2] = 4,
    [CONTROL_CHORD_3] = 1,
    [CONTROL_CHORD_4] = 5,
    [CONTROL_CHORD_5] = 2,
    [CONTROL_CHORD_6] = 6,
    [CONTROL_CHORD_7] = 3,
    [CONTROL_JOYSTICK_CLICK] = 7,
    [CONTROL_KEY_MENU] = 8,
    [CONTROL_SOUND_MENU] = 9,
    [CONTROL_MODE_MENU] = 10,
};

static ads1115_t s_adc;
static pcf8575_t s_expander;
static encoder_t s_encoder;
/* Owned by the controls task. */
static uint16_t s_port_state = 0xFFFF;
static input_debounce_t s_switches[CONTROL_SWITCH_COUNT];
static bool s_debounce_pending;
static uint32_t s_debounce_due_ms;
static uint32_t s_next_poll_ms;
static uint32_t s_next_io_error_log_ms;
/* Shared with readers, guarded by s_state_mux. */
static input_event_queue_t s_event_queue;
static control_joystick_t s_joystick;
static int32_t s_wheel_position;
static uint32_t s_virtual_switch_mask;
static bool s_virtual_joystick_active;
static float s_virtual_joystick_x;
static float s_virtual_joystick_y;
static portMUX_TYPE s_state_mux = portMUX_INITIALIZER_UNLOCKED;
/* Set by the expander interrupt and by virtual presses. */
static volatile bool s_scan_requested;
static portMUX_TYPE s_scan_mux = portMUX_INITIALIZER_UNLOCKED;

static uint32_t now_ms(void)
{
    return pdTICKS_TO_MS(xTaskGetTickCount());
}

static bool time_reached(uint32_t now, uint32_t deadline)
{
    return (int32_t)(now - deadline) >= 0;
}

static void log_io_error(const char *source, esp_err_t err)
{
    uint32_t now = now_ms();
    if (time_reached(now, s_next_io_error_log_ms)) {
        ESP_LOGW(TAG, "%s failed: %s", source, esp_err_to_name(err));
        s_next_io_error_log_ms = now + IO_ERROR_LOG_INTERVAL_MS;
    }
}

static void IRAM_ATTR expander_isr(void *arg)
{
    (void)arg;
    portENTER_CRITICAL_ISR(&s_scan_mux);
    s_scan_requested = true;
    portEXIT_CRITICAL_ISR(&s_scan_mux);
}

static bool take_scan_request(void)
{
    portENTER_CRITICAL(&s_scan_mux);
    bool requested = s_scan_requested;
    s_scan_requested = false;
    portEXIT_CRITICAL(&s_scan_mux);
    return requested;
}

static bool raw_switch_pressed(control_switch_t sw)
{
    portENTER_CRITICAL(&s_state_mux);
    bool virtual_pressed = (s_virtual_switch_mask & (1UL << sw)) != 0;
    portEXIT_CRITICAL(&s_state_mux);
    return virtual_pressed || ((s_port_state >> SWITCH_PIN[sw]) & 0x01) == 0;
}

static void debounce_switches(uint32_t now)
{
    bool pending = false;
    for (unsigned i = 0; i < CONTROL_SWITCH_COUNT; ++i) {
        control_switch_t sw = (control_switch_t)i;
        bool pressed = raw_switch_pressed(sw);
        input_debounce_result_t result = input_debounce_sample(&s_switches[i], pressed, now, DEBOUNCE_MS);
        if (result == INPUT_DEBOUNCE_READY) {
            portENTER_CRITICAL(&s_state_mux);
            s_switches[i].stable_pressed = pressed;
            input_event_queue_push(&s_event_queue, sw, pressed);
            portEXIT_CRITICAL(&s_state_mux);
            ESP_LOGD(TAG, "%s %s", control_switch_name(sw), pressed ? "pressed" : "released");
        }
        pending |= s_switches[i].sampled_pressed != s_switches[i].stable_pressed;
    }
    /* Re-read once the oldest unsettled change is due. */
    if (pending && !s_debounce_pending) {
        s_debounce_due_ms = now + DEBOUNCE_MS;
    }
    s_debounce_pending = pending;
}

static esp_err_t read_joystick(void)
{
    int16_t raw_x = 0;
    int16_t raw_y = 0;
    esp_err_t err = ads1115_read_single_ended(&s_adc, BOARD_JOYSTICK_X_CHANNEL, &raw_x);
    if (err == ESP_OK) {
        err = ads1115_read_single_ended(&s_adc, BOARD_JOYSTICK_Y_CHANNEL, &raw_y);
    }
    if (err != ESP_OK) {
        return err;
    }

    control_joystick_t next = {
        .x.raw = raw_x,
        .y.raw = raw_y,
    };
    joystick_cal_normalize(raw_x, raw_y, &next.x.value, &next.y.value);

    portENTER_CRITICAL(&s_state_mux);
    if (s_virtual_joystick_active) {
        next.x.value = s_virtual_joystick_x;
        next.y.value = s_virtual_joystick_y;
    }
    next.direction = input_joystick_direction(s_joystick.direction, next.x.value, next.y.value);
    s_joystick = next;
    portEXIT_CRITICAL(&s_state_mux);
    return ESP_OK;
}

typedef struct {
    bool read_expander;
    uint32_t now;
} scan_t;

/* Runs on the control-bus task. */
static esp_err_t scan_bus(void *ctx)
{
    const scan_t *scan = ctx;
    esp_err_t switch_err = ESP_OK;
    if (scan->read_expander) {
        uint16_t port = 0;
        switch_err = pcf8575_read_port(&s_expander, &port);
        if (switch_err == ESP_OK) {
            s_port_state = port;
            debounce_switches(scan->now);
        } else {
            log_io_error("switch expander read", switch_err);
        }
    }
    esp_err_t joystick_err = read_joystick();
    if (joystick_err != ESP_OK) {
        log_io_error("joystick read", joystick_err);
    }
    return switch_err != ESP_OK ? switch_err : joystick_err;
}

static void update(void)
{
    uint32_t now = now_ms();
    /* The interrupt output is open drain and stays low until the port is read. */
    bool interrupt = take_scan_request() || gpio_get_level(BOARD_EXPANDER_INT_GPIO) == 0;
    bool debounce_due = s_debounce_pending && time_reached(now, s_debounce_due_ms);
    bool poll_due = time_reached(now, s_next_poll_ms);
    if (poll_due) {
        s_next_poll_ms = now + EXPANDER_SLOW_POLL_MS;
    }

    scan_t scan = {
        .read_expander = interrupt || debounce_due || poll_due,
        .now = now,
    };
    control_bus_priority_t priority = (interrupt || debounce_due) ? CONTROL_BUS_HIGH : CONTROL_BUS_LOW;
    esp_err_t err = control_bus_call(priority, scan_bus, &scan, pdMS_TO_TICKS(10));
    if (err == ESP_ERR_TIMEOUT) {
        log_io_error("control bus queue", err);
    }

    int32_t position = 0;
    err = encoder_get_position(&s_encoder, &position);
    if (err != ESP_OK) {
        log_io_error("encoder read", err);
        return;
    }
    portENTER_CRITICAL(&s_state_mux);
    s_wheel_position = position;
    portEXIT_CRITICAL(&s_state_mux);
}

static void controls_task(void *arg)
{
    (void)arg;
    while (true) {
        update();
        vTaskDelay(SERVICE_PERIOD_TICKS);
    }
}

static esp_err_t init_bus_devices(void *ctx)
{
    i2c_master_bus_handle_t bus = ctx;
    ESP_RETURN_ON_ERROR(i2c_master_probe(bus, BOARD_ADS1115_ADDR, BOARD_CONTROL_I2C_TIMEOUT_MS),
                        TAG, "ADS1115 not detected at 0x%02x", BOARD_ADS1115_ADDR);
    ESP_RETURN_ON_ERROR(ads1115_init(&s_adc, bus, BOARD_ADS1115_ADDR, BOARD_CONTROL_I2C_CLK_HZ,
                                     BOARD_CONTROL_I2C_TIMEOUT_MS),
                        TAG, "ADS1115 init failed");
    ESP_RETURN_ON_ERROR(i2c_master_probe(bus, BOARD_EXPANDER_ADDR, BOARD_CONTROL_I2C_TIMEOUT_MS),
                        TAG, "PCF8575 not detected at 0x%02x", BOARD_EXPANDER_ADDR);
    ESP_RETURN_ON_ERROR(pcf8575_init(&s_expander, bus, BOARD_EXPANDER_ADDR, BOARD_CONTROL_I2C_CLK_HZ,
                                     BOARD_CONTROL_I2C_TIMEOUT_MS),
                        TAG, "PCF8575 init failed");
    /* All pins high: weak pull-ups, so every pin reads as an input. */
    return pcf8575_write_port(&s_expander, 0xFFFF);
}

static esp_err_t init_interrupt(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << BOARD_EXPANDER_INT_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&cfg), TAG, "expander interrupt pin failed");
    ESP_RETURN_ON_ERROR(gpio_install_isr_service(0), TAG, "GPIO ISR service failed");
    return gpio_isr_handler_add(BOARD_EXPANDER_INT_GPIO, expander_isr, NULL);
}

esp_err_t controls_start(i2c_master_bus_handle_t bus)
{
    ESP_RETURN_ON_ERROR(joystick_cal_init(), TAG, "joystick calibration init failed");
    ESP_RETURN_ON_ERROR(encoder_init(&s_encoder), TAG, "encoder init failed");
    ESP_RETURN_ON_ERROR(control_bus_call(CONTROL_BUS_HIGH, init_bus_devices, bus, pdMS_TO_TICKS(500)),
                        TAG, "control bus devices failed");
    ESP_RETURN_ON_ERROR(init_interrupt(), TAG, "expander interrupt failed");

    /* Switches held at power-up count as pressed without producing events. */
    scan_t scan = {
        .read_expander = true,
        .now = now_ms(),
    };
    ESP_RETURN_ON_ERROR(control_bus_call(CONTROL_BUS_HIGH, scan_bus, &scan, pdMS_TO_TICKS(500)),
                        TAG, "initial scan failed");
    for (unsigned i = 0; i < CONTROL_SWITCH_COUNT; ++i) {
        bool pressed = raw_switch_pressed((control_switch_t)i);
        s_switches[i] = (input_debounce_t){
            .stable_pressed = pressed,
            .sampled_pressed = pressed,
            .changed_at_ms = scan.now,
        };
    }
    input_event_queue_reset(&s_event_queue);
    s_debounce_pending = false;

    BaseType_t created = xTaskCreatePinnedToCore(controls_task, "controls", TASK_STACK_SIZE, NULL,
                                                 TASK_PRIORITY, NULL, 0);
    ESP_RETURN_ON_FALSE(created == pdPASS, ESP_ERR_NO_MEM, TAG, "controls task failed");
    ESP_LOGI(TAG, "controls started");
    return ESP_OK;
}

bool controls_switch_is_pressed(control_switch_t sw)
{
    portENTER_CRITICAL(&s_state_mux);
    bool pressed = sw < CONTROL_SWITCH_COUNT && s_switches[sw].stable_pressed;
    portEXIT_CRITICAL(&s_state_mux);
    return pressed;
}

uint32_t controls_pressed_mask(void)
{
    uint32_t mask = 0;
    portENTER_CRITICAL(&s_state_mux);
    for (unsigned i = 0; i < CONTROL_SWITCH_COUNT; ++i) {
        if (s_switches[i].stable_pressed) {
            mask |= 1UL << i;
        }
    }
    portEXIT_CRITICAL(&s_state_mux);
    return mask;
}

bool controls_pop_event(control_event_t *event)
{
    portENTER_CRITICAL(&s_state_mux);
    bool popped = input_event_queue_pop(&s_event_queue, event);
    portEXIT_CRITICAL(&s_state_mux);
    return popped;
}

void controls_joystick_read(control_joystick_t *joystick)
{
    portENTER_CRITICAL(&s_state_mux);
    *joystick = s_joystick;
    portEXIT_CRITICAL(&s_state_mux);
}

int32_t controls_wheel_position(void)
{
    portENTER_CRITICAL(&s_state_mux);
    int32_t position = s_wheel_position;
    portEXIT_CRITICAL(&s_state_mux);
    return position;
}

void controls_set_virtual_switch(control_switch_t sw, bool pressed)
{
    if (sw >= CONTROL_SWITCH_COUNT) {
        return;
    }
    portENTER_CRITICAL(&s_state_mux);
    if (pressed) {
        s_virtual_switch_mask |= 1UL << sw;
    } else {
        s_virtual_switch_mask &= ~(1UL << sw);
    }
    portEXIT_CRITICAL(&s_state_mux);
    /* Have the next scan sample it. */
    portENTER_CRITICAL(&s_scan_mux);
    s_scan_requested = true;
    portEXIT_CRITICAL(&s_scan_mux);
}

void controls_set_virtual_joystick(bool active, float x, float y)
{
    portENTER_CRITICAL(&s_state_mux);
    s_virtual_joystick_active = active;
    s_virtual_joystick_x = x;
    s_virtual_joystick_y = y;
    portEXIT_CRITICAL(&s_state_mux);
}
