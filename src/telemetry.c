#include "telemetry.h"
#include "room.h"
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// Only fixed firmware identifiers enter the measurement or tags.
int format_record(char *dst, size_t size, const record_t *r)
{
    if (!dst || !size || !r || r->epoch_s <= 0) return -1;
    const sensor_reading_t *s = &r->sensors;
    const bool valid = s->dht_valid && isfinite(s->temperature_c) && isfinite(s->humidity_pct)
        && s->temperature_c >= -40 && s->temperature_c <= 80
        && s->humidity_pct >= 0 && s->humidity_pct <= 100;
    char climate[64] = "", light[32] = "", signal[24] = "";
    if (valid && s->dht_fresh) {
        snprintf(climate, sizeof climate, ",temperature_c=%.1f,humidity_pct=%.1f",
                 (double)s->temperature_c, (double)s->humidity_pct);
    }
    if (s->light_raw >= 0 && s->light_raw <= 4095)
        snprintf(light, sizeof light, ",light_raw=%di", s->light_raw);
    if (r->rssi_dbm != -127)
        snprintf(signal, sizeof signal, ",rssi_dbm=%di", r->rssi_dbm);
    const int n = snprintf(dst, size,
        "home,room=" ROOM_NAME ",device=" DEVICE_NAME
        " motion=%di,dht_valid=%di,dht_fresh=%di%s%s%s %" PRId64,
        (int)s->motion, (int)valid, (int)(valid && s->dht_fresh), signal,
        light, climate, r->epoch_s);
    return n > 0 && (size_t)n < size ? n : -1;
}

// MQTT buffers need not be NUL terminated. Never treat a partial frame as a command.
bool unlock_command(const char *expected, const char *topic, size_t topic_len,
                    const char *data, size_t len, int total, int offset,
                    bool retained, bool duplicate)
{
    return expected && *expected && topic && data && !retained && !duplicate
        && offset == 0 && total == 6 && len == 6 && strlen(expected) == topic_len
        && memcmp(expected, topic, topic_len) == 0 && memcmp(data, "UNLOCK", 6) == 0;
}
