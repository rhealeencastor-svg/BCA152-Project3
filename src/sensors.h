#pragma once

#include <stdbool.h>

#define DHT22_GPIO 27
#define PIR_GPIO   26
#define LDR_GPIO   34  // Classic ESP32 ADC1 channel 6, compatible with Wi-Fi

typedef struct {
    bool dht_valid;       // False during warm-up and after a failed read
    bool dht_fresh;       // Only publish climate fields when true
    float temperature_c;
    float humidity_pct;
    int light_raw;        // 12-bit ADC code, -1 if conversion failed
    bool motion;
} sensor_reading_t;

// Initialize once. Only the room's sensor task should call sensors_read().
void sensors_init(void);
sensor_reading_t sensors_read(void);
