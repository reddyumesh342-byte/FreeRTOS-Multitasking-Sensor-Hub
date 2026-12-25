/*
  ALTRION WEEK 3 - STORAGE AND CONNECTIVITY
  ESP32 + DHT22 + FreeRTOS + LittleFS + MQTT

  Wiring:
    DHT22 VCC  -> ESP32 3V3
    DHT22 GND  -> ESP32 GND
    DHT22 DATA -> GPIO 15
    LED anode  -> GPIO 2 through 220 ohm resistor
    LED cathode -> GND

  Arduino libraries:
    DHTesp
    PubSubClient

  ESP32 Arduino core provides WiFi, FreeRTOS and LittleFS.
*/

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>
#include <FS.h>
#include <LittleFS.h>
#include <DHTesp.h>
#include <PubSubClient.h>

// -------------------- Configuration --------------------

static const char *WIFI_SSID = "Wokwi-GUEST";
static const char *WIFI_PASSWORD = "";

static const char *MQTT_HOST = "broker.emqx.io";
static const uint16_t MQTT_PORT = 1883;
static const char *MQTT_TOPIC = "umesh/esp32/sensor";

static const int DHT_PIN = 15;
static const int LED_PIN = 2;

static const char *LOG_FILE = "/sensor.csv";
static const char *OLD_LOG_FILE = "/sensor_old.csv";
static const char *PENDING_FILE = "/pending.csv";

static const size_t MAX_LOG_SIZE = 4096;
static const uint32_t SENSOR_INTERVAL_MS = 5000;
static const uint32_t WIFI_RETRY_MS = 10000;
static const uint32_t MQTT_RETRY_MS = 5000;

static const size_t MAX_PENDING_BYTES = 64 * 1024;

// -------------------- Global objects --------------------

DHTesp dht;
WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

QueueHandle_t sensorQueue = nullptr;
SemaphoreHandle_t fsMutex = nullptr;

struct SensorData {
  uint32_t timestamp;
  float temperature;
  float humidity;
};

// -------------------- Timestamp --------------------

uint32_t getTimestamp() {
  time_t now = time(nullptr);

  // Unix time after NTP synchronization; otherwise seconds since boot.
  if (now > 1700000000) {
    return static_cast<uint32_t>(now);
  }
  return millis() / 1000;
}

// -------------------- LittleFS --------------------

bool initializeLittleFS() {
  Serial.println("Mounting LittleFS...");

  // Requires a partition named "spiffs" in the ESP32 partition table.
  if (!LittleFS.begin(true, "/littlefs", 10, "spiffs")) {
    Serial.println("ERROR: LittleFS mount failed.");
    return false;
  }

  Serial.println("LittleFS mounted successfully.");

  if (!LittleFS.exists(LOG_FILE)) {
    File f = LittleFS.open(LOG_FILE, FILE_WRITE);
    if (!f) return false;
    f.println("Timestamp,Temperature,Humidity");
    f.close();
  }

  if (!LittleFS.exists(PENDING_FILE)) {
    File f = LittleFS.open(PENDING_FILE, FILE_WRITE);
    if (!f) return false;
    f.close();
  }

  return true;
}

void rotateLogFileLocked() {
  File f = LittleFS.open(LOG_FILE, FILE_READ);
  if (!f) return;

  size_t size = f.size();
  f.close();

  if (size < MAX_LOG_SIZE) return;

  Serial.println("Log file reached 4 KB; rotating.");

  LittleFS.remove(OLD_LOG_FILE);

  if (!LittleFS.rename(LOG_FILE, OLD_LOG_FILE)) {
    Serial.println("ERROR: Log rotation rename failed.");
    return;
  }

  File newFile = LittleFS.open(LOG_FILE, FILE_WRITE);
  if (!newFile) {
    Serial.println("ERROR: Cannot create new sensor log.");
    return;
  }

  newFile.println("Timestamp,Temperature,Humidity");
  newFile.close();

  Serial.println("Log rotation completed.");
}

bool appendRecordLocked(const char *path, const SensorData &data) {
  File f = LittleFS.open(path, FILE_APPEND);
  if (!f) return false;

  size_t written = f.printf(
    "%lu,%.2f,%.2f\n",
    static_cast<unsigned long>(data.timestamp),
    data.temperature,
    data.humidity
  );
  f.close();

  return written > 0;
}

