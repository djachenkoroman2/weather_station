#include <Arduino.h>

const int PIN_WIND_DIRECTION = 35;   // PR-3000-FXJT-I20 (флюгер)
const int PIN_WIND_SPEED = 34;       // PR-3000-FSJT-I20 (анемометр)
const int PIN_SOLAR_RADIATION = 36;  // KTS-300AL-RA-I20 (пиранометр)

const float R_LOAD = 150.0;
const float ADC_MAX_VOLTAGE = 3.1;
const int ADC_MAX_RAW = 4095;
const unsigned long READ_INTERVAL_MS = 1000;

const int NUM_SAMPLES = 16;

const char* const DIRECTIONS[8] = {
  "N", "NE", "E", "SE", "S", "SW", "W", "NW"
};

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

float windSpeed(float current_mA) {
  return (current_mA - 4.0) / 16.0 * 30.0;
}

float solarRadiation(float current_mA) {
  return (current_mA - 4.0) / 16.0 * 1500.0;
}

void printFault(const char* label, float current_mA) {
  Serial.print(label);
  Serial.print(": ");
  if (current_mA < 0.5) {
    Serial.println("WARNING: line break or no power (I ~ 0 mA)");
  } else {
    Serial.print("WARNING: sensor fault / low power (I = ");
    Serial.print(current_mA, 2);
    Serial.println(" mA)");
  }
}

void setup() {
  Serial.begin(9600);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_WIND_DIRECTION, ADC_11db);
  analogSetPinAttenuation(PIN_WIND_SPEED, ADC_11db);
  analogSetPinAttenuation(PIN_SOLAR_RADIATION, ADC_11db);
}

void loop() {
  float iDir = readCurrent_mA(PIN_WIND_DIRECTION);
  float iSpd = readCurrent_mA(PIN_WIND_SPEED);
  float iRad = readCurrent_mA(PIN_SOLAR_RADIATION);

  if (isFault(iDir)) {
    printFault("Wind direction", iDir);
  } else {
    float angle = (iDir - 4.0) / 16.0 * 360.0;
    Serial.print("Wind direction: I = ");
    Serial.print(iDir, 2);
    Serial.print(" mA | angle = ");
    Serial.print(angle, 1);
    Serial.print(" deg | ");
    Serial.println(windDirectionName(iDir));
  }

  if (isFault(iSpd)) {
    printFault("Wind speed", iSpd);
  } else {
    Serial.print("Wind speed: I = ");
    Serial.print(iSpd, 2);
    Serial.print(" mA | ");
    Serial.print(windSpeed(iSpd), 1);
    Serial.println(" m/s");
  }

  if (isFault(iRad)) {
    printFault("Solar radiation", iRad);
  } else {
    Serial.print("Solar radiation: I = ");
    Serial.print(iRad, 2);
    Serial.print(" mA | ");
    Serial.print(solarRadiation(iRad), 1);
    Serial.println(" W/m2");
  }

  Serial.println("---");
  delay(READ_INTERVAL_MS);
}
