idf_component_register(
    SRCS "main.c" "sensors.c" "telemetry.c" "network.c" "door.c"
    INCLUDE_DIRS "." "../include"
    PRIV_REQUIRES esp_driver_gpio esp_driver_ledc esp_driver_rmt esp_adc esp_timer esp_rom
                  esp_event esp_netif esp_http_client esp_wifi espressif__mqtt
                  esp_system freertos log lwip mbedtls nvs_flash
)
