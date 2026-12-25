# ALTRION Week 3 — Storage and Connectivity

## Files
- `sketch.ino` — ESP32 firmware: DHT22, FreeRTOS tasks, LittleFS CSV logging, log rotation, Wi-Fi reconnect, MQTT publishing, and offline queue.
- `diagram.json` — Wokwi ESP32 + DHT22 + LED circuit.
- `libraries.txt` — Arduino libraries used by Wokwi.
- `partitions.csv` — Wokwi custom partition table with a `spiffs` data partition used by LittleFS.

## Wiring
| Component | ESP32 |
|---|---|
| DHT22 VCC | 3V3 |
| DHT22 GND | GND |
| DHT22 SDA/DATA | GPIO 15 |
| LED anode | GPIO 2 |
| LED cathode | 220 ohm resistor to GND |

## Wokwi setup
1. Create/open an ESP32 Arduino project at https://wokwi.com/.
2. Replace `sketch.ino`, `diagram.json`, and `libraries.txt` with these files.
3. Add `partitions.csv` as a project file. Wokwi.com uses this file to select a custom ESP32 partition table.
4. Start the simulation and inspect Serial Monitor at 115200 baud.
5. In MQTTX, connect to `broker.emqx.io`, port `1883`, and subscribe to `umesh/esp32/sensor`.

## Expected behaviour
- Sensor task reads DHT22 approximately every 5 seconds.
- Storage task writes readings to `/sensor.csv` and `/pending.csv`.
- `/sensor.csv` is rotated to `/sensor_old.csv` when it reaches 4 KB.
- Wi-Fi task attempts to reconnect after connection loss.
- MQTT task connects to the broker and sends queued readings one at a time.
- When MQTT is unavailable, readings remain in `/pending.csv` until connectivity returns.

## Important notes
- The `spiffs` partition label is intentional: the ESP32 Arduino LittleFS implementation commonly mounts a LittleFS filesystem on a partition with the `spiffs` data subtype/label.
- `LittleFS.begin(true, "/littlefs", 10, "spiffs")` can format a blank compatible partition. It cannot create a partition that is absent from the partition table.
- This uses a public, unencrypted MQTT broker for demonstration only. Do not publish private data.
- PubSubClient publishes QoS 0. Its `publish()` success return is not a broker-level delivery acknowledgement. This is a learning prototype, not lossless production telemetry.
- Test the filesystem and MQTT flow in Wokwi before submitting. Capture your own screenshots; the package does not include fabricated test screenshots.

## Submission checklist
- [ ] Wokwi simulation starts without compilation errors.
- [ ] Serial Monitor shows LittleFS mounted.
- [ ] Sensor readings appear every 5 seconds.
- [ ] CSV logging and rotation are tested.
- [ ] MQTTX receives JSON messages on `umesh/esp32/sensor`.
- [ ] Wi-Fi/MQTT reconnect and offline buffering are tested.
- [ ] Add screenshots to a `screenshots/` folder.
- [ ] Upload this folder as `week3` to your public GitHub repository.
