#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <DHT.h>

// Enter local credentials here before uploading. Do not commit real credentials.
const char* WIFI_SSID = "";
const char* WIFI_PASS = "";
const char* TG_TOKEN = "";
const char* TG_CHAT_ID = "";
const char* DEVICE_NAME = "LPG Detector";

const uint8_t PIN_MQ = A0;
const uint8_t PIN_DHT = D5;
const uint8_t PIN_BUZZER = D6;
const uint8_t PIN_BUTTON = D7;
const unsigned long WARMUP_MS = 180000UL;
const int CAL_SAMPLES = 60;
const float WARN_DELTA = 40.0;
const float DANGER_DELTA = 120.0;
const int HOLD_S = 10;
const float T_REF = 25.0;
const float H_REF = 60.0;
const float K_T = 0.004;
const float K_H = 0.002;

DHT dht(PIN_DHT, DHT22);
float tempC = T_REF;
float hum = H_REF;
float baseline = 0.0;
float calSum = 0.0;
int calCount = 0;
int warnCount = 0;
int dangerCount = 0;
int rawNow = 0;
int level = 0;
bool ready = false;
bool acked = false;
bool buttonStable = HIGH;
bool buttonLast = HIGH;
unsigned long lastSample = 0;
unsigned long lastDht = 0;
unsigned long buttonChangedAt = 0;

int readMq() {
  long sum = 0;
  for (int i = 0; i < 10; ++i) {
    sum += analogRead(PIN_MQ);
    delay(2);
  }
  return sum / 10;
}

float compensate(float raw) {
  float factor = 1.0 + K_T * (tempC - T_REF) + K_H * (hum - H_REF);
  return raw / (factor < 0.5 ? 0.5 : factor);
}

void readDht(unsigned long now) {
  if (now - lastDht < 2000UL) return;
  lastDht = now;
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t) && !isnan(h)) {
    tempC = t;
    hum = h;
  }
}

String jsonEscape(const String& text) {
  String escaped;
  escaped.reserve(text.length() + 8);
  for (unsigned int i = 0; i < text.length(); ++i) {
    char c = text[i];
    if (c == '"' || c == '\\') {
      escaped += '\\';
      escaped += c;
    } else if (c == '\n') {
      escaped += F("\\n");
    } else if (c == '\r') {
      escaped += F("\\r");
    } else if (c == '\t') {
      escaped += F("\\t");
    } else if ((uint8_t)c < 0x20) {
      escaped += ' ';
    } else {
      escaped += c;
    }
  }
  return escaped;
}

void sendTelegram(const String& text) {
  if (WiFi.status() != WL_CONNECTED || TG_TOKEN[0] == '\0' ||
      TG_CHAT_ID[0] == '\0') return;

  WiFiClientSecure client;
  // Prototype convenience only: use certificate validation in a production device.
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(5000);
  String url = String(F("https://api.telegram.org/bot")) + TG_TOKEN +
               F("/sendMessage");
  if (!http.begin(client, url)) return;
  http.addHeader(F("Content-Type"), F("application/json"));
  String payload = String(F("{\"chat_id\":\"")) + jsonEscape(TG_CHAT_ID) +
                   F("\",\"text\":\"") + jsonEscape(text) + F("\"}");
  http.POST(payload);
  http.end();
}

void sendAlert() {
  String info = String(F("\nReading ")) + rawNow + F(", normal ") +
                String(baseline, 0) + F(", ") + String(tempC, 1) +
                F(" C, ") + String(hum, 0) + F("% RH");
  if (level == 2) {
    sendTelegram(String(F("DANGER: LPG level HIGH at ")) + DEVICE_NAME +
                 F(".\nNo flames or switches. Open windows, close the "
                   "regulator if safe, and leave the area. LPG emergency: "
                   "1906.") + info);
  } else {
    sendTelegram(String(F("WARNING: possible LPG leak at ")) + DEVICE_NAME +
                 F(".\nCheck the regulator, hose and stove.") + info);
  }
}

void handleButton(unsigned long now) {
  bool reading = digitalRead(PIN_BUTTON);
  if (reading != buttonLast) {
    buttonLast = reading;
    buttonChangedAt = now;
  }
  if (now - buttonChangedAt < 30UL || reading == buttonStable) return;
  buttonStable = reading;
  if (buttonStable == LOW && level > 0) acked = true;
}

void updateBuzzer(unsigned long now) {
  bool on = false;
  if (!acked && level == 2) on = true;
  if (!acked && level == 1) on = (now % 1000UL) < 200UL;
  digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
}

void evaluateSample(unsigned long now) {
  rawNow = readMq();
  float value = compensate(rawNow);
  if (now < WARMUP_MS) return;

  if (!ready) {
    calSum += value;
    if (++calCount >= CAL_SAMPLES) {
      baseline = calSum / calCount;
      ready = true;
    }
    return;
  }

  float delta = value - baseline;
  warnCount = delta >= WARN_DELTA ? warnCount + 1 : 0;
  dangerCount = delta >= DANGER_DELTA ? dangerCount + 1 : 0;
  int target = 0;
  if (warnCount >= HOLD_S) target = 1;
  if (dangerCount >= HOLD_S) target = 2;

  if (target > level) {
    level = target;
    acked = false;
    updateBuzzer(now);
    sendAlert();
  } else if (level > 0 && delta < WARN_DELTA / 2.0) {
    level = 0;
    acked = false;
  }
}

void setup() {
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_BUZZER, LOW);
  dht.begin();
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
}

void loop() {
  unsigned long now = millis();
  handleButton(now);
  readDht(now);
  if (now - lastSample >= 1000UL) {
    lastSample = now;
    evaluateSample(now);
  }
  updateBuzzer(now);
  yield();
}
