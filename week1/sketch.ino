#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

// Multitasking Sensor Hub - Week 1
#define SDA_PIN 21
#define SCL_PIN 22
#define LED_PIN 2

#define SENSOR_PERIOD_MS 500
#define LED_PERIOD_MS 250
#define SERIAL_PERIOD_MS 1000

Adafruit_MPU6050 mpu;

// Shared sensor values
float temperature = 0.0f;
float accelX = 0.0f, accelY = 0.0f, accelZ = 0.0f;
unsigned long sensorCount = 0;
unsigned long sensorTimestamp = 0;

// Timing values (microseconds)
unsigned long sensorInterval = 0;
unsigned long ledInterval = 0;
unsigned long serialInterval = 0;
unsigned long sensorExecutionTime = 0;
unsigned long ledExecutionTime = 0;
unsigned long serialExecutionTime = 0;

// Protect shared values between tasks
portMUX_TYPE dataMux = portMUX_INITIALIZER_UNLOCKED;

TaskHandle_t sensorHandle = nullptr;
TaskHandle_t ledHandle = nullptr;
TaskHandle_t serialHandle = nullptr;

// Task 1: Read MPU6050 every 500 ms (priority 3)
void sensorTask(void *parameter) {
  TickType_t lastWake = xTaskGetTickCount();
  unsigned long previousStart = 0;

  for (;;) {
    const unsigned long taskStart = micros();

    if (previousStart != 0) {
      const unsigned long interval = taskStart - previousStart;
      portENTER_CRITICAL(&dataMux);
      sensorInterval = interval;
      portEXIT_CRITICAL(&dataMux);
    }
    previousStart = taskStart;

    sensors_event_t accel, gyro, temp;
    mpu.getEvent(&accel, &gyro, &temp);

    portENTER_CRITICAL(&dataMux);
    temperature = temp.temperature;
    accelX = accel.acceleration.x;
    accelY = accel.acceleration.y;
    accelZ = accel.acceleration.z;
    sensorTimestamp = millis();
    sensorCount++;
    portEXIT_CRITICAL(&dataMux);

    const unsigned long execution = micros() - taskStart;
    portENTER_CRITICAL(&dataMux);
    sensorExecutionTime = execution;
    portEXIT_CRITICAL(&dataMux);

    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
  }
}

// Task 2: Toggle heartbeat LED every 250 ms (priority 1)
void ledTask(void *parameter) {
  TickType_t lastWake = xTaskGetTickCount();
  unsigned long previousStart = 0;
  bool ledState = false;

  for (;;) {
    const unsigned long taskStart = micros();

    if (previousStart != 0) {
      const unsigned long interval = taskStart - previousStart;
      portENTER_CRITICAL(&dataMux);
      ledInterval = interval;
      portEXIT_CRITICAL(&dataMux);
    }
    previousStart = taskStart;

    ledState = !ledState;
    digitalWrite(LED_PIN, ledState);

    const unsigned long execution = micros() - taskStart;
    portENTER_CRITICAL(&dataMux);
    ledExecutionTime = execution;
    portEXIT_CRITICAL(&dataMux);

    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(LED_PERIOD_MS));
  }
}

// Task 3: Report sensor data and timing every 1000 ms (priority 2)
void serialTask(void *parameter) {
  TickType_t lastWake = xTaskGetTickCount();
  unsigned long previousStart = 0;

  for (;;) {
    const unsigned long taskStart = micros();

    if (previousStart != 0) {
      const unsigned long interval = taskStart - previousStart;
      portENTER_CRITICAL(&dataMux);
      serialInterval = interval;
      portEXIT_CRITICAL(&dataMux);
    }
    previousStart = taskStart;

    float t, x, y, z;
    unsigned long count, timestamp;
    unsigned long sInterval, lInterval, rInterval;
    unsigned long sExecution, lExecution, rExecution;

    portENTER_CRITICAL(&dataMux);
    t = temperature;
    x = accelX; y = accelY; z = accelZ;
    count = sensorCount;
    timestamp = sensorTimestamp;
    sInterval = sensorInterval;
    lInterval = ledInterval;
    rInterval = serialInterval;
    sExecution = sensorExecutionTime;
    lExecution = ledExecutionTime;
    rExecution = serialExecutionTime;
    portEXIT_CRITICAL(&dataMux);

    Serial.println("\n================================");
    Serial.println("FREERTOS SENSOR HUB REPORT");
    Serial.println("================================");
    Serial.print("Temperature: "); Serial.print(t); Serial.println(" C");
    Serial.print("Acceleration X: "); Serial.println(x);
    Serial.print("Acceleration Y: "); Serial.println(y);
    Serial.print("Acceleration Z: "); Serial.println(z);
    Serial.print("Sensor samples: "); Serial.println(count);
    Serial.print("Sensor data age: ");
    Serial.print(timestamp == 0 ? 0 : millis() - timestamp);
    Serial.println(" ms");

    Serial.println("\n--- ACTUAL TASK TIMING ---");
    Serial.print("Sensor interval: "); Serial.print(sInterval); Serial.println(" us");
    Serial.print("LED interval: "); Serial.print(lInterval); Serial.println(" us");
    Serial.print("Serial interval: "); Serial.print(rInterval); Serial.println(" us");

    Serial.println("\n--- TASK EXECUTION TIME ---");
    Serial.print("Sensor execution: "); Serial.print(sExecution); Serial.println(" us");
    Serial.print("LED execution: "); Serial.print(lExecution); Serial.println(" us");
    Serial.print("Serial execution: "); Serial.print(rExecution); Serial.println(" us");

    // Include this report's own execution time in the next report.
    const unsigned long execution = micros() - taskStart;
    portENTER_CRITICAL(&dataMux);
    serialExecutionTime = execution;
    portEXIT_CRITICAL(&dataMux);

    Serial.println("================================");
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SERIAL_PERIOD_MS));
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Wire.begin(SDA_PIN, SCL_PIN);

  Serial.println("\n================================");
  Serial.println("FREERTOS MULTITASKING SENSOR HUB");
  Serial.println("ESP32 SYSTEM STARTING...");
  Serial.println("================================");

  if (!mpu.begin(0x68, &Wire)) {
    Serial.println("MPU6050 NOT FOUND - check 3V3, GND, SDA=21, SCL=22");
    while (true) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }

  Serial.println("MPU6050 INITIALIZED!");

  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  BaseType_t sensorResult = xTaskCreatePinnedToCore(
    sensorTask, "Sensor Task", 4096, nullptr, 3, &sensorHandle, 1);

  BaseType_t ledResult = xTaskCreatePinnedToCore(
    ledTask, "LED Task", 2048, nullptr, 1, &ledHandle, 1);

  BaseType_t serialResult = xTaskCreatePinnedToCore(
    serialTask, "Serial Task", 4096, nullptr, 2, &serialHandle, 1);

  if (sensorResult == pdPASS && ledResult == pdPASS && serialResult == pdPASS) {
    Serial.println("ALL THREE TASKS CREATED!");
  } else {
    Serial.println("TASK CREATION FAILED!");
  }
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
