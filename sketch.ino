#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

const bool ENABLE_CLOUD = true;
const char WRITE_API_KEY[] = "PASTE_YOUR_WRITE_API_KEY";

const char WIFI_SSID[] = "Wokwi-GUEST";
const char WIFI_PASSWORD[] = "";

const char CLOUD_URL[] = "http://api.thingspeak.com/update";

// Sensor pins
const int LIGHT_PIN = 34;
const int TRIG_PIN = 5;
const int ECHO_PIN = 18;

// Output pins
const int STREET_LED = 25;
const int FREE_LED = 26;
const int OCCUPIED_LED = 27;

// Light thresholds are raw ADC counts
const int DARK_ON = 2500;
const int BRIGHT_OFF = 2000;

// Parking thresholds in centimetres.
const float OCCUPIED_AT = 50.0;
const float FREE_AT = 60.0;

LiquidCrystal_I2C lcd(0x27, 16, 2);

struct Reading {
  int lightADC;
  float distance;
  bool lampOn;
  int parking;  // -1 UNKNOWN, 0 FREE, 1 OCCUPIED
  unsigned long uptime;
};

QueueHandle_t latestReading;

bool lampOn = false;
bool lightInitialized = false;
int parking = -1;

const char* parkingName(int value) {
  if (value < 0) return "UNKNOWN";
  return value == 1 ? "OCCUPIED" : "FREE";
}

// Returns -1 if no valid distance is available.
float readDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long echo = pulseIn(ECHO_PIN, HIGH, 30000UL);

  if (echo == 0) return -1.0;

  float cm = echo / 58.0;

  if (cm < 2.0 || cm > 400.5) return -1.0;

  return cm;
}

// Pad each LCD row to remove leftover characters.
void showRow(int row, const char* text) {
  char padded[17];
  snprintf(padded, sizeof(padded), "%-16.16s", text);

  lcd.setCursor(0, row);
  lcd.print(padded);
}

void cloudTask(void*) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);

  uint32_t lastConnect = millis();
  uint32_t lastUpload = millis();

  while (true) {
    uint32_t now = millis();

    if (WiFi.status() != WL_CONNECTED) {
      if (now - lastConnect >= 15000UL) {
        Serial.println(
          "[CLOUD] Wi-Fi retry; local control continues."
        );

        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);
        lastConnect = now;
      }
    } else if (now - lastUpload >= 20000UL) {
      Reading r;

      if (xQueuePeek(latestReading, &r, 0) == pdTRUE) {
        lastUpload = now;

        String body = String("api_key=") + WRITE_API_KEY;
        body += "&field1=" + String(r.lightADC);
        body += "&field2=" + String(r.distance, 1);
        body += "&field3=" + String(r.lampOn ? 1 : 0);
        body += "&field4=" + String(r.parking);
        body += "&field5=" + String(r.distance >= 0 ? 1 : 0);
        body += "&field6=" + String(r.uptime);

        WiFiClient client;
        HTTPClient http;

        http.setConnectTimeout(4000);
        http.setTimeout(4000);

        if (http.begin(client, CLOUD_URL)) {
          http.addHeader(
            "Content-Type",
            "application/x-www-form-urlencoded"
          );

          int code = http.POST(body);
          String reply = code > 0 ? http.getString() : "";
          reply.trim();

          if (code == 200 && reply.toInt() > 0) {
            Serial.printf(
              "[CLOUD] Saved entry %s, snapshot t=%lus\n",
              reply.c_str(),
              r.uptime
            );
          } else {
            Serial.printf(
              "[CLOUD] Upload failed: HTTP=%d, reply=%s\n",
              code,
              reply.c_str()
            );
          }

          http.end();
        } else {
          Serial.println(
            "[CLOUD] Could not initialize HTTP request."
          );
        }
      }
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(LIGHT_PIN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(LIGHT_PIN, ADC_11db);

  pinMode(TRIG_PIN, OUTPUT);
  digitalWrite(TRIG_PIN, LOW);
  pinMode(ECHO_PIN, INPUT);

  pinMode(STREET_LED, OUTPUT);
  pinMode(FREE_LED, OUTPUT);
  pinMode(OCCUPIED_LED, OUTPUT);

  digitalWrite(STREET_LED, LOW);
  digitalWrite(FREE_LED, LOW);
  digitalWrite(OCCUPIED_LED, LOW);

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

  showRow(0, "MINI SMART CITY");
  showRow(1, "Starting...");

  latestReading = xQueueCreate(1, sizeof(Reading));

  if (latestReading == nullptr) {
    Serial.println("ERROR: telemetry queue allocation failed.");
    showRow(1, "QUEUE ERROR");

    while (true) delay(1000);
  }

  bool keyConfigured =
    strlen(WRITE_API_KEY) > 0 &&
    strcmp(WRITE_API_KEY, "PASTE_YOUR_WRITE_API_KEY") != 0;

  if (ENABLE_CLOUD && keyConfigured) {
    BaseType_t result = xTaskCreate(
      cloudTask,
      "cloud",
      8192,
      nullptr,
      1,
      nullptr
    );

    if (result != pdPASS) {
      Serial.println(
        "ERROR: cloud task failed; local mode remains active."
      );
    }
  } else {
    Serial.println(
      "LOCAL MODE. Cloud disabled or key not configured."
    );
  }
}

void loop() {
  static uint32_t lastSample = 0;
  static uint32_t lastLog = 0;

  uint32_t now = millis();

  if (now - lastSample < 250UL) {
    delay(1);
    return;
  }

  lastSample = now;

  int light = analogRead(LIGHT_PIN);
  float distance = readDistance();

  // Streetlight decision with hysteresis.
  if (!lightInitialized) {
    lampOn = light >= (DARK_ON + BRIGHT_OFF) / 2;
    lightInitialized = true;
  } else if (light >= DARK_ON) {
    lampOn = true;
  } else if (light <= BRIGHT_OFF) {
    lampOn = false;
  }

  // Parking decision with hysteresis and fault handling.
  if (distance < 0) {
    parking = -1;
  } else if (parking < 0) {
    parking = distance <= 55.0 ? 1 : 0;
  } else if (distance <= OCCUPIED_AT) {
    parking = 1;
  } else if (distance >= FREE_AT) {
    parking = 0;
  }

  digitalWrite(STREET_LED, lampOn ? HIGH : LOW);
  digitalWrite(FREE_LED, parking == 0 ? HIGH : LOW);
  digitalWrite(OCCUPIED_LED, parking == 1 ? HIGH : LOW);

  char line[17];

  snprintf(
    line,
    sizeof(line),
    "LAMP:%s A:%d",
    lampOn ? "ON" : "OFF",
    light
  );
  showRow(0, line);

  snprintf(
    line,
    sizeof(line),
    "PARK:%s",
    parkingName(parking)
  );
  showRow(1, line);

  Reading r{
    light,
    distance,
    lampOn,
    parking,
    millis() / 1000UL
  };

  xQueueOverwrite(latestReading, &r);

  if (now - lastLog >= 1000UL) {
    lastLog = now;

    Serial.printf(
      "t=%lus ADC=%d distance=%.1fcm lamp=%s parking=%s WiFi=%s\n",
      r.uptime,
      light,
      distance,
      lampOn ? "ON" : "OFF",
      parkingName(parking),
      WiFi.status() == WL_CONNECTED ? "UP" : "DOWN"
    );
  }
}