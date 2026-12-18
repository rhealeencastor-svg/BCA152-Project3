#include "network.h"
#include "settings.h"
#include <string.h>
#include <inttypes.h>
#include <stdio.h>
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "nvs_flash.h"

static EventGroupHandle_t status;
static esp_timer_handle_t retry;
static esp_http_client_handle_t http;
static const char *TAG = "uplink";
#define IP_READY BIT0
#define TIME_READY BIT1

bool network_online(void) { return (xEventGroupGetBits(status) & IP_READY) != 0; }
bool clock_ready(void) { return (xEventGroupGetBits(status) & TIME_READY) != 0; }
bool logging_enabled(void) { return http != NULL; }

int network_rssi(void)
{
    wifi_ap_record_t ap;
    return network_online() && esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.rssi : -127;
}

static void time_sync(struct timeval *tv)
{
    xEventGroupSetBits(status, TIME_READY);
    ESP_LOGI(TAG, "SNTP clock ready");
}

static void connect_retry(void *arg)
{
    if (!network_online() && esp_wifi_connect() != ESP_OK)
        esp_timer_start_once(retry, 5000000);
}

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        connect_retry(NULL);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(status, IP_READY);
        ESP_LOGW(TAG, "Wi-Fi disconnected (reason %u), retry in 5 s",
                 (unsigned)((wifi_event_sta_disconnected_t *)data)->reason);
        esp_timer_start_once(retry, 5000000);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(status, IP_READY);
        ESP_LOGI(TAG, "Wi-Fi online, starting clock sync");
        ESP_ERROR_CHECK_WITHOUT_ABORT(esp_netif_sntp_start());
    }
}

static void setup_http(void)
{
    if (strncmp(HOME_INFLUX_URL, "https://", 8) != 0 || !*HOME_INFLUX_TOKEN ||
        !*HOME_INFLUX_BUCKET || !*HOME_INFLUX_ORG) {
        ESP_LOGW(TAG, "InfluxDB disabled until HTTPS settings are supplied");
        return;
    }
    // Organization and bucket are URL-safe names or IDs, as shown in the template.
    const esp_http_client_config_t cfg = {
        .url = HOME_INFLUX_URL "/api/v2/write?org=" HOME_INFLUX_ORG
               "&bucket=" HOME_INFLUX_BUCKET "&precision=s",
        .method = HTTP_METHOD_POST,
        .timeout_ms = 5000,
        .buffer_size_tx = 1024,
        .disable_auto_redirect = true,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    http = esp_http_client_init(&cfg);
    if (!http) {
        ESP_LOGE(TAG, "InfluxDB URL or HTTP initialization failed");
        return;
    }
    ESP_ERROR_CHECK(esp_http_client_set_header(http, "Authorization", "Token " HOME_INFLUX_TOKEN));
    ESP_ERROR_CHECK(esp_http_client_set_header(http, "Content-Type", "text/plain; charset=utf-8"));
}

void network_init(void)
{
    status = xEventGroupCreate();
    ESP_ERROR_CHECK(status ? ESP_OK : ESP_ERR_NO_MEM);
    if (!*HOME_WIFI_SSID) {
        ESP_LOGI(TAG, "Serial only. Copy include/settings.example.h to include/settings.local.h to connect.");
        return;
    }
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGE(TAG, "NVS requires attention. Leaving existing data intact and running offline.");
        return;
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_netif_create_default_wifi_sta() ? ESP_OK : ESP_ERR_NO_MEM);

    esp_sntp_config_t time_cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    time_cfg.start = false;
    time_cfg.sync_cb = time_sync;
    ESP_ERROR_CHECK(esp_netif_sntp_init(&time_cfg));

    const esp_timer_create_args_t timer = { .callback = connect_retry, .name = "rejoin" };
    ESP_ERROR_CHECK(esp_timer_create(&timer, &retry));
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    wifi_config_t wifi = { .sta = { .ssid = HOME_WIFI_SSID, .password = HOME_WIFI_PASSWORD } };
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi));
    setup_http();
    ESP_ERROR_CHECK(esp_wifi_start());
}

bool write_record(const record_t *record)
{
    static char body[256];
    static uint32_t written;
    const int len = format_record(body, sizeof body, record);
    if (len <= 0) {
        ESP_LOGE(TAG, "Discarding invalid telemetry record");
        return true;
    }
    esp_err_t err = esp_http_client_set_post_field(http, body, len);
    if (err == ESP_OK) err = esp_http_client_perform(http);
    int code = err == ESP_OK ? esp_http_client_get_status_code(http) : 0;
    if (code == 204) {
        if (++written == 1 || written % 30 == 0)
            ESP_LOGI(TAG, "InfluxDB accepted %" PRIu32 " records", written);
        return true;
    }
    if (code == 400 || code == 413 || code == 422) {
        ESP_LOGE(TAG, "Record at %" PRId64 " rejected by InfluxDB (HTTP %d), skipping",
                 record->epoch_s, code);
        return true;
    }
    ESP_LOGW(TAG, "Write failed (%s, HTTP %d) at %" PRId64 ", retry in 5 s",
             esp_err_to_name(err), code, record->epoch_s);
    esp_http_client_close(http);
    return false;
}
