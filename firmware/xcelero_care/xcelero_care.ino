/*
  XCELERO CARE - stress-related IBS monitoring prototype (ESP32)

  Sensors : MAX30102 (heart rate, I2C: SDA=21, SCL=22)
            DS18B20  (temperature, 1-Wire: GPIO17, 4.7k pull-up to 3.3V)
  Cloud   : ThingSpeak  (field1 = temperature, field2 = average BPM)
  Alerts  : WhatsApp via CallMeBot

  Alert rules:
    - HR   : average BPM rises >= 23 BPM above the user's own resting baseline
    - Temp : temperature >= TEMP_ALERT_C
  Libraries: SparkFun MAX3010x, OneWire, DallasTemperature, ThingSpeak, UrlEncode
*/

#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ThingSpeak.h>
#include <UrlEncode.h>
#include "MAX30105.h"
#include "heartRate.h"
#if __has_include("secrets.h")
  #include "secrets.h"
#else
  #error "Missing secrets.h - copy secrets.example.h to secrets.h (same folder) and fill in your values."
#endif

// ---------------- Settings ----------------
constexpr uint8_t  ONE_WIRE_PIN        = 17;
constexpr uint32_t UPLOAD_INTERVAL_MS  = 20000;   // ThingSpeak free tier: >= 15 s
constexpr uint32_t ALERT_COOLDOWN_MS   = 300000;  // 5 min between WhatsApp alerts
constexpr uint32_t WIFI_TIMEOUT_MS     = 20000;
constexpr uint32_t TEMP_READ_EVERY_MS  = 2000;

constexpr long     FINGER_THRESHOLD    = 50000;   // IR value below this = no finger
constexpr float    TEMP_OFFSET_C       = 0.0f;    // calibration vs. a reference thermometer
constexpr float    TEMP_ALERT_C        = 37.5f;   // skin temperature: calibrate offset/threshold
constexpr int      HR_RISE_ALERT_BPM   = 23;
constexpr int      BASELINE_BEATS      = 60;

// ---------------- State ----------------
MAX30105 particleSensor;
OneWire oneWire(ONE_WIRE_PIN);
DallasTemperature tempSensor(&oneWire);
WiFiClient client;

constexpr byte RATE_SIZE = 4;
byte rates[RATE_SIZE];
byte rateSpot = 0;
byte validBeats = 0;
long lastBeat = 0;
int beatAvg = 0;

long baselineSum = 0;
int baselineCount = 0;
float baselineBpm = 0;

float temperatureC = NAN;
bool tempPending = false;
uint32_t tempRequestedAt = 0, lastTempRead = 0;

uint32_t lastUpload = 0, lastAlert = 0;
bool alertEverSent = false;

// ---------------- Helpers ----------------
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.print("Connecting to WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_TIMEOUT_MS) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(WiFi.status() == WL_CONNECTED ? " connected" : " FAILED (will retry)");
}

bool sendWhatsApp(const String &text) {
  String url = String("https://api.callmebot.com/whatsapp.php?phone=") + WHATSAPP_PHONE +
               "&apikey=" + WHATSAPP_API_KEY + "&text=" + urlEncode(text);
  HTTPClient http;
  http.begin(url);
  int code = http.GET();
  http.end();
  Serial.printf("WhatsApp HTTP code: %d\n", code);
  return code == 200;
}

void resetHeartRate() {
  validBeats = 0;
  rateSpot = 0;
  beatAvg = 0;
  lastBeat = 0;
  memset(rates, 0, sizeof(rates));
}

