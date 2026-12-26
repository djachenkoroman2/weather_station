#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>

// ---- Точка доступа (AP) ----
const char* AP_SSID = "WeatherStation";
const char* AP_PASSWORD = "weather1234";
const IPAddress AP_IP(192, 168, 4, 1);
const IPAddress AP_GATEWAY(192, 168, 4, 1);
const IPAddress AP_SUBNET(255, 255, 255, 0);

// ---- Пины датчиков ----
const int PIN_WIND_DIRECTION = 35;   // PR-3000-FXJT-I20 (флюгер)
const int PIN_WIND_SPEED = 34;       // PR-3000-FSJT-I20 (анемометр)
const int PIN_SOLAR_RADIATION = 36;  // KTS-300AL-RA-I20 (пиранометр)
const int PIN_RAIN_GAUGE = 14;       // MISOL WH-SP-RG (осадкомер)

const int SHT20_SDA_PIN = 21;        // I2C SDA
const int SHT20_SCL_PIN = 22;        // I2C SCL

const uint8_t SHT20_ADDR = 0x40;
const uint8_t SHT20_CMD_TEMP_NO_HOLD = 0xF3;
const uint8_t SHT20_CMD_HUMI_NO_HOLD = 0xF5;
const uint8_t SHT20_CMD_SOFT_RESET = 0xFE;

// ---- Параметры измерений ----
const float R_LOAD = 150.0;
const float ADC_MAX_VOLTAGE = 3.1;
const int ADC_MAX_RAW = 4095;
const unsigned long SENSOR_READ_INTERVAL_MS = 2000;
const unsigned long SHT20_CONVERSION_DELAY_MS = 90;
const int NUM_SAMPLES = 16;
const float MM_PER_TIP = 0.3;

const char* const DIRECTIONS[8] = {
  "N", "NE", "E", "SE", "S", "SW", "W", "NW"
};

// ---- Кэшированное состояние датчиков (заполняется в loop, читается API) ----
struct SensorState {
  bool windDirOk = false;
  float windAngle = 0.0;
  const char* windDirection = "?";

  bool windSpeedOk = false;
  float windSpeed = 0.0;

  bool solarOk = false;
  float solarRadiation = 0.0;

  bool tempOk = false;
  float temperature = 0.0;

  bool humOk = false;
  float humidity = 0.0;

  unsigned long pulses = 0;
  float rainfall = 0.0;
};

SensorState sensors;
volatile unsigned long rainPulses = 0;

void IRAM_ATTR onRainTip() {
  rainPulses++;
}

AsyncWebServer server(80);

// ---- Чтение 4-20 мА датчиков ----
int readAdcAverage(int pin) {
  long sum = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    sum += analogRead(pin);
    delay(1);
  }
  return sum / NUM_SAMPLES;
}

float readCurrent_mA(int pin) {
  int raw = readAdcAverage(pin);
  float v = raw / (float)ADC_MAX_RAW * ADC_MAX_VOLTAGE;
  return v / R_LOAD * 1000.0;
}

bool isFault(float current_mA) {
  return current_mA < 4.0;
}

const char* windDirectionName(float current_mA) {
  float angle = (current_mA - 4.0) / 16.0 * 360.0;
  int direction = ((int)round(angle / 45.0)) % 8;
  return DIRECTIONS[direction];
}

float windSpeedFrom(float current_mA) {
  return (current_mA - 4.0) / 16.0 * 30.0;
}

float solarRadiationFrom(float current_mA) {
  return (current_mA - 4.0) / 16.0 * 1500.0;
}

// ---- Чтение SHT20 (I2C) ----
bool sht20CrcOk(uint16_t data, uint8_t crc) {
  uint32_t remainder = ((uint32_t)data << 8) | crc;
  const uint32_t divisor = 0x988000;
  for (int i = 0; i < 16; i++) {
    if (remainder & 0x800000) {
      remainder ^= divisor;
    }
    remainder <<= 1;
  }
  return remainder == 0;
}

bool sht20ReadRaw(uint8_t cmd, uint16_t &raw) {
  Wire.beginTransmission(SHT20_ADDR);
  Wire.write(cmd);
  if (Wire.endTransmission() != 0) {
    return false;
  }

  delay(SHT20_CONVERSION_DELAY_MS);

  Wire.requestFrom(SHT20_ADDR, (uint8_t)3);
  if (Wire.available() < 3) {
    return false;
  }

  uint8_t msb = Wire.read();
  uint8_t lsb = Wire.read();
  uint8_t crc = Wire.read();

  raw = (msb << 8) | lsb;
  return sht20CrcOk(raw, crc);
}

float sht20Temperature(uint16_t raw) {
  return -46.85 + 175.72 * raw / 65536.0;
}

float sht20Humidity(uint16_t raw) {
  return -6.0 + 125.0 * raw / 65536.0;
}

