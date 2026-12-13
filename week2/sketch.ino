#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

// WEEK 2: QUEUES, MUTEXES AND INTERRUPTS

#define SDA_PIN 21
#define SCL_PIN 22
#define LED_PIN 2
#define BUTTON_PIN 4

#define SENSOR_PERIOD_MS 500
#define SERIAL_PERIOD_MS 1000
#define DEBOUNCE_US 200000UL

Adafruit_MPU6050 mpu;

typedef struct {
  float temperature;
  float accelX;
  float accelY;
  float accelZ;
  unsigned long sampleCount;
  unsigned long timestamp;
} SensorData;

QueueHandle_t sensorQueue = nullptr;
QueueHandle_t buttonQueue = nullptr;
SemaphoreHandle_t serialMutex = nullptr;

TaskHandle_t sensorHandle = nullptr;
TaskHandle_t serialHandle = nullptr;
TaskHandle_t controlHandle = nullptr;

volatile unsigned long lastInterruptTime = 0;

void sensorTask(void *parameter) {
  TickType_t lastWake = xTaskGetTickCount();
  unsigned long count = 0;

  for (;;) {
    SensorData data;
    sensors_event_t accel, gyro, temp;

    mpu.getEvent(&accel, &gyro, &temp);

    data.temperature = temp.temperature;
    data.accelX = accel.acceleration.x;
    data.accelY = accel.acceleration.y;
    data.accelZ = accel.acceleration.z;
    data.sampleCount = ++count;
    data.timestamp = millis();

    // IMPORTANT: sensorQueue was created with length 1. For a one-item
    // queue, xQueueOverwrite() replaces an unread old sample with this newest
    // reading. This is appropriate for live telemetry where the latest value
    // matters more than processing every historical sample.
    xQueueOverwrite(sensorQueue, &data);

    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
  }
}

void serialTask(void *parameter) {
  TickType_t lastWake = xTaskGetTickCount();
  SensorData receivedData;

  for (;;) {
    // xQueuePeek() copies the latest sample but leaves it in the queue.
    // The zero wait means this task never blocks here; if no sample exists
    // yet, it simply skips this report cycle.
    if (xQueuePeek(sensorQueue, &receivedData, 0) == pdPASS) {
      // The mutex is a task-level lock around the complete Serial message.
      // portMAX_DELAY means wait until another task releases the mutex.
      if (xSemaphoreTake(serialMutex, portMAX_DELAY) == pdTRUE) {
        Serial.println();
        Serial.println("================================");
        Serial.println("FREERTOS SENSOR HUB - WEEK 2");
        Serial.println("================================");

        Serial.print("Temperature: ");
        Serial.print(receivedData.temperature);
        Serial.println(" C");

        Serial.print("Acceleration X: ");
        Serial.println(receivedData.accelX);
        Serial.print("Acceleration Y: ");
        Serial.println(receivedData.accelY);
        Serial.print("Acceleration Z: ");
        Serial.println(receivedData.accelZ);

        Serial.print("Sensor samples: ");
        Serial.println(receivedData.sampleCount);
        Serial.print("Data age: ");
        Serial.print(millis() - receivedData.timestamp);
        Serial.println(" ms");

        Serial.println("--------------------------------");
        Serial.println("QUEUE: Sensor data received");
        Serial.println("MUTEX: Serial access protected");
        Serial.println("================================");

        xSemaphoreGive(serialMutex);
      }
    }

    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SERIAL_PERIOD_MS));
  }
}

void controlTask(void *parameter) {
  bool ledState = false;
  uint32_t buttonEvent;

  for (;;) {
    // Wait indefinitely for an event posted by the GPIO ISR. This keeps the
    // control task asleep until a real button press arrives.
    if (xQueueReceive(buttonQueue, &buttonEvent, portMAX_DELAY) == pdPASS) {
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState ? HIGH : LOW);

      if (xSemaphoreTake(serialMutex, portMAX_DELAY) == pdTRUE) {
        Serial.println();
        Serial.println("----- BUTTON EVENT -----");
        Serial.println("GPIO 4 interrupt received!");
        Serial.print("LED STATUS: ");
        Serial.println(ledState ? "ON" : "OFF");
        Serial.println("------------------------");
        xSemaphoreGive(serialMutex);
      }
    }
  }
}

