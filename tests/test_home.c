#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "room.h"
#include "telemetry.h"

static void test_encoding(void)
{
    record_t record = {
        .epoch_s = 1750000000, .rssi_dbm = -52,
        .sensors = { .dht_valid = true, .dht_fresh = true,
                     .temperature_c = 28.5f, .humidity_pct = 65.0f,
                     .light_raw = 3092, .motion = true }
    };
    char line[256];
    int n = format_record(line, sizeof line, &record);
    assert(n > 0 && (size_t)n == strlen(line));
    assert(!strcmp(line, "home,room=" ROOM_NAME ",device=wroom-" ROOM_NAME
        " motion=1i,dht_valid=1i,dht_fresh=1i,rssi_dbm=-52i,light_raw=3092i,"
        "temperature_c=28.5,humidity_pct=65.0 1750000000"));
    assert(format_record(line, n, &record) == -1);
    record.sensors.dht_fresh = false;
    record.sensors.light_raw = 0;
    record.sensors.motion = false;
    assert(format_record(line, sizeof line, &record) > 0);
    assert(strstr(line, "motion=0i,dht_valid=1i,dht_fresh=0i") && strstr(line,"light_raw=0i"));
    assert(!strstr(line, "temperature_c") && !strstr(line, "humidity_pct"));
    record.sensors.dht_fresh = true;
    record.sensors.temperature_c = NAN;
    record.sensors.light_raw = -1;
    assert(format_record(line, sizeof line, &record) > 0);
    assert(strstr(line, "dht_valid=0i,dht_fresh=0i") && !strstr(line, "light_raw"));
    assert(!strstr(line, "temperature_c") && !strstr(line, "humidity_pct"));
    record.rssi_dbm = -127;
    assert(format_record(line, sizeof line, &record) > 0);
    assert(!strstr(line, "rssi_dbm"));
    record.epoch_s = 0;
    assert(format_record(line, sizeof line, &record) == -1);
}

static void test_commands(void)
{
    const char *t = "team/door";
    assert(unlock_command(t, t, 9, "UNLOCK", 6, 6, 0, false, false));
    assert(!unlock_command(t, t, 9, "UNLOCK", 6, 6, 0, true, false));
    assert(!unlock_command(t, t, 9, "UNLOCK", 6, 6, 0, false, true));
    assert(!unlock_command(t, t, 9, "UNLOCK", 6, 7, 0, false, false));
    assert(!unlock_command(t, t, 9, "UNLOCK", 6, 6, 1, false, false));
    assert(!unlock_command(t, t, 9, "unlock", 6, 6, 0, false, false));
    assert(!unlock_command(t, t, 9, "UNLOCK\n", 7, 7, 0, false, false));
    assert(!unlock_command(t, t, 9, "UN\0OCK", 6, 6, 0, false, false));
    assert(!unlock_command(t, "test/door", 9, "UNLOCK", 6, 6, 0, false, false));
    assert(!unlock_command(t, NULL, 0, NULL, 0, 0, 0, false, false));
}

int main(int argc, char **argv)
{
    assert(argc == 2 && strcmp(argv[1], ROOM_NAME) == 0);
    assert((strcmp(ROOM_NAME, "living_room") == 0) == HAS_SERVO);
    assert(DHT22_GPIO == 27 && PIR_GPIO == 26 && LDR_GPIO == 34 && SERVO_GPIO == 25);
    assert(SERVO_RETURN_MS == 3000);
    test_encoding();
    test_commands();
    printf("PASS %s: identity, sensor fields, pins and MQTT command filter\n", DEVICE_NAME);
}