void saveSensorData(const SensorData &data) {
  if (xSemaphoreTake(fsMutex, pdMS_TO_TICKS(2000)) != pdTRUE) {
    Serial.println("ERROR: Storage mutex timeout.");
    return;
  }

  rotateLogFileLocked();

  if (!appendRecordLocked(LOG_FILE, data)) {
    Serial.println("ERROR: Could not write sensor.csv.");
  } else {
    Serial.println("Saved reading to sensor.csv.");
  }

  // Save every reading to the pending queue. The MQTT task removes
  // the oldest record only after publish() reports success.
  File pending = LittleFS.open(PENDING_FILE, FILE_APPEND);
  if (!pending) {
    Serial.println("ERROR: Could not open pending.csv.");
  } else if (pending.size() >= MAX_PENDING_BYTES) {
    Serial.println("WARNING: Pending buffer limit reached; new record not buffered.");
    pending.close();
  } else {
    pending.printf(
      "%lu,%.2f,%.2f\n",
      static_cast<unsigned long>(data.timestamp),
      data.temperature,
      data.humidity
    );
    pending.close();
    Serial.println("Saved reading to offline buffer.");
  }

  xSemaphoreGive(fsMutex);
}

// -------------------- Sensor task --------------------

void sensorTask(void *parameter) {
  (void)parameter;
  Serial.println("Sensor task started.");

  for (;;) {
    TempAndHumidity reading = dht.getTempAndHumidity();

    if (!isnan(reading.temperature) && !isnan(reading.humidity)) {
      SensorData data;
      data.timestamp = getTimestamp();
      data.temperature = reading.temperature;
      data.humidity = reading.humidity;

      Serial.println("\n--- SENSOR READING ---");
      Serial.printf("Temperature: %.2f C\n", data.temperature);
      Serial.printf("Humidity: %.2f %%\n", data.humidity);
      Serial.printf("Timestamp: %lu\n",
                    static_cast<unsigned long>(data.timestamp));

      if (xQueueSend(sensorQueue, &data, pdMS_TO_TICKS(1000)) != pdPASS) {
        Serial.println("WARNING: Sensor queue full; reading was not queued.");
      }

      digitalWrite(LED_PIN, HIGH);
      vTaskDelay(pdMS_TO_TICKS(150));
      digitalWrite(LED_PIN, LOW);
    } else {
      Serial.println("DHT22 reading failed; check DATA wiring on GPIO 15.");
    }

    vTaskDelay(pdMS_TO_TICKS(SENSOR_INTERVAL_MS));
  }
}

// -------------------- Storage task --------------------

void storageTask(void *parameter) {
  (void)parameter;
  Serial.println("Storage task started.");

  SensorData data;

  for (;;) {
    if (xQueueReceive(sensorQueue, &data, portMAX_DELAY) == pdPASS) {
      saveSensorData(data);
    }
  }
}

// -------------------- Wi-Fi task --------------------

void wifiTask(void *parameter) {
  (void)parameter;
  Serial.println("Wi-Fi task started.");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  uint32_t lastAttempt = 0;
  bool timeConfigured = false;

  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      if (!timeConfigured) {
        Serial.print("Wi-Fi connected. IP: ");
        Serial.println(WiFi.localIP());

        // India Standard Time is UTC+5:30.
        configTime(19800, 0, "pool.ntp.org", "time.google.com");
        timeConfigured = true;
      }
    } else {
      timeConfigured = false;
      uint32_t now = millis();

      if (now - lastAttempt >= WIFI_RETRY_MS) {
        Serial.println("Wi-Fi disconnected; reconnecting...");
        WiFi.reconnect();
        lastAttempt = now;
      }
    }

    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

// -------------------- MQTT pending-buffer sender --------------------

