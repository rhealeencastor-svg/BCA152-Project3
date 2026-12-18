#include "room.h"
#if HAS_SERVO
#include "door.h"
#include "settings.h"
#include "telemetry.h"
#include <string.h>
#include "driver/ledc.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "mqtt_client.h"

static QueueHandle_t commands;
static const char *TAG = "door";
static bool configured;

// 50 Hz hobby servo. Keep pulses inside the nominal 1–2 ms range.
static void position(unsigned us)
{
    const unsigned duty = (us * (1U << 14) + 10000U) / 20000U;
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0));
}

static void servo_task(void *arg)
{
    int64_t request_us;
    for (;;) {
        if (!xQueueReceive(commands, &request_us, portMAX_DELAY)) continue;
        if (esp_timer_get_time() - request_us > 500000) {
            ESP_LOGW(TAG, "Expired request ignored");
            continue;
        }
        position(1800);
        ESP_LOGI(TAG, "Unlocked, returning in %d ms", SERVO_RETURN_MS);
        vTaskDelay(pdMS_TO_TICKS(SERVO_RETURN_MS));
        position(1200);
        // Do not let repeated requests extend or restart a running cycle.
        xQueueReset(commands);
        ESP_LOGI(TAG, "Locked");
    }
}

static void mqtt_event(void *arg, esp_event_base_t type, int32_t id, void *data)
{
    const esp_mqtt_event_handle_t e = data;
    switch (id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT connected, subscribing");
            if (esp_mqtt_client_subscribe(e->client, HOME_MQTT_TOPIC, 1) < 0)
                ESP_LOGE(TAG, "Subscription request failed");
            break;
        case MQTT_EVENT_SUBSCRIBED:
            if (e->error_handle && e->error_handle->error_type == MQTT_ERROR_TYPE_SUBSCRIBE_FAILED)
                ESP_LOGE(TAG, "Broker refused the subscription. Check the topic and access rules.");
            else
                ESP_LOGI(TAG, "Door subscription acknowledged");
            break;
        case MQTT_EVENT_DATA: {
            if (!unlock_command(HOME_MQTT_TOPIC, e->topic, e->topic_len, e->data,
                                e->data_len, e->total_data_len, e->current_data_offset,
                                e->retain, e->dup)) {
                ESP_LOGW(TAG, "Ignored %s", e->retain ? "retained message" :
                    e->dup ? "duplicate frame" :
                    (e->current_data_offset || e->data_len != e->total_data_len)
                    ? "fragmented message" : "wrong topic or payload");
                break;
            }
            const int64_t now = esp_timer_get_time();
            if (!xQueueSend(commands, &now, 0)) ESP_LOGW(TAG, "Door busy");
            break;
        }
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "MQTT offline, automatic reconnect enabled");
            break;
        case MQTT_EVENT_ERROR:
            ESP_LOGW(TAG, "MQTT error, check broker credentials and TLS");
            break;
        default: break;
    }
}

void door_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_14_BIT,
        .timer_num = LEDC_TIMER_0, .freq_hz = 50, .clk_cfg = LEDC_AUTO_CLK
    };
    const ledc_channel_config_t pwm = {
        .gpio_num = SERVO_GPIO, .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0, .timer_sel = LEDC_TIMER_0,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ESP_ERROR_CHECK(ledc_channel_config(&pwm));
    position(1200);
    commands = xQueueCreate(1, sizeof(int64_t));
    ESP_ERROR_CHECK(commands ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(servo_task, "servo", 3072, NULL, 6, NULL) == pdPASS
                    ? ESP_OK : ESP_ERR_NO_MEM);
    configured = strncmp(HOME_MQTT_URI, "mqtts://", 8) == 0
        && *HOME_MQTT_USERNAME && *HOME_MQTT_PASSWORD && *HOME_MQTT_TOPIC
        && !strpbrk(HOME_MQTT_TOPIC, "#+");
    if (!configured) ESP_LOGW(TAG, "MQTT disabled until TLS broker, credentials and exact topic are set");
}

void door_connect(void)
{
    static esp_mqtt_client_handle_t client;
    if (client || !configured) return;
    const esp_mqtt_client_config_t config = {
        .broker.address.uri = HOME_MQTT_URI,
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials.username = HOME_MQTT_USERNAME,
        .credentials.authentication.password = HOME_MQTT_PASSWORD,
        .network.reconnect_timeout_ms = 5000,
        .task.stack_size = 6144, .task.priority = 5,
    };
    client = esp_mqtt_client_init(&config);
    if (client && esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event, NULL) == ESP_OK
            && esp_mqtt_client_start(client) == ESP_OK) return;
    ESP_LOGE(TAG, "Cannot start MQTT");
    if (client) esp_mqtt_client_destroy(client);
    client = NULL;
}
#endif
