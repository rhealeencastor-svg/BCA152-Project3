# BCA152 Project 3 · Four-room smart home

Four ESP32-WROOM-32 boards measure temperature, humidity, movement and light. Each board sends its own timestamped readings to InfluxDB for a shared Grafana dashboard. The living room also uses MQTT to move a small servo that represents the front door.

[Classroom assignment](https://classroom.google.com/c/ODc0NjE0MjY2NjQ1/a/ODkyOTQ3NTA3MzYx/details) · [Instructor’s project brief](https://drive.google.com/file/d/1mAIH-2zfELIkxaBXlz5HTOrM9kCVHeVW/view) · [Four printable breadboard diagrams](docs/wiring.pdf) · [Monitoring guide](monitoring/README.md) · [Test report](docs/test-report.md)

## Pick a room

Open [the VS Code workspace](Project%203%20-%20Smart%20Home.code-workspace). Each PlatformIO environment builds the same native ESP-IDF C project with its own room and device name. Label each board before flashing it.

| Room diagram | PlatformIO environment | Device tag | Additional hardware |
| --- | --- | --- | --- |
| [Kitchen](docs/wiring-kitchen.png) | `kitchen` | `wroom-kitchen` | — |
| [Bathroom](docs/wiring-bathroom.png) | `bathroom` | `wroom-bathroom` | — |
| [Bedroom](docs/wiring-bedroom.png) | `bedroom` | `wroom-bedroom` | — |
| [Living room](docs/wiring-living-room.png) | `living_room` | `wroom-living_room` | SG90 servo |

**Build status.** The supplied configuration starts in serial-only mode for local sensor checks. Physical assembly, four-board testing, real cloud credentials, Grafana alert delivery and a demonstration video are still needed. This prototype simulates a door on a table. Keep it away from actual locks and entrances.

## Gather the parts

- Four ESP32-WROOM-32 DevKits with 4 MB flash, four USB data cables and USB power for all four.
- Four DHT22 modules, four HC-SR501 PIR motion sensors and four LDR light modules with analog output (AO).
- One SG90 hobby servo and horn for the living room.
- Four breadboards, male–male and male–female jumpers, and suitable power leads or breakouts.
- Regulated external 5 V power for the PIR modules and servo. Size the supply for the servo's peak current plus connected sensors. For separate room setups, provide a 5 V feed at each board.
- A 4.7–10 kΩ pull-up per DHT22 **only** where the breakout lacks one.
- Computer running VS Code and PlatformIO, 2.4 GHz Wi-Fi with Internet access, InfluxDB 2.x, Grafana, a TLS MQTT broker, and a mobile or desktop MQTT client.

## Wire the boards with power disconnected

Read the printed pin labels on the parts. The diagrams show the DevKit beside the breadboard so they work with different board widths. Positions on the module drawings identify signals. Actual header order varies.

| Module terminal | ESP32 connection | Breadboard path | Power |
| --- | --- | --- | --- |
| DHT22 DATA | GPIO27 | A5 → E5 | VCC to 3V3 |
| HC-SR501 OUT | GPIO26 | A11 → E11 | VCC to external 5 V |
| LDR AO | GPIO34, ADC1 channel 6 | A17 → E17 | VCC to 3V3. Leave DO open. |
| Living-room servo signal | GPIO25, PWM | A23 → E23 | Red to external 5 V, brown or black to supply negative |

1. Power the WROOM via USB. Connect 3V3 to the left positive rail. Connect regulated external 5 V to the right positive rail. **Keep those positive rails separate.**
2. Join both negative rails, ESP32 GND, sensor grounds and external supply negative. Check for split rails before relying on continuity. Connect servo power directly at the supply, keeping motor current off the breadboard rails.
3. Each A–E group on one numbered row is connected. Connect the DevKit signal at A and the sensor signal at E. If needed, put the DHT22 pull-up between C5 and 3V3.
4. Verify sensor outputs are 3.3 V compatible before connecting them. Never put 5 V on a GPIO. GPIO34 is input-only and uses ADC1 so Wi-Fi can operate concurrently. Compare covered and uncovered readings to identify light polarity on each module. Values are raw ADC counts.

[![Living room with three sensors and an SG90 servo](docs/wiring-living-room.png)](docs/wiring.pdf)

## Build and test locally

Install PlatformIO IDE in VS Code. The workspace's macOS tasks use the standard PlatformIO virtual environment. Open **Terminal → Run Task → Project 3 - Build all four rooms** or use the following in a PlatformIO terminal.

```sh
pio run -e kitchen -e bathroom -e bedroom -e living_room
sh tests/run.sh
```

The second command runs offline checks using a host C compiler and Python 3. It covers DHT22 decoding, room tags, invalid values, telemetry formatting, MQTT command validation and dashboard bindings. No device or account is needed.

**When the hardware is ready**, connect one labeled board at a time. Uploading replaces its firmware. Choose the matching environment in PlatformIO or the workspace's **Upload one room** task. Use `pio device list` to identify the correct serial port. With only the kitchen board attached, the terminal commands are

```sh
pio run -e kitchen -t upload
pio device monitor -e kitchen -b 115200
```

Repeat with each board's own environment. The default is kitchen. Confirm the printed device tag and trigger each sensor before enabling remote services. Give the PIR time to stabilize. A zero timestamp means the clock has yet to synchronize.

## Connect services in stages

1. Copy [settings.example.h](include/settings.example.h) to `include/settings.local.h`. Fill in only the Wi-Fi settings first, then rebuild and flash. Watch for the IP and SNTP messages. Use a network that permits clock synchronization with `pool.ntp.org`.
2. Follow the [InfluxDB and Grafana guide](monitoring/README.md) to provision the bucket, create separate write/read tokens, import [dashboard.json](monitoring/dashboard.json) and configure a temperature alert. Use an HTTPS origin with a publicly trusted certificate, no trailing slash, and URL-safe organization and bucket names. The firmware uses the ESP certificate bundle and does not follow redirects.
3. For the living room, create a TLS MQTT broker account. Set `HOME_MQTT_URI` to the `mqtts://` host and port, and set the username, password and a unique exact topic such as `bca152/your-team-id/living_room/door/cmd`. Change the team segment. Give the board subscribe access to this topic and a separate trusted client publish access. Keep wildcards and embedded passwords out of the URI. Use a publicly trusted broker certificate.
4. Rebuild and upload the updated profiles. If changing between template and private settings, run `pio run -e living_room -t clean` first, substituting each relevant environment. Keep settings, firmware binaries, credentials, private dashboard exports and unredacted logs out of Git.
5. Wait for the living room's subscription acknowledgement. From the MQTT app publish exactly **`UNLOCK`** as plain text, QoS 1, retain **off**, with no quotes or newline. Use an unloaded servo for the first check. The signal changes from 1200 to 1800 µs at 50 Hz, then returns after three seconds. Check travel before attaching the horn. Unknown payloads, fragmented messages, flagged duplicates and retained replays are ignored. The broker normally filters unrelated topics before the board sees them.

## How the tasks work

| Task | Priority | Stack (bytes) | Responsibility |
| --- | ---: | ---: | --- |
| Sensors | 5 | 4096 | Every 1.01 s read motion and ADC, check the DHT22 when due, print status and enqueue a record after clock sync. |
| Uploads | 4 | 8192 | Wait for network and clock, start MQTT on the living-room board, send InfluxDB records over HTTPS and handle retries. |
| ESP-MQTT client, living room | 5 | 6144 | Subscribe after each connection, validate complete commands and pass accepted requests to the servo task without waiting. |
| Servo, living room | 6 | 3072 | Wait for one command, change PWM, sleep for three seconds and restore the resting position. |

The 30-record queue keeps the sensor task responsive during slow writes. On overflow the oldest queued record is dropped and counted. A write awaiting retry retains its original timestamp. Wi-Fi and MQTT retry at five-second intervals. Data collected before initial sync is visible on serial only. After sync the device can buffer short interruptions in RAM. The door queue holds one timestamp and drops expired or overlapping requests. The DHT22 uses hardware RMT timing and a separate one-item queue for the capture interrupt.

The DHT22 requires at least two seconds between reads. Motion and light update approximately every second. Climate values enter the database only on fresh valid frames, usually about every 2.02 seconds. Invalid frames are reported, failed ADC values are omitted and light counts are not calibrated lux measurements.

### References

The assignment and board quantities come from the linked BCA152 Project 3 handout. See [Espressif GPIO and ADC mapping](https://docs.espressif.com/projects/esp-idf/en/v6.0/esp32/api-reference/peripherals/gpio.html), [DHT22 timing and data format](https://cdn.sparkfun.com/assets/f/7/d/9/c/DHT22.pdf), [PIR signal and supply](https://learn.adafruit.com/pir-passive-infrared-proximity-motion-sensor/connecting-to-a-pir), [SG90 pulse specifications](https://engs28book.thayer.dartmouth.edu/external/datasheets/Servosg90_datasheet.pdf) and [ESP-MQTT](https://components.espressif.com/components/espressif/mqtt).
