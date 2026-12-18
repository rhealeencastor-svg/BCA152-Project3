#include "room.h"
#include "network.h"
#include "door.h"
#include <inttypes.h>
#include <stdio.h>
#include <time.h>
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = ROOM_NAME;
static QueueHandle_t readings;

static void sample_task(void *arg)
{
    TickType_t next = xTaskGetTickCount();
    uint32_t count = 0, dropped = 0;
    for (;;) {
        record_t r = { .sensors = sensors_read() };
        if (clock_ready()) r.epoch_s = (int64_t)time(NULL);
        r.rssi_dbm = network_rssi();
        char climate[60] = "no new DHT22 sample";
        if (r.sensors.dht_fresh) {
            snprintf(climate, sizeof climate, "%.1f C  %.1f%% RH",
                     (double)r.sensors.temperature_c, (double)r.sensors.humidity_pct);
        } else if (!r.sensors.dht_valid) {
            snprintf(climate, sizeof climate, "DHT22 warming up or invalid");
        }
        ESP_LOGI(TAG, "#%" PRIu32 " t=%" PRId64 " | %s | motion=%d light=%d | %s",
                 ++count, r.epoch_s, climate, r.sensors.motion, r.sensors.light_raw,
                 network_online() ? "Wi-Fi" : "offline");
        // Never invent a timestamp while waiting for the first clock sync.
        if (logging_enabled() && r.epoch_s && xQueueSend(readings, &r, 0) != pdTRUE) {
            record_t old;
            if (xQueueReceive(readings, &old, 0) == pdTRUE) ++dropped;
            if (xQueueSend(readings, &r, 0) != pdTRUE) ++dropped;
            ESP_LOGW(TAG, "Queue full, total dropped=%" PRIu32, dropped);
        }
        // Leave margin so two sampling periods clear the DHT22 minimum interval.
        xTaskDelayUntil(&next, pdMS_TO_TICKS(1010));
    }
}

static void network_task(void *arg)
{
    record_t r;
    bool pending = false;
    for (;;) {
        if (!network_online() || !clock_ready()) {
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }
#if HAS_SERVO
        door_connect();
#endif
        if (!logging_enabled()) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        if (!pending && !xQueueReceive(readings, &r, pdMS_TO_TICKS(500))) continue;
        pending = !write_record(&r);
        if (pending) vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "BCA152 | %s | DHT22=%d PIR=%d LDR=%d servo=%s",
             DEVICE_NAME, DHT22_GPIO, PIR_GPIO, LDR_GPIO, HAS_SERVO ? "GPIO25" : "none");
    sensors_init();
#if HAS_SERVO
    door_init();
#endif
    readings = xQueueCreate(30, sizeof(record_t));
    ESP_ERROR_CHECK(readings ? ESP_OK : ESP_ERR_NO_MEM);
    network_init();
    ESP_ERROR_CHECK(xTaskCreate(sample_task, "sensors", 4096, NULL, 5, NULL) == pdPASS
                    ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(network_task, "uploads", 8192, NULL, 4, NULL) == pdPASS
                    ? ESP_OK : ESP_ERR_NO_MEM);
}