bool publishOnePendingRecord() {
  if (!mqttClient.connected()) return false;

  if (xSemaphoreTake(fsMutex, pdMS_TO_TICKS(2000)) != pdTRUE) {
    return false;
  }

  File pending = LittleFS.open(PENDING_FILE, FILE_READ);
  if (!pending || pending.size() == 0) {
    if (pending) pending.close();
    xSemaphoreGive(fsMutex);
    return false;
  }

  String line = pending.readStringUntil('\n');
  String remaining = pending.readString();
  pending.close();
  line.trim();

  unsigned long timestamp = 0;
  float temperature = 0.0f;
  float humidity = 0.0f;

  int parsed = sscanf(line.c_str(), "%lu,%f,%f",
                      &timestamp, &temperature, &humidity);

  if (parsed != 3) {
    Serial.println("WARNING: Invalid pending record; discarding it.");
    File rewrite = LittleFS.open(PENDING_FILE, FILE_WRITE);
    if (rewrite) {
      rewrite.print(remaining);
      rewrite.close();
    }
    xSemaphoreGive(fsMutex);
    return false;
  }

  char payload[180];
  snprintf(payload, sizeof(payload),
           "{\"timestamp\":%lu,\"temperature\":%.2f,\"humidity\":%.2f}",
           timestamp, temperature, humidity);

  // PubSubClient uses QoS 0. A successful return means the packet was
  // accepted by the client library, not an end-to-end broker acknowledgement.
  bool published = mqttClient.publish(MQTT_TOPIC, payload);

  if (published) {
    File rewrite = LittleFS.open(PENDING_FILE, FILE_WRITE);
    if (rewrite) {
      rewrite.print(remaining);
      rewrite.close();
      Serial.print("MQTT published: ");
      Serial.println(payload);
    } else {
      Serial.println("ERROR: Could not rewrite pending.csv.");
    }
  } else {
    Serial.println("MQTT publish failed; keeping record in pending buffer.");
  }

  xSemaphoreGive(fsMutex);
  return published;
}

// -------------------- MQTT task --------------------

void mqttTask(void *parameter) {
  (void)parameter;
  Serial.println("MQTT task started.");

  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  mqttClient.setBufferSize(256);
  mqttClient.setKeepAlive(30);

  char clientId[40];
  snprintf(clientId, sizeof(clientId), "UmeshESP32_%llX",
           static_cast<unsigned long long>(ESP.getEfuseMac()));

  uint32_t lastAttempt = 0;

  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      if (!mqttClient.connected()) {
        uint32_t now = millis();

        if (now - lastAttempt >= MQTT_RETRY_MS) {
          Serial.print("Connecting to MQTT broker... ");

          if (mqttClient.connect(clientId)) {
            Serial.println("connected.");
          } else {
            Serial.print("failed, state=");
            Serial.println(mqttClient.state());
          }

          lastAttempt = now;
        }
      }

      if (mqttClient.connected()) {
        mqttClient.loop();

        // Drain a single oldest record per pass, allowing loop() to run
        // frequently and service MQTT keep-alive traffic.
        publishOnePendingRecord();
      }
    }

    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

// -------------------- Setup --------------------

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("====================================");
  Serial.println("ALTRION WEEK 3");
  Serial.println("STORAGE AND CONNECTIVITY");
  Serial.println("ESP32 + DHT22 + FreeRTOS + MQTT");
  Serial.println("====================================");

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  dht.setup(DHT_PIN, DHTesp::DHT22);
  Serial.println("DHT22 initialized.");

  if (!initializeLittleFS()) {
    Serial.println("STOP: Check the partition table and LittleFS setup.");
    while (true) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }

  sensorQueue = xQueueCreate(20, sizeof(SensorData));
  if (sensorQueue == nullptr) {
    Serial.println("ERROR: Could not create sensor queue.");
    while (true) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }

  fsMutex = xSemaphoreCreateMutex();
  if (fsMutex == nullptr) {
    Serial.println("ERROR: Could not create filesystem mutex.");
    while (true) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
  }

  BaseType_t ok;

  ok = xTaskCreatePinnedToCore(
    sensorTask, "SensorTask", 4096, nullptr, 2, nullptr, 1);
  if (ok != pdPASS) Serial.println("ERROR creating SensorTask.");

  ok = xTaskCreatePinnedToCore(
    storageTask, "StorageTask", 4096, nullptr, 2, nullptr, 1);
  if (ok != pdPASS) Serial.println("ERROR creating StorageTask.");

  ok = xTaskCreatePinnedToCore(
    wifiTask, "WiFiTask", 4096, nullptr, 2, nullptr, 0);
  if (ok != pdPASS) Serial.println("ERROR creating WiFiTask.");

  ok = xTaskCreatePinnedToCore(
    mqttTask, "MQTTTask", 6144, nullptr, 2, nullptr, 0);
  if (ok != pdPASS) Serial.println("ERROR creating MQTTTask.");

  Serial.println("Week 3 tasks started.");
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
