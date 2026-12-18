// ST7032i character LCD at 0x3E, written from the data sheet's I2C protocol and its initial program (no ST7032 library
// is installed): 38, 39, 14, 70 | C3-0, 5C | C5-4 (ICON and booster on), 6C (follower on, Rab 100), 200 ms, 38, 0C, 01, 06.
#include <Wire.h>

static void cmd(uint8_t c) {
  Wire.beginTransmission(0x3E);
  Wire.write(0x00);
  Wire.write(c);
  Wire.endTransmission();
  delayMicroseconds(30);
}

static void text(const char *s) {
  Wire.beginTransmission(0x3E);
  Wire.write(0x40);
  while (*s) Wire.write(*s++);
  Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  delay(40);
  const uint8_t contrast = 0x23;       // 35 of 63
  cmd(0x38);
  cmd(0x39);
  cmd(0x14);
  cmd(0x70 | (contrast & 0x0F));
  cmd(0x5C | (contrast >> 4));
  cmd(0x6C);
  delay(200);
  // an ICON: address 2, segment bits 10000 (IS = 1 table)
  cmd(0x42);
  Wire.beginTransmission(0x3E);
  Wire.write(0x40);
  Wire.write(0x10);
  Wire.endTransmission();
  cmd(0x38);
  cmd(0x0C);
  cmd(0x01);
  delay(2);
  cmd(0x06);
  text("ST7032 OK");
  cmd(0x80 | 0x40);
  text("Line 2");
  // Co = 1 form: a control byte before each byte
  Wire.beginTransmission(0x3E);
  Wire.write(0xC0); Wire.write('!');
  Wire.write(0x80); Wire.write(0x10);  // cursor shift left (IS = 0)
  Wire.write(0x40); Wire.write('?');
  Wire.endTransmission();
  Serial.println("LCDDONE");
}

void loop() {
}
