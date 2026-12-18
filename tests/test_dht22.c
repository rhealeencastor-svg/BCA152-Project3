#include <assert.h>
#include <stdio.h>
#include "dht22_decode.h"

// Synthetic input in microseconds, including the host release and sensor reply.
static size_t make_frame(int16_t *p, unsigned humidity, int temp)
{
    const unsigned raw = temp < 0 ? (0x8000u | (unsigned)-temp) : (unsigned)temp;
    const uint8_t b[5] = {
        humidity >> 8, humidity, raw >> 8, raw,
        (humidity >> 8) + humidity + (raw >> 8) + raw,
    };
    size_t n = 0;
    p[n++] = -6;
    p[n++] = 29;
    p[n++] = -82;
    p[n++] = 78;
    for (int i = 0; i < 40; ++i) {
        p[n++] = -50;
        p[n++] = (b[i / 8] & (0x80 >> (i % 8))) ? 70 : 27;
    }
    return n;
}

int main(void)
{
    float t = 0, h = 0;
    int16_t p[84];
    size_t n = make_frame(p, 654, 253);
    assert(n == 84);
    for (int offset = 0; offset <= 2; ++offset) {
        assert(dht22_decode(p + offset, n - offset, &t, &h));
        assert(t == 25.3f && h == 65.4f);
    }
    for (size_t count = 0; count < n; ++count) {
        assert(!dht22_decode(p, count, &t, &h));
    }
    n = make_frame(p, 1000, -400);
    assert(dht22_decode(p, n, &t, &h) && t == -40 && h == 100);
    p[83] = p[83] == 27 ? 70 : 27;
    assert(!dht22_decode(p, n, &t, &h)); // checksum error
    make_frame(p, 0, 800);
    assert(dht22_decode(p, n, &t, &h) && t == 80 && h == 0);
    make_frame(p, 1001, 253);
    assert(!dht22_decode(p, n, &t, &h));
    make_frame(p, 654, -401);
    assert(!dht22_decode(p, n, &t, &h));
    make_frame(p, 654, 801);
    assert(!dht22_decode(p, n, &t, &h));
    make_frame(p, 654, 253);
    p[5] = 48;
    assert(!dht22_decode(p, n, &t, &h)); // ambiguous high pulse
    p[5] = 27;
    p[2] = -24;
    assert(!dht22_decode(p, n, &t, &h)); // no response preamble
    assert(t == 80 && h == 0); // failed decodes did not overwrite results
    puts("PASS DHT22 framing, alignment, signed values, checksum, timing and ranges");
}
