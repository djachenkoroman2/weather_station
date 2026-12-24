#include <Arduino.h>
#include <Wire.h>

const uint8_t SHT20_ADDR = 0x40;

const uint8_t CMD_TEMP_NO_HOLD = 0xF3;
const uint8_t CMD_HUMI_NO_HOLD = 0xF5;
const uint8_t CMD_SOFT_RESET   = 0xFE;

const int SDA_PIN = 21;
const int SCL_PIN = 22;

const unsigned long READ_INTERVAL_MS = 1000;
const unsigned long CONVERSION_DELAY_MS = 90;

bool checkCrc(uint16_t data, uint8_t crc) {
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

bool readRaw(uint8_t cmd, uint16_t &raw) {
  Wire.beginTransmission(SHT20_ADDR);
  Wire.write(cmd);
  if (Wire.endTransmission() != 0) {
    return false;
  }

  delay(CONVERSION_DELAY_MS);

  Wire.requestFrom(SHT20_ADDR, (uint8_t)3);
  if (Wire.available() < 3) {
    return false;
  }

  uint8_t msb = Wire.read();
  uint8_t lsb = Wire.read();
  uint8_t crc = Wire.read();

  raw = (msb << 8) | lsb;
  return checkCrc(raw, crc);
}

float rawToTemperature(uint16_t raw) {
  return -46.85 + 175.72 * raw / 65536.0;
}

float rawToHumidity(uint16_t raw) {
  return -6.0 + 125.0 * raw / 65536.0;
}

void setup() {
  Serial.begin(9600);
  Wire.begin(SDA_PIN, SCL_PIN);

  Wire.beginTransmission(SHT20_ADDR);
  Wire.write(CMD_SOFT_RESET);
  Wire.endTransmission();
  delay(15);
}

void loop() {
  uint16_t raw;

  if (!readRaw(CMD_TEMP_NO_HOLD, raw)) {
    Serial.println("WARNING: temperature read error (SHT20 not connected?)");
  } else {
    Serial.print("Temperature = ");
    Serial.print(rawToTemperature(raw), 2);
    Serial.println(" C");
  }

  if (!readRaw(CMD_HUMI_NO_HOLD, raw)) {
    Serial.println("WARNING: humidity read error (SHT20 not connected?)");
  } else {
    Serial.print("Humidity = ");
    Serial.print(rawToHumidity(raw), 2);
    Serial.println(" %");
  }

  Serial.println("---");
  delay(READ_INTERVAL_MS);
}
