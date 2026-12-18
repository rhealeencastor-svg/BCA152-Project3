#pragma once
// Copy to include/settings.local.h. Only edit the ignored copy.
// Empty settings enable serial testing without Wi-Fi, InfluxDB or MQTT.
#define HOME_WIFI_SSID ""
#define HOME_WIFI_PASSWORD ""

// InfluxDB v2, HTTPS endpoint without trailing slash. Use a bucket write-only token.
#define HOME_INFLUX_URL ""
#define HOME_INFLUX_ORG "bca152"
#define HOME_INFLUX_BUCKET "smart_home"
#define HOME_INFLUX_TOKEN ""

// Living room only. Use a TLS broker with a trusted certificate and a unique topic.
// Example topic: bca152/your-team-id/living_room/door/cmd
#define HOME_MQTT_URI ""
#define HOME_MQTT_USERNAME ""
#define HOME_MQTT_PASSWORD ""
#define HOME_MQTT_TOPIC ""