void updateHeartRate() {
  long ir = particleSensor.getIR();

  if (ir < FINGER_THRESHOLD) {
    if (validBeats > 0) resetHeartRate();
    return;
  }

  if (checkForBeat(ir)) {
    long now = millis();
    long delta = now - lastBeat;
    lastBeat = now;
    if (delta <= 0 || delta > 3000) return;

    float bpm = 60000.0f / delta;
    if (bpm > 20 && bpm < 255) {
      rates[rateSpot++] = (byte)bpm;
      rateSpot %= RATE_SIZE;
      if (validBeats < RATE_SIZE) validBeats++;

      if (validBeats >= RATE_SIZE) {
        int sum = 0;
        for (byte i = 0; i < RATE_SIZE; i++) sum += rates[i];
        beatAvg = sum / RATE_SIZE;

        if (baselineCount < BASELINE_BEATS) {
          baselineSum += beatAvg;
          baselineCount++;
          if (baselineCount == BASELINE_BEATS) {
            baselineBpm = (float)baselineSum / baselineCount;
            Serial.printf("Resting baseline learned: %.1f BPM\n", baselineBpm);
          }
        }
      }
    }
  }
}

// DS18B20 read without blocking beat detection
void updateTemperature() {
  uint32_t now = millis();
  if (!tempPending && now - lastTempRead >= TEMP_READ_EVERY_MS) {
    tempSensor.requestTemperatures();
    tempPending = true;
    tempRequestedAt = now;
  } else if (tempPending && now - tempRequestedAt >= 800) {
    float t = tempSensor.getTempCByIndex(0);
    tempPending = false;
    lastTempRead = now;
    temperatureC = (t == DEVICE_DISCONNECTED_C) ? NAN : t + TEMP_OFFSET_C;
  }
}

void uploadToThingSpeak() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (!isnan(temperatureC) ) ThingSpeak.setField(1, temperatureC);
  if (beatAvg > 0) ThingSpeak.setField(2, beatAvg);
  int code = ThingSpeak.writeFields(THINGSPEAK_CHANNEL, THINGSPEAK_WRITE_KEY);
  Serial.printf("ThingSpeak HTTP code: %d %s\n", code, code == 200 ? "(ok)" : "(error)");
}

void checkAlerts() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (alertEverSent && millis() - lastAlert < ALERT_COOLDOWN_MS) return;

  bool hrHigh   = baselineBpm > 0 && beatAvg > 0 && beatAvg >= baselineBpm + HR_RISE_ALERT_BPM;
  bool tempHigh = !isnan(temperatureC) && temperatureC >= TEMP_ALERT_C;
  if (!hrHigh && !tempHigh) return;

  String msg = "Xcelero Care alert\n";
  if (hrHigh)   msg += "Heart rate: " + String(beatAvg) + " BPM (resting ~" + String((int)baselineBpm) + ")\n";
  if (tempHigh) msg += "Temperature: " + String(temperatureC, 1) + " C\n";
  msg += "\nThis may be a sign of stress. Take a moment to breathe slowly, "
         "take a short break, and drink some water. This is a monitoring "
         "prototype, not a medical diagnosis.";

  if (sendWhatsApp(msg)) {
    lastAlert = millis();
    alertEverSent = true;
  }
}

// ---------------- Arduino ----------------
void setup() {
  Serial.begin(115200);
  Serial.println("Xcelero Care starting...");

  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("MAX30102 not found. Check wiring/power.");
    while (1) delay(1000);
  }
  particleSensor.setup();
  particleSensor.setPulseAmplitudeRed(0x0A);
  particleSensor.setPulseAmplitudeGreen(0);

  tempSensor.begin();
  tempSensor.setWaitForConversion(false);

  connectWiFi();
  ThingSpeak.begin(client);
}

void loop() {
  updateHeartRate();
  updateTemperature();

  uint32_t now = millis();
  if (now - lastUpload >= UPLOAD_INTERVAL_MS) {
    lastUpload = now;
    connectWiFi();

    Serial.printf("Temp: %.2f C | Avg BPM: %d%s\n", temperatureC, beatAvg,
                  particleSensor.getIR() < FINGER_THRESHOLD ? " (no finger)" : "");
    uploadToThingSpeak();
    checkAlerts();
  }
}
