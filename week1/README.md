# Multitasking Sensor Hub with FreeRTOS (ESP32)

**Track:** Embedded Systems · Advanced  
**Milestone:** Week 1 — Tasks and Scheduling  
**Simulation:** Wokwi ESP32

## Week 1 objective

Build and demonstrate three concurrent FreeRTOS tasks with different priorities and periodic scheduling.

## Hardware / Wokwi parts

- ESP32 DevKit
- MPU6050 I2C accelerometer/gyroscope
- Pushbutton (included in the circuit for later interrupt work)
- LED and 220 ohm resistor

## Wiring

### MPU6050 to ESP32

| MPU6050 | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

### LED

GPIO 2 → 220 ohm resistor → LED anode (+); LED cathode (-) → GND.

### Pushbutton

One terminal → GPIO 4; opposite terminal → GND. The Week 1 firmware does not yet use the button; interrupt handling is planned for a later milestone.

## Software libraries

Install these in the Wokwi Library Manager:

- Adafruit MPU6050
- Adafruit Unified Sensor
- Adafruit BusIO

## FreeRTOS task design

| Task | Priority | Period | Function |
|---|---:|---:|---|
| Sensor Task | 3 | 500 ms | Read MPU6050 values |
| Serial Reporting Task | 2 | 1000 ms | Print sensor values and timing |
| LED Heartbeat Task | 1 | 250 ms | Toggle GPIO 2 |

The tasks use `vTaskDelayUntil()` for periodic scheduling. Shared data is protected using an ESP32 `portMUX_TYPE` critical section.

## Observed results

The uploaded Serial Monitor output showed:

- MPU6050 initialized successfully.
- Temperature reading: 24.00 °C.
- Acceleration: X = 0.00, Y = 0.00, Z = 9.81 m/s².
- Sensor interval: 500,000 µs.
- LED interval: approximately 250,047 µs.
- Serial interval: approximately 1,000,000 µs.
- Observed execution times: sensor 3,938 µs; LED 16 µs; serial approximately 27,724–28,415 µs.

See [`timing-log.txt`](timing-log.txt) for details and measurement notes.

## Files

- `sketch.ino` — Week 1 firmware
- `diagram.json` — Wokwi circuit description (review the diagram in Wokwi and adjust if its part-pin labels differ)
- `libraries.txt` — required Arduino libraries
- `timing-log.txt` — observed timing and sensor results
- `task-diagram.md` — task architecture diagram
- `screenshots/` — add your own Wokwi circuit and Serial Monitor screenshots here

## How to run

1. Open a new ESP32 project in Wokwi.
2. Add the MPU6050, pushbutton, LED and 220 ohm resistor.
3. Wire the circuit according to the tables above.
4. Add the libraries listed in `libraries.txt`.
5. Replace the sketch with `sketch.ino`.
6. Run the simulation and open Serial Monitor at 115200 baud.
7. Save your Wokwi project and add its share URL to this README.

## Week 1 scope and remaining work

This package covers the Week 1 three-task scheduling and timing deliverable. The pushbutton is present in the circuit but interrupt handling is not implemented yet. Queues, mutex-based task synchronization, ISR/semaphore handling, LittleFS, MQTT, watchdogs, stack high-water checks and the fourth task belong to subsequent milestones / project extensions and are not claimed as completed here.

## What I did and learned

I built an ESP32 multitasking sensor hub using FreeRTOS and an MPU6050 sensor. I created three tasks for sensor acquisition, LED heartbeat and serial reporting, assigned different priorities, and used `vTaskDelayUntil()` for periodic execution. I measured task intervals and execution times using `micros()`, and protected shared sensor data with a critical section. The main learning was how the FreeRTOS scheduler runs periodic tasks with different priorities while sharing data safely.

## Evidence to add before submission

- [ ] Wokwi circuit screenshot
- [ ] Serial Monitor screenshot showing sensor readings
- [ ] Serial Monitor screenshot showing timing measurements
- [ ] Wokwi project share link
- [ ] Public GitHub repository URL
