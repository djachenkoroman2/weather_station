#include <Arduino.h>

const int PIN_WIND_DIRECTION = 35; 

//const int PIN_WIND_DIRECTION = 34;  
const float R_LOAD = 150.0;          // load resistor, Ohm
const float ADC_MAX_VOLTAGE = 3.1;   // ADC_11db attenuation range
const int ADC_MAX_RAW = 4095;        // 12-bit resolution
const unsigned long READ_INTERVAL_MS = 1000;

const char* const DIRECTIONS[8] = {
  "N", "NE", "E", "SE", "S", "SW", "W", "NW"
};

const int NUM_SAMPLES = 16;

int readAdcAverage() {
  long sum = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    sum += analogRead(PIN_WIND_DIRECTION);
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
  analogSetPinAttenuation(PIN_WIND_DIRECTION, ADC_11db);
}

void loop() {
  float current = readCurrent_mA();

  if (current < 4.0) {
    if (current < 0.5) {
      Serial.println("WARNING: line break or no power (I ~ 0 mA)");
    } else {
      Serial.print("WARNING: sensor fault / low power (I = ");
      Serial.print(current, 2);
      Serial.println(" mA)");
    }
  } else {
    float angle = (current - 4.0) / 16.0 * 360.0;
    int direction = ((int)round(angle / 45.0)) % 8;
    Serial.print("I = ");
    Serial.print(current, 2);
    Serial.print(" mA | angle = ");
    Serial.print(angle, 1);
    Serial.print(" deg | direction = ");
    Serial.println(DIRECTIONS[direction]);
  }

  delay(READ_INTERVAL_MS);
}
