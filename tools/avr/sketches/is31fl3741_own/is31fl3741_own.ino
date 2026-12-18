// IS31FL3741 at 0x30 from the data sheet (Adafruit_IS31FL3741 is not installed): unlock (FEh = C5h) before each page
// select (FDh), reset (PG4 3Fh = AEh), configuration SSD = 1, GCC = 0xFF, all scaling 0xFF, then PWM of three dots:
// CS1 SW1 = 255, CS30 SW7 = 128 (PG1 00h + 30 x 0 + 29 = 1Dh), CS39 SW9 = 64 (PG1 AAh). SHUT=1 ends in shutdown.
#include <Wire.h>
#define ADDR 0x30

static void wr(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.write(v);
  Wire.endTransmission();
}

static uint8_t rd(uint8_t reg) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.endTransmission();
  Wire.requestFrom(ADDR, 1);
  return Wire.read();
}

static void page(uint8_t p) {
  wr(0xFE, 0xC5);
  wr(0xFD, p);
}

static void fill(uint8_t count, uint8_t v) {
  for (uint8_t a = 0; a < count; a += 16) {
    Wire.beginTransmission(ADDR);
    Wire.write(a);
    for (uint8_t i = 0; i < 16 && a + i < count; i++) Wire.write(v);
    Wire.endTransmission();
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Serial.print("ID=");
  Serial.println(rd(0xFC), HEX);
  page(4);
  wr(0x3F, 0xAE);
  page(4);
  wr(0x00, 0x01);
  wr(0x01, 0xFF);
  page(2);
  fill(0xB4, 0xFF);
  page(3);
  fill(0xAB, 0xFF);
  page(0);
  wr(0x00, 255);
  page(1);
  wr(0x1D, 128);
  wr(0xAA, 64);
  // without unlocking, FDh does not change: this write still goes to page 1
  wr(0xFD, 0);
  wr(0x00, 7);         // PG1 00h = CS1 SW7
  page(1);
  Serial.print("RB=");
  Serial.println(rd(0x1D));
#if SHUT
  page(4);
  wr(0x00, 0x00);
#endif
  Serial.println("ISDONE");
}

void loop() {
}
