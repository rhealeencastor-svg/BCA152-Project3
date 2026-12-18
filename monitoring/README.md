# Four-room monitoring

The ESP32s write to one InfluxDB 2.x bucket. Grafana reads the bucket through a separate connection. The dashboard starts with the last 15 minutes and refreshes every five seconds.

## Store the readings

1. Use a reachable **InfluxDB 2.x** instance with Flux and a trusted HTTPS certificate. In the organization `bca152`, [create a bucket](https://docs.influxdata.com/influxdb/v2/admin/buckets/create-bucket/) named `smart_home`. Choose a 30-day retention period for this project.
2. Create [custom API tokens](https://docs.influxdata.com/influxdb/v2/admin/tokens/create-token/) limited to that bucket. Give each board write access and Grafana read access. Keep tokens out of exported files and screenshots.
3. Copy [the settings template](../include/settings.example.h) to `include/settings.local.h` from the project root. Set Wi-Fi, `HOME_INFLUX_URL` to the HTTPS origin without a trailing slash, organization, bucket and the board's write token. Build and flash the correct room profile. When using a distinct token per board, update the ignored file before each build.

The firmware sends [line protocol](https://docs.influxdata.com/influxdb/v2/get-started/write/) to `POST /api/v2/write?org=bca152&bucket=smart_home&precision=s`. Each `home` point has a Unix timestamp in seconds and two tags.

| Room tag | Device tag |
| --- | --- |
| `kitchen` | `wroom-kitchen` |
| `bathroom` | `wroom-bathroom` |
| `bedroom` | `wroom-bedroom` |
| `living_room` | `wroom-living_room` |

| Field | Type | Meaning |
| --- | --- | --- |
| `temperature_c`, `humidity_pct` | float | °C and % RH, present only for a fresh, valid DHT22 read |
| `motion` | integer | 1 detected, 0 clear |
| `light_raw` | integer | ADC counts from 0 to 4095, omitted on a failed read |
| `dht_valid`, `dht_fresh` | integer | 1 for a valid reading and 1 for a new valid sample, respectively |
| `rssi_dbm` | integer | Wi-Fi signal strength in dBm |

## Import the dashboard

1. In Grafana, [add an InfluxDB data source](https://grafana.com/docs/grafana/latest/datasources/influxdb/configure/). Select **Flux**, set the instance URL, organization `bca152`, default bucket `smart_home`, the read token and a 1s minimum interval. Select **Save & test**.
2. Use **Dashboards → New → Import** to [upload](https://grafana.com/docs/grafana/latest/visualizations/dashboards/build-dashboards/import-dashboards/) [dashboard.json](dashboard.json). Select the Flux connection when prompted. Choose **Import**.
3. Look for all four room names in each panel. Use the time picker to switch between current and historical data. Temperature, humidity and light show interval means. Motion shows 1 if any sample detected motion in that interval. Briefly cover each LDR to establish which direction means darker on that board. Counts are not lux.

## Create and demonstrate the alert

Importing the dashboard leaves this separate [Grafana-managed rule](https://grafana.com/docs/grafana/latest/datasources/influxdb/alerting/) to configure.

1. Go to **Alerting → Alert rules → New alert rule**. Name the rule **Warm room**. In advanced mode, use the same Flux data source for query **A** and paste [high-temperature.flux](high-temperature.flux). It returns a series per room with 10-second averages over the previous minute.
2. Add **B · Reduce** with input A and function **Last**. Add **C · Threshold** with input B and **Is above 32**. Set C as the condition. Preview to check that each room has its own result. The chosen threshold is 32 °C.
3. Choose a project folder and an evaluation group running every minute. Set pending time to **None** (0s). Leave missing data as **No Data**. Check the notification policy before saving to avoid sending test notifications to unintended recipients.
4. For a demonstration, temporarily set the threshold below a room’s measured temperature. Record the firing state and room name. Restore 32 °C and verify recovery when readings drop below the threshold. A room already above 32 °C should continue firing until it cools.

## Verify the four boards

From the project root, run `python3 monitoring/check.py` for an offline check of the JSON, query structure and field mappings. This step requires no accounts.

During a five-minute simultaneous run, compare the panel readings with each serial log. Trigger each PIR and cover each light sensor separately. Record the start and end times, alert state, any missing samples and recovery after a disconnect.

At the end of the run paste [verify-rooms.flux](verify-rooms.flux) in [InfluxDB Data Explorer](https://docs.influxdata.com/influxdb/v2/query-data/execute-queries/data-explorer/) using the Script Editor. Expect four rows matching the tags above and nonzero counts for the four sensor fields. Each count measures reports, including a motion value of zero. DHT22 counts can be lower than motion counts.

Optionally export those query results as CSV and run `python3 monitoring/check.py /path/to/counts.csv`. This checks field presence and room identity. The time plot and hardware logs establish simultaneous operation and continuity. Save actual evidence after the run.
