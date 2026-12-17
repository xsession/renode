// MCP4725: write DAC + EEPROM (RDY/BSY, writes ignored while busy), read back the 5 bytes, fast-mode power-down,
// V_OUT measured on A0. Prints what it reads; at start it prints the DAC and EEPROM registers (after a reset the
// DAC register is loaded from the EEPROM). Wiring: parts/mcp4725_62.repl.
#include <Wire.h>
#include <Adafruit_MCP4725.h>

const uint8_t ADDR = 0x62;
Adafruit_MCP4725 dac;
uint8_t b[5];

void read5() {
  Wire.requestFrom(ADDR, (uint8_t)5);
  for (int i = 0; i < 5; i++) b[i] = Wire.read();
}

uint16_t dacCode() { return ((uint16_t)b[1] << 4) | (b[2] >> 4); }
uint16_t eepromCode() { return ((uint16_t)(b[3] & 0x0F) << 8) | b[4]; }

void show(const char *tag) {
  read5();
  Serial.print(tag);
  Serial.print(" RDY=");
  Serial.print(b[0] >> 7);
  Serial.print(" PD=");
  Serial.print((b[0] >> 1) & 3);
  Serial.print(" DAC=");
  Serial.print(dacCode());
  Serial.print(" EEPROM=");
  Serial.print(eepromCode());
  Serial.print(" EEPD=");
  Serial.println((b[3] >> 5) & 3);
}

void fastWrite(uint8_t pd, uint16_t code) {
  Wire.beginTransmission(ADDR);
  Wire.write((pd << 4) | ((code >> 8) & 0x0F));
  Wire.write(code & 0xFF);
  Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  dac.begin(ADDR);
  show("START");
  dac.setVoltage(1000, true);
  dac.setVoltage(3000, false);    // sent while the EEPROM write runs: ignored
  show("WRITING");
  delay(60);
  show("WRITTEN");
  dac.setVoltage(3000, false);
  show("DACONLY");
  Serial.print("A0=");
  Serial.println(analogRead(A0));
  fastWrite(1, 3000);             // power-down, 1 kOhm to ground
  show("POWERDOWN");
  Serial.print("A0=");
  Serial.println(analogRead(A0));
  fastWrite(0, 2048);
  show("FAST");
  Serial.print("A0=");
  Serial.println(analogRead(A0));
  Serial.println("DONE");
}

void loop() {
}
