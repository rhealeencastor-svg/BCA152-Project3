#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Signed pulse widths in microseconds. Low is negative and high is positive.
// The RMT may include part of the host's start pulse before the sensor replies.
// Aosong DHT22 timing and bit order: https://cdn.sparkfun.com/assets/f/7/d/9/c/DHT22.pdf
static inline bool dht22_decode(const int16_t *widths, size_t count,
                                float *temperature_c, float *humidity_pct)
{
    // Seek the 80 us low + 80 us high reply before the 40 data bits.
    size_t start = 0;
    for (; start <= 2 && start + 82 <= count; ++start) {
        if (widths[start] >= -105 && widths[start] <= -64 &&
            widths[start + 1] >= 60 && widths[start + 1] <= 105) {
            break;
        }
    }
    if (start > 2 || start + 82 > count) {
        return false;
    }

    uint8_t bytes[5] = {0};
    for (unsigned bit = 0; bit < 40; ++bit) {
        const int low = widths[start + 2 + 2 * bit];
        const int high = widths[start + 3 + 2 * bit];
        // Each bit begins with 50 us low. The high interval is 26–28 or 70 us.
        if (low < -72 || low > -30 || high < 12 || high > 95 ||
            (high > 42 && high < 54)) {
            return false;
        }
        bytes[bit / 8] = (bytes[bit / 8] << 1) | (high >= 54);
    }
    if ((uint8_t)(bytes[0] + bytes[1] + bytes[2] + bytes[3]) != bytes[4]) {
        return false;
    }

    const int humidity = (bytes[0] << 8) | bytes[1];
    const int magnitude = ((bytes[2] & 0x7f) << 8) | bytes[3];
    const int temperature = (bytes[2] & 0x80) ? -magnitude : magnitude;
    if (humidity > 1000 || temperature < -400 || temperature > 800) {
        return false;
    }
    *temperature_c = temperature / 10.0f;
    *humidity_pct = humidity / 10.0f;
    return true;
}
