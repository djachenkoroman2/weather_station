#include <Arduino.h>
#include <Wire.h>

const int PIN_WIND_DIRECTION = 35;   // PR-3000-FXJT-I20 (флюгер)
const int PIN_WIND_SPEED = 34;       // PR-3000-FSJT-I20 (анемометр)
const int PIN_SOLAR_RADIATION = 36;  // KTS-300AL-RA-I20 (пиранометр)

const int SHT20_SDA_PIN = 21;        // I2C SDA (зарезервировано)
const int SHT20_SCL_PIN = 22;        // I2C SCL (зарезервировано)

const uint8_t SHT20_ADDR = 0x40;
const uint8_t SHT20_CMD_TEMP_NO_HOLD = 0xF3;
const uint8_t SHT20_CMD_HUMI_NO_HOLD = 0xF5;
const uint8_t SHT20_CMD_SOFT_RESET = 0xFE;

const float R_LOAD = 150.0;
const float ADC_MAX_VOLTAGE = 3.1;
const int ADC_MAX_RAW = 4095;
const unsigned long READ_INTERVAL_MS = 1000;
const unsigned long SHT20_CONVERSION_DELAY_MS = 90;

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

void printSht20Fault(const char* label) {
  Serial.print(label);
  Serial.println(": WARNING: SHT20 read error (not connected?)");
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

  Wire.begin(SHT20_SDA_PIN, SHT20_SCL_PIN);
  Wire.beginTransmission(SHT20_ADDR);
  Wire.write(SHT20_CMD_SOFT_RESET);
  Wire.endTransmission();
  delay(15);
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

  uint16_t sht20Raw;
  if (!sht20ReadRaw(SHT20_CMD_TEMP_NO_HOLD, sht20Raw)) {
    printSht20Fault("Temperature");
  } else {
    Serial.print("Temperature: ");
    Serial.print(sht20Temperature(sht20Raw), 2);
    Serial.println(" C");
  }

  if (!sht20ReadRaw(SHT20_CMD_HUMI_NO_HOLD, sht20Raw)) {
    printSht20Fault("Humidity");
  } else {
    Serial.print("Humidity: ");
    Serial.print(sht20Humidity(sht20Raw), 2);
    Serial.println(" %");
  }

  Serial.println("---");
  delay(READ_INTERVAL_MS);
}
