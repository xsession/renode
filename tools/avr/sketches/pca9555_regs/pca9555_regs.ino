// PCA9555 / TCA9555 / TCA9554A / XL9535 register test, written from TI SCPS200E / SCPS233E and the XL9535 data sheet
// (no library for these chips is installed). Prints check lines on Serial.
#include <Wire.h>

static uint8_t rd(uint8_t addr, uint8_t cmd) {
  Wire.beginTransmission(addr); Wire.write(cmd); Wire.endTransmission(false);
  Wire.requestFrom(addr, (uint8_t)1); return Wire.read();
}
static void wr(uint8_t addr, uint8_t cmd, uint8_t v) {
  Wire.beginTransmission(addr); Wire.write(cmd); Wire.write(v); Wire.endTransmission();
}
static void hex(const char *name, uint16_t v) { Serial.print(name); Serial.print('='); Serial.println(v, HEX); }

void setup() {
  Serial.begin(115200);
  pinMode(2, INPUT);
  // power-on values
  hex("POR-OUT0", rd(0x20, 2)); hex("POR-CFG1", rd(0x20, 7)); hex("POR-POL0", rd(0x20, 4));
  // inputs with the pull-ups, button released: all high
  hex("IN0", rd(0x20, 0)); hex("IN1", rd(0x20, 1));
  Serial.print("INT-IDLE="); Serial.println(digitalRead(2));
  // P0.0 output low (LED on): config 0 = 0xFE, two bytes in one write go to Output 0 then Output 1
  Wire.beginTransmission(0x20); Wire.write(2); Wire.write(0xFE); Wire.write(0x0F); Wire.endTransmission();
  wr(0x20, 6, 0xFE);
  hex("OUT1", rd(0x20, 3));
  hex("IN0-AFTER", rd(0x20, 0));
  // pair read: Input 1 then Input 0
  Wire.beginTransmission(0x20); Wire.write(1); Wire.endTransmission(false);
  Wire.requestFrom((uint8_t)0x20, (uint8_t)3);
  uint8_t a = Wire.read(), b = Wire.read(), c = Wire.read();
  Serial.print("PAIR="); Serial.print(a, HEX); Serial.print(','); Serial.print(b, HEX); Serial.print(','); Serial.println(c, HEX);
  // polarity inversion on port 1 inputs
  wr(0x20, 5, 0x04);
  hex("IN1-INV", rd(0x20, 1));
  wr(0x20, 5, 0x00);
  rd(0x20, 1); rd(0x20, 0);
  // 8-bit TCA9554A: no auto-increment, the last byte written stays
  Wire.beginTransmission(0x38); Wire.write(1); Wire.write(0x11); Wire.write(0x22); Wire.endTransmission();
  hex("T54-OUT", rd(0x38, 1)); hex("T54-CFG", rd(0x38, 3));
  wr(0x38, 3, 0x00);
  hex("T54-IN", rd(0x38, 0));
  // XL9535: no pull-ups, the floating inputs read as the model's floating level (low)
  hex("XL-IN0", rd(0x21, 0));
  wr(0x21, 6, 0x00); hex("XL-IN0-OUT", rd(0x21, 0));
  Serial.println("WAIT-BUTTON");
}

uint8_t done = 0;
void loop() {
  static unsigned long t0 = millis();
  if (done == 0 && digitalRead(2) == LOW) {
    Serial.print("INT-LOW-IN1="); Serial.println(rd(0x20, 1), HEX);
    Serial.print("INT-AFTER-READ="); Serial.println(digitalRead(2));
    done = 1;
  }
  if (done == 1 && millis() - t0 > 1500) {
    // the button was released at 1.2 s: INT active again (the pin differs from the last read)
    Serial.print("INT-RELEASE="); Serial.println(digitalRead(2));
    hex("IN1-RELEASED", rd(0x20, 1));
    Serial.print("INT-FINAL="); Serial.println(digitalRead(2));
    Serial.println("PCA9555-DONE");
    done = 2;
  }
}
