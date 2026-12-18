#pragma once
#include "telemetry.h"

void network_init(void);
bool network_online(void);
bool clock_ready(void);
int network_rssi(void);
bool logging_enabled(void);
bool write_record(const record_t *record);