// ---- Опрос всех датчиков ----
void readAllSensors() {
  float iDir = readCurrent_mA(PIN_WIND_DIRECTION);
  float iSpd = readCurrent_mA(PIN_WIND_SPEED);
  float iRad = readCurrent_mA(PIN_SOLAR_RADIATION);

  sensors.windDirOk = !isFault(iDir);
  if (sensors.windDirOk) {
    sensors.windAngle = (iDir - 4.0) / 16.0 * 360.0;
    sensors.windDirection = windDirectionName(iDir);
  }

  sensors.windSpeedOk = !isFault(iSpd);
  if (sensors.windSpeedOk) {
    sensors.windSpeed = windSpeedFrom(iSpd);
  }

  sensors.solarOk = !isFault(iRad);
  if (sensors.solarOk) {
    sensors.solarRadiation = solarRadiationFrom(iRad);
  }

  uint16_t raw;
  sensors.tempOk = sht20ReadRaw(SHT20_CMD_TEMP_NO_HOLD, raw);
  if (sensors.tempOk) {
    sensors.temperature = sht20Temperature(raw);
  }

  sensors.humOk = sht20ReadRaw(SHT20_CMD_HUMI_NO_HOLD, raw);
  if (sensors.humOk) {
    sensors.humidity = sht20Humidity(raw);
  }

  sensors.pulses = rainPulses;
  sensors.rainfall = sensors.pulses * MM_PER_TIP;
}

// ---- Формирование JSON ----
void appendFloat(String &s, float v, int decimals) {
  char buf[16];
  dtostrf(v, 0, decimals, buf);
  s += buf;
}

void appendSensor(String &s, const char* id, const char* name, bool ok,
                  float value, const char* unit, const char* extra) {
  s += "{\"id\":\"";
  s += id;
  s += "\",\"name\":\"";
  s += name;
  s += "\",\"status\":\"";
  s += ok ? "ok" : "error";
  s += "\",\"value\":";
  if (ok) {
    appendFloat(s, value, 1);
  } else {
    s += "null";
  }
  s += ",\"unit\":\"";
  s += unit;
  s += "\"";
  if (extra != nullptr) {
    s += ",\"direction\":\"";
    s += extra;
    s += "\"";
  }
  s += "}";
}

String buildSensorJson() {
  String json;
  json.reserve(512);
  json = "{\"sensors\":[";

  appendSensor(json, "wind_direction", "Направление ветра", sensors.windDirOk,
              sensors.windAngle, "°", sensors.windDirOk ? sensors.windDirection : nullptr);
  json += ",";

  appendSensor(json, "wind_speed", "Скорость ветра", sensors.windSpeedOk,
              sensors.windSpeed, "м/с", nullptr);
  json += ",";

  appendSensor(json, "solar_radiation", "Солнечная радиация", sensors.solarOk,
              sensors.solarRadiation, "Вт/м²", nullptr);
  json += ",";

  appendSensor(json, "temperature", "Температура", sensors.tempOk,
              sensors.temperature, "°C", nullptr);
  json += ",";

  appendSensor(json, "humidity", "Влажность", sensors.humOk,
              sensors.humidity, "%", nullptr);
  json += ",";

  appendSensor(json, "rainfall", "Осадки", true,
              sensors.rainfall, "мм", nullptr);
  json += "]}";
  return json;
}

// ---- HTTP API ----
void handleApiSensors(AsyncWebServerRequest* request) {
  request->send(200, "application/json; charset=utf-8", buildSensorJson());
}

// ---- Инициализация ----
void setup() {
  Serial.begin(9600);

  analogReadResolution(12);
  analogSetPinAttenuation(PIN_WIND_DIRECTION, ADC_11db);
  analogSetPinAttenuation(PIN_WIND_SPEED, ADC_11db);
  analogSetPinAttenuation(PIN_SOLAR_RADIATION, ADC_11db);

  Wire.begin(SHT20_SDA_PIN, SHT20_SCL_PIN);
  Wire.beginTransmission(SHT20_ADDR);
  Wire.write(SHT20_CMD_SOFT_RESET);
  Wire.endTransmission();
  delay(15);

  pinMode(PIN_RAIN_GAUGE, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_RAIN_GAUGE), onRainTip, FALLING);

  if (!LittleFS.begin()) {
    Serial.println("ERROR: LittleFS mount failed");
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);
  if (!WiFi.softAP(AP_SSID, AP_PASSWORD)) {
    Serial.println("ERROR: AP start failed");
  }
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  server.on("/api/sensors", HTTP_GET, handleApiSensors);
  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

  server.onNotFound([](AsyncWebServerRequest* request) {
    request->send(404, "text/plain", "Not found");
  });

  server.begin();
  Serial.println("Web server started");
}

void loop() {
  static unsigned long lastRead = 0;
  unsigned long now = millis();

  if (now - lastRead >= SENSOR_READ_INTERVAL_MS) {
    lastRead = now;
    readAllSensors();
  }
}