// ISR runs in interrupt context: keep it short. Do not call Serial, delay(),
// or take a normal mutex here. IRAM_ATTR places the handler in instruction
// RAM for ESP32 interrupt execution.
void IRAM_ATTR buttonISR() {
  unsigned long currentTime = micros();

  // Mechanical buttons can produce several rapid edges ("bounce"). Ignore
  // edges that arrive within the debounce window. Unsigned subtraction also
  // behaves correctly when micros() wraps around.
  if ((currentTime - lastInterruptTime) >= DEBOUNCE_US) {
    lastInterruptTime = currentTime;

    uint32_t event = 1;
    BaseType_t higherPriorityTaskWoken = pdFALSE;

    if (buttonQueue != nullptr) {
      // ISR-safe queue API: never use xQueueSend() from an interrupt.
      // The final argument tells FreeRTOS whether a higher-priority task was
      // unblocked and may need to run immediately after the ISR.
      xQueueSendFromISR(buttonQueue, &event, &higherPriorityTaskWoken);
    }

    // Request a context switch on ISR exit when the queue woke a task that
    // should run now. The Control Task then performs the LED toggle.
    if (higherPriorityTaskWoken == pdTRUE) {
      portYIELD_FROM_ISR();
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  Wire.begin(SDA_PIN, SCL_PIN);

  Serial.println();
  Serial.println("================================");
  Serial.println("WEEK 2 FREERTOS SENSOR HUB");
  Serial.println("ESP32 SYSTEM STARTING");
  Serial.println("================================");

  if (!mpu.begin(0x68, &Wire)) {
    Serial.println("ERROR: MPU6050 NOT FOUND!");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("MPU6050 INITIALIZED!");

  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  // One slot is intentional: live sensor telemetry should report the newest
  // reading, not build up a backlog of stale readings.
  sensorQueue = xQueueCreate(1, sizeof(SensorData));
  buttonQueue = xQueueCreate(10, sizeof(uint32_t));
  serialMutex = xSemaphoreCreateMutex();

  if (sensorQueue == nullptr || buttonQueue == nullptr || serialMutex == nullptr) {
    Serial.println("ERROR: QUEUE/MUTEX CREATION FAILED!");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("SENSOR QUEUE CREATED!");
  Serial.println("BUTTON QUEUE CREATED!");
  Serial.println("SERIAL MUTEX CREATED!");

  BaseType_t sensorResult = xTaskCreatePinnedToCore(
    sensorTask, "Sensor Task", 4096, nullptr, 3, &sensorHandle, 1
  );

  BaseType_t serialResult = xTaskCreatePinnedToCore(
    serialTask, "Serial Task", 4096, nullptr, 2, &serialHandle, 1
  );

  BaseType_t controlResult = xTaskCreatePinnedToCore(
    controlTask, "Control Task", 3072, nullptr, 2, &controlHandle, 1
  );

  if (sensorResult == pdPASS && serialResult == pdPASS && controlResult == pdPASS) {
    Serial.println("ALL THREE TASKS CREATED!");
  } else {
    Serial.println("ERROR: TASK CREATION FAILED!");
  }

  // INPUT_PULLUP keeps the idle pin HIGH. Pressing the button connects GPIO4
  // to GND, creating a HIGH-to-LOW (FALLING) edge.
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), buttonISR, FALLING);

  Serial.println("GPIO 4 INTERRUPT ENABLED!");
  Serial.println("PRESS BUTTON TO TOGGLE LED.");
  Serial.println("WEEK 2 SYSTEM READY!");
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
