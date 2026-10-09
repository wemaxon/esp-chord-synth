#include "board/control_bus.h"

#include <stdbool.h>

#include "esp_log.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define QUEUE_LEN 8
#define TASK_STACK_SIZE 4096
#define TASK_PRIORITY 6
#define TASK_CORE 0

typedef struct {
    control_bus_op_t op;
    void *ctx;
    SemaphoreHandle_t done;
    esp_err_t *result;
} request_t;

static const char *TAG = "CONTROL_BUS";

static QueueHandle_t s_queue_high;
static QueueHandle_t s_queue_low;
static QueueSetHandle_t s_queue_set;

static bool receive_next_request(request_t *request)
{
    if (xQueueSelectFromSet(s_queue_set, portMAX_DELAY) == NULL) {
        return false;
    }

    if (xQueueReceive(s_queue_high, request, 0) == pdTRUE) {
        return true;
    }
    return xQueueReceive(s_queue_low, request, 0) == pdTRUE;
}

static void bus_task(void *arg)
{
    (void)arg;

    while (true) {
        request_t request = {0};
        if (!receive_next_request(&request)) {
            continue;
        }

        *request.result = request.op(request.ctx);
        xSemaphoreGive(request.done);
    }
}

esp_err_t control_bus_start(void)
{
    s_queue_high = xQueueCreate(QUEUE_LEN, sizeof(request_t));
    s_queue_low = xQueueCreate(QUEUE_LEN, sizeof(request_t));
    s_queue_set = xQueueCreateSet(QUEUE_LEN * 2);
    if (s_queue_high == NULL || s_queue_low == NULL || s_queue_set == NULL) {
        return ESP_ERR_NO_MEM;
    }
    xQueueAddToSet(s_queue_high, s_queue_set);
    xQueueAddToSet(s_queue_low, s_queue_set);

    BaseType_t task_created = xTaskCreatePinnedToCore(
        bus_task,
        "control_bus",
        TASK_STACK_SIZE,
        NULL,
        TASK_PRIORITY,
        NULL,
        TASK_CORE
    );
    if (task_created != pdPASS) {
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "control bus service started");
    return ESP_OK;
}

esp_err_t control_bus_call(control_bus_priority_t priority,
                           control_bus_op_t op,
                           void *ctx,
                           TickType_t queue_timeout_ticks)
{
    SemaphoreHandle_t done = xSemaphoreCreateBinary();
    if (done == NULL) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t result = ESP_FAIL;
    request_t request = {
        .op = op,
        .ctx = ctx,
        .done = done,
        .result = &result,
    };

    QueueHandle_t queue = priority == CONTROL_BUS_LOW ? s_queue_low : s_queue_high;
    if (xQueueSend(queue, &request, queue_timeout_ticks) != pdTRUE) {
        vSemaphoreDelete(done);
        return ESP_ERR_TIMEOUT;
    }

    xSemaphoreTake(done, portMAX_DELAY);
    vSemaphoreDelete(done);
    return result;
}
