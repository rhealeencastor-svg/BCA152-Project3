# Test report · BCA152 Project 3

## Software checks

The software checks use no physical sensor readings. Run `sh tests/run.sh` from the repository root and use the build commands in the [setup guide](../README.md).

| Check | What was checked | Result |
| --- | --- | --- |
| ESP-IDF builds | PlatformIO espressif32 7.0.1 on classic ESP32 with IDF 6.0.1. Kitchen, bathroom, bedroom and living room compiled and linked. | Passed |
| DHT22 decoding | Synthetic pulse alignment, positive and negative measurements, timing rejection, checksum and bounds | Passed |
| Room profiles | Board identity, common pin definitions and living-room-only servo flag | Passed |
| Influx line protocol | Room/device tags, seconds precision, fresh fields and rejection of invalid data | Passed |
| MQTT command validation | Exact topic and six-byte payload, rejection of malformed, retained, duplicate and partial frames | Passed |
| Monitoring | Dashboard bindings and query structure. Six Flux queries ran on a temporary local InfluxDB 2.x database with 220 synthetic records. The exported count check identified all four rooms. | Passed with synthetic data |
| Network build | Living-room firmware linked with placeholder Wi-Fi, InfluxDB and MQTT settings in a separate build, without contacting services | Passed |

## Physical testing and evidence

**Pending.** Perform the checks below using four running boards. Record actual observations in the last column, including failures. Save only redacted evidence that the group can share publicly.

| Check | Evidence to collect | Result |
| --- | --- | --- |
| Wiring and identity | Photograph each labeled board and capture its unique startup tag and pin list | Pending |
| Sensors | For each room, record fresh temperature and humidity. Trigger motion and cover then uncover the LDR. Compare serial data and dashboard values. | Pending |
| Storage | Export the results of [the five-minute query](../monitoring/verify-rooms.flux) and run the [CSV checker](../monitoring/check.py). Check for gaps and invalid reads. | Pending |
| Dashboard | Capture four rooms in all four panels, a historical time range, the configured alert firing and its recovery | Pending |
| Remote door | Record the published topic, unretained `UNLOCK`, servo motion, automatic return after 3 s and continuous readings | Pending |
| Invalid commands | Try `unlock`, an empty command and another topic. No actuation should occur. Only delivered messages can produce rejection logs. | Pending |
| Recovery | Interrupt and restore Wi-Fi and broker access. Capture reconnect messages, renewed data, subscription acknowledgement and a second working command | Pending |
| Scheduling | Explain priorities, stack sizes and queues using the [task table](../README.md#how-the-tasks-work). Observe the sensor task during an unlock and a network outage. | Pending |
| Reproduction | Build a clean copy using the published steps. Flash the correct profile to each board. | Pending |

### Simultaneous demonstration

Keep all four physical boards operating for **at least five continuous minutes**. Record the time zone, start, finish, duration, any skipped or invalid samples per room and what happened during reconnect. Report mismatches, light calibration limits, DHT22 timing and any service quotas. Counts alone cannot establish continuous operation.

| Evidence | Record after testing |
| --- | --- |
| Start and finish with time zone | Pending |
| Four room photos and redacted serial logs | Pending |
| Grafana trends, alert, timestamps and four-room export | Pending |
| Disconnect and recovery notes, failed reads and queue drops | Pending |
| Short demonstration video or link | Pending |
