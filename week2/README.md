# FreeRTOS Multitasking Sensor Hub — Week 2

**Track:** Embedded Systems — Advanced  
**Platform:** ESP32 / Wokwi  
**Focus:** FreeRTOS queues, mutexes and GPIO interrupts

## 1. What this project demonstrates

- **Sensor Task (priority 3):** reads the MPU6050 every 500 ms.
- **Sensor queue:** a one-item queue transfers the newest sensor sample to the Serial Task.
- **Serial Task (priority 2):** reports sensor readings every 1000 ms.
- **Serial mutex:** prevents the Serial Task and Control Task from interleaving their messages.
- **GPIO interrupt:** GPIO 4 detects a falling edge when the pushbutton is pressed.
- **Button event queue:** the ISR posts an event with `xQueueSendFromISR()`.
- **Control Task (priority 2):** receives the event and toggles the LED on GPIO 2.
- **Debounce:** ignores button edges arriving within 200 ms of the last accepted edge.

## 2. Hardware and wiring

| Component pin | ESP32 connection |
|---|---|
| MPU6050 VCC | 3V3 |
| MPU6050 GND | GND |
| MPU6050 SDA | GPIO 21 |
| MPU6050 SCL | GPIO 22 |
| LED anode | GPIO 2 through 220 Ω resistor |
| LED cathode | GND |
| Pushbutton terminal 1 | GPIO 4 |
| Pushbutton opposite terminal | GND |

**Pushbutton note:** Connect opposite sides of the Wokwi pushbutton. The code uses `INPUT_PULLUP`, so no external pull-up resistor is required. Released = HIGH; pressed = LOW.

## 3. Required libraries

Install these in Wokwi Library Manager:

1. Adafruit MPU6050
2. Adafruit Unified Sensor
3. Adafruit BusIO

The FreeRTOS headers are included with the ESP32 Arduino core; do not install a separate FreeRTOS library.

## 4. How to run in Wokwi

1. Open your ESP32 Wokwi project.
2. Open `diagram.json` and import or replace it with the `diagram.json` from this folder. Check that the part pin labels and wires match the table above.
3. Open `sketch.ino` and replace the editor contents with this folder's code.
4. Open **Library Manager** and add the three Adafruit libraries listed above.
5. Confirm the board is an ESP32 DevKit-compatible board.
6. Click **Start Simulation**.
7. Open the Serial Monitor and set the baud rate to **115200**.
8. Wait for `MPU6050 INITIALIZED!`, queue/mutex creation messages, `ALL THREE TASKS CREATED!`, and `WEEK 2 SYSTEM READY!`.
9. Check that sensor reports appear about once per second.
10. Click the pushbutton once. The LED should turn ON and Serial Monitor should show `LED STATUS: ON`.
11. Click it again. The LED should turn OFF and Serial Monitor should show `LED STATUS: OFF`.

If the monitor prints `MPU6050 NOT FOUND!`, stop the simulation and check 3V3, GND, SDA→GPIO21, SCL→GPIO22, and the I2C address. This code initializes address `0x68`; some modules use `0x69` depending on the AD0 pin.

## 5. Test plan and expected results

Run each test separately and record the result in your submission. The expected results below are acceptance criteria, not a claim that every test has already been executed.

| ID | Test | Procedure | Expected result |
|---|---|---|---|
| T01 | Boot and sensor detection | Start simulation | `MPU6050 INITIALIZED!`; no sensor-not-found error |
| T02 | Queue and mutex creation | Observe startup log | Sensor queue, button queue and serial mutex creation messages appear |
| T03 | Task creation | Observe startup log | All three tasks report created |
| T04 | Periodic sensor reporting | Let simulation run for 5–10 seconds | Sensor sample count increases; reports appear approximately every second |
| T05 | Sensor queue freshness | Observe sample count/data age over multiple reports | Latest sample is reported; queue does not accumulate a long backlog |
| T06 | First button press | Press button once | One accepted button event; LED status becomes ON |
| T07 | Second button press | Press button again | LED status becomes OFF |
| T08 | Repeated toggles | Press/release 5–10 times with a pause between presses | LED alternates ON/OFF for each accepted press |
| T09 | Debounce | Click/press rapidly or simulate contact bounce | Edges inside the 200 ms debounce window are ignored |
| T10 | Sensor while toggling | Keep simulation running and press button between reports | Sensor reports continue while button events are handled |
| T11 | Serial output protection | Observe reports and button events near the same time | Each printed message remains readable and is not interleaved |
| T12 | Button idle | Do not press the button for 10 seconds | No button-event messages; LED retains its last state |
| T13 | Recovery after restart | Stop and restart simulation | Startup messages repeat; LED starts OFF; sensor reporting resumes |

### Test record template

Copy this table into your lab notes and mark each test only after you personally run it.

| Test ID | Actual result | Pass/Fail | Evidence screenshot |
|---|---|---|---|
| T01–T13 | Fill after testing | Fill after testing | Screenshot filename |

## 6. Troubleshooting

- **MPU6050 NOT FOUND:** verify SDA/SCL are not connected to XDA/XCL; check power and ground; try address `0x69` only if your scanner detects it.
- **No button event:** confirm button connects GPIO 4 to GND using opposite-side terminals; ensure `INPUT_PULLUP` and `FALLING` are unchanged.
- **LED does not light:** verify LED polarity and GPIO 2 connection through the 220 Ω resistor to the anode, with cathode to GND.
- **No library found:** install Adafruit MPU6050, Adafruit Unified Sensor and Adafruit BusIO.
- **Serial output unreadable:** select 115200 baud.

## 7. Code design notes

- `xQueueOverwrite()` is used only because the sensor queue length is exactly one; it keeps the latest sample.
- `xQueuePeek()` reads the latest sample without removing it from the queue.
- `xQueueSendFromISR()` is the interrupt-safe queue API. The ISR does not print to Serial, delay, or take a mutex.
- `portYIELD_FROM_ISR()` requests a task switch on ISR exit when a woken task should run.
- The mutex is used by normal tasks only, never inside the ISR.
- The button debounce is software-based and uses `micros()`.

## 8. Screenshots to add

Place your own actual Wokwi screenshots in `screenshots/`:

1. `01-circuit.png` — complete circuit
2. `02-startup-queue-mutex.png` — initialization and FreeRTOS objects
3. `03-sensor-reports.png` — MPU6050 readings
4. `04-button-led-on.png` — first press and LED ON
5. `05-button-led-off.png` — second press and LED OFF
6. `06-repeated-toggle.png` — multiple successful toggles

Do not use reference images from the internet as proof of your simulation.
