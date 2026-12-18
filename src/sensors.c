#include "sensors.h"
#include "dht22_decode.h"

#include <math.h>
#include "driver/gpio.h"
#include "driver/rmt_rx.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_attr.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#define DHT_PERIOD_US 2000000
#define RX_SYMBOLS 64

static const char *TAG = "sensors";
static adc_oneshot_unit_handle_t adc;
static adc_channel_t light_channel;
static rmt_channel_handle_t receiver;
static rmt_symbol_word_t symbols[RX_SYMBOLS];
static QueueHandle_t completed;
static int64_t next_dht_us;
static sensor_reading_t sample;

static bool IRAM_ATTR capture_done(rmt_channel_handle_t channel,
                                   const rmt_rx_done_event_data_t *event, void *ctx)
{
    (void)channel;
    BaseType_t wake = pdFALSE;
    xQueueOverwriteFromISR((QueueHandle_t)ctx, &event->num_symbols, &wake);
    return wake == pdTRUE;
}

void sensors_init(void)
{
    const gpio_config_t pir = {
        .pin_bit_mask = 1ULL << PIR_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&pir));

    // The ADC1 input remains available with the Wi-Fi driver running.
    adc_unit_t unit;
    ESP_ERROR_CHECK(adc_oneshot_io_to_channel(LDR_GPIO, &unit, &light_channel));
    ESP_ERROR_CHECK(unit == ADC_UNIT_1 ? ESP_OK : ESP_ERR_INVALID_ARG);
    const adc_oneshot_unit_init_cfg_t adc_cfg = { .unit_id = unit };
    const adc_oneshot_chan_cfg_t channel_cfg = {
        .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&adc_cfg, &adc));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, light_channel, &channel_cfg));

    // The external 3.3 V pull-up holds the shared data line high on release.
    const gpio_config_t data = {
        .pin_bit_mask = 1ULL << DHT22_GPIO, .mode = GPIO_MODE_INPUT_OUTPUT_OD,
    };
    ESP_ERROR_CHECK(gpio_set_level(DHT22_GPIO, 1));
    ESP_ERROR_CHECK(gpio_config(&data));
    const rmt_rx_channel_config_t rx = {
        .gpio_num = DHT22_GPIO, .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 1000000, .mem_block_symbols = RX_SYMBOLS,
    };
    completed = xQueueCreate(1, sizeof(size_t));
    ESP_ERROR_CHECK(completed ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(rmt_new_rx_channel(&rx, &receiver));
    const rmt_rx_event_callbacks_t events = { .on_recv_done = capture_done };
    ESP_ERROR_CHECK(rmt_rx_register_event_callbacks(receiver, &events, completed));
    ESP_ERROR_CHECK(rmt_enable(receiver));
    next_dht_us = esp_timer_get_time() + DHT_PERIOD_US;
    sample.temperature_c = NAN;
    sample.humidity_pct = NAN;
}

static bool read_dht(void)
{
    static const rmt_receive_config_t timing = {
        .signal_range_min_ns = 1000, .signal_range_max_ns = 500000,
    };
    xQueueReset(completed);
    gpio_set_level(DHT22_GPIO, 0);
    esp_rom_delay_us(1200);  // DHT22 requires a start pulse longer than 1 ms.
    esp_err_t err = rmt_receive(receiver, symbols, sizeof(symbols), &timing);
    gpio_set_level(DHT22_GPIO, 1);  // Release open drain even on an RMT error.

    size_t n = 0;
    if (err != ESP_OK || !xQueueReceive(completed, &n, pdMS_TO_TICKS(20) + 1)) {
        // A missing interrupt must not leave RX busy for every subsequent read.
        ESP_ERROR_CHECK(rmt_disable(receiver));
        ESP_ERROR_CHECK(rmt_enable(receiver));
        return false;
    }
    if (n > RX_SYMBOLS) {
        return false;
    }
    int16_t widths[2 * RX_SYMBOLS];
    for (size_t i = 0; i < n; ++i) {
        const rmt_symbol_word_t s = symbols[i];
        widths[2 * i] = s.level0 ? s.duration0 : -s.duration0;
        widths[2 * i + 1] = s.level1 ? s.duration1 : -s.duration1;
    }
    return dht22_decode(widths, 2 * n, &sample.temperature_c, &sample.humidity_pct);
}

sensor_reading_t sensors_read(void)
{
    sample.motion = gpio_get_level(PIR_GPIO) != 0;
    if (adc_oneshot_read(adc, light_channel, &sample.light_raw) != ESP_OK) {
        sample.light_raw = -1;
        ESP_LOGW(TAG, "LDR conversion failed");
    }

    sample.dht_fresh = false;
    const int64_t now = esp_timer_get_time();
    if (now >= next_dht_us) {
        next_dht_us = now + DHT_PERIOD_US;
        sample.dht_valid = read_dht();
        sample.dht_fresh = sample.dht_valid;
        if (!sample.dht_valid) {
            sample.temperature_c = NAN;
            sample.humidity_pct = NAN;
            ESP_LOGW(TAG, "DHT22 missing or invalid frame. Check GPIO27 and 3.3 V pull-up.");
        }
    }
    return sample;
}
