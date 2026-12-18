#pragma once

#include <stddef.h>
#include <stdint.h>
#include "sensors.h"

typedef struct {
    int64_t epoch_s;
    sensor_reading_t sensors;
    int rssi_dbm;
} record_t;

int format_record(char *dst, size_t size, const record_t *record);
bool unlock_command(const char *expected, const char *topic, size_t topic_len,
                    const char *data, size_t len, int total, int offset,
                    bool retained, bool duplicate);
