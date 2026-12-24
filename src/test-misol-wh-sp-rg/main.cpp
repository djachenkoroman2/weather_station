#include <Arduino.h>

const int PIN_RAIN_GAUGE = 14;

const float MM_PER_TIP = 0.3;

const unsigned long READ_INTERVAL_MS = 1000;

volatile unsigned long pulseCount = 0;

void IRAM_ATTR onRainTip() {
  pulseCount++;
}

void setup() {
  Serial.begin(9600);
  pinMode(PIN_RAIN_GAUGE, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_RAIN_GAUGE), onRainTip, FALLING);
}

void loop() {
  unsigned long pulses = pulseCount;
  float rainfall = pulses * MM_PER_TIP;

  Serial.print("Pulses = ");
  Serial.print(pulses);
  Serial.print(" | rainfall = ");
  Serial.print(rainfall, 1);
  Serial.println(" mm");

  delay(READ_INTERVAL_MS);
}
