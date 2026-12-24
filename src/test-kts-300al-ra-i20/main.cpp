#include <Arduino.h>

const int PIN_SOLAR_RADIATION = 36;
const float I_MIN = 4.0;

const float R_LOAD = 150.0;          // load resistor, Ohm
const float ADC_MAX_VOLTAGE = 3.1;   // ADC_11db attenuation range
const int ADC_MAX_RAW = 4095;        // 12-bit resolution
const unsigned long READ_INTERVAL_MS = 1000;

const int NUM_SAMPLES = 16;

int readAdcAverage() {
  long sum = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    sum += analogRead(PIN_SOLAR_RADIATION);
    delay(1);
  }
  return sum / NUM_SAMPLES;
}

float readVoltage() {
  int raw = readAdcAverage();
  return raw / (float)ADC_MAX_RAW * ADC_MAX_VOLTAGE;
}

float readCurrent_mA() {
  float v = readVoltage();
  return v / R_LOAD * 1000.0;
}

void setup() {
  Serial.begin(9600);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_SOLAR_RADIATION, ADC_11db);
}

void loop() {
  float current = readCurrent_mA();

  if (current < I_MIN) {
    if (current < 0.5) {
      Serial.println("WARNING: line break or no power (I ~ 0 mA)");
    } else {
      Serial.print("WARNING: sensor fault / low power (I = ");
      Serial.print(current, 2);
      Serial.println(" mA)");
    }
  } else {
    float radiation = (current - I_MIN) / 16.0 * 1500.0;
    Serial.print("I = ");
    Serial.print(current, 2);
    Serial.print(" mA | solar radiation = ");
    Serial.print(radiation, 1);
    Serial.println(" W/m2");
  }

  delay(READ_INTERVAL_MS);
}
