// AW9523B test written from the AW9523B data sheet (V1.5) and the register sequence of Adafruit_AW9523 (begin():
// soft reset, ID 0x23, all inputs, P0 push-pull, interrupts off) - the Adafruit library itself is not installed.
#include <Wire.h>
#define AW 0x58

static uint8_t rd(uint8_t r) {
  Wire.beginTransmission(AW); Wire.write(r); Wire.endTransmission(false);
  Wire.requestFrom((uint8_t)AW, (uint8_t)1); return Wire.read();
}
static void wr(uint8_t r, uint8_t v) { Wire.beginTransmission(AW); Wire.write(r); Wire.write(v); Wire.endTransmission(); }
static void wr2(uint8_t r, uint8_t a, uint8_t b) {
  Wire.beginTransmission(AW); Wire.write(r); Wire.write(a); Wire.write(b); Wire.endTransmission();
}
static void hex(const char *n, uint16_t v) { Serial.print(n); Serial.print('='); Serial.println(v, HEX); }

void setup() {
  Serial.begin(115200);
  pinMode(2, INPUT);
  hex("por-out0", rd(0x02)); hex("por-cfg0", rd(0x04)); hex("por-mode1", rd(0x13)); hex("por-gcr", rd(0x11));
  wr(0x7F, 0x00);                         // soft reset
  hex("id", rd(0x10));
  wr2(0x04, 0xFF, 0xFF);                  // configureDirection(0): all inputs (pair: 04 then 05)
  hex("cfg1", rd(0x05));
  wr(0x11, 0x10);                         // openDrainPort0(false): push-pull
  wr2(0x06, 0xFF, 0xFF);                  // interruptEnableGPIO(0)
  // pin 3 (P0_3) as GPIO output high, pin 10 (P1_2) output low
  wr(0x04, 0xF7); wr(0x05, 0xFB);
  wr2(0x02, 0x08, 0x00);
  hex("in0", rd(0x00)); hex("in1", rd(0x01));
  // pins 0 and 12 in LED mode (mode bit 0), DIM: analogWrite(0, 128) -> 0x24, analogWrite(12, 64) -> 0x2C
  wr(0x04, 0xF6); wr(0x05, 0xEB);
  wr(0x12, 0xFE); wr(0x13, 0xEF);
  wr(0x24, 128); wr(0x2C, 64);
  wr(0x11, 0x11);                         // ISEL = 01: 3/4 IMAX
  hex("mode0", rd(0x12));
  // interrupt on pin 9 (P1_1): enable (0 = enabled)
  wr(0x07, 0xFD);
  rd(0x01);
  Serial.print("intn-idle="); Serial.println(digitalRead(2));
  Serial.println("AW-READY");
}

uint8_t state = 0;
void loop() {
  if (state == 0 && digitalRead(2) == LOW) {
    hex("int-in1", rd(0x01));
    Serial.print("intn-after-read="); Serial.println(digitalRead(2));
    state = 1;
  }
  if (state == 1 && millis() > 1600) {
    wr(0x2C, 0);                          // LED 12 off
    Serial.println("AW-DONE");
    state = 2;
  }
}
