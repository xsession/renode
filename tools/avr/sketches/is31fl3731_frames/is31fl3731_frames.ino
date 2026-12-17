// IS31FL3731 written from the data sheet's register map, in the order the Adafruit IS31FL3731 library uses
// (begin(), clear(), drawPixel(), displayFrame()); then auto frame play and blinking, which the library does not use.
#include <Wire.h>

const uint8_t ADDR = 0x74;

void reg(uint8_t r, uint8_t v) {
  Wire.beginTransmission(ADDR);
  Wire.write(r);
  Wire.write(v);
  Wire.endTransmission();
}

void bank(uint8_t b) { reg(0xFD, b); }

void write8(uint8_t b, uint8_t r, uint8_t v) {
  bank(b);
  reg(r, v);
}

uint8_t read8(uint8_t b, uint8_t r) {
  bank(b);
  Wire.beginTransmission(ADDR);
  Wire.write(r);
  Wire.endTransmission(false);
  Wire.requestFrom(ADDR, (uint8_t)1);
  return Wire.read();
}

void clearFrame(uint8_t f) {
  bank(f);
  for (uint8_t i = 0; i < 6; i++) {       // 6 x 24 PWM bytes from 24h, auto increment
    Wire.beginTransmission(ADDR);
    Wire.write(0x24 + i * 24);
    for (uint8_t j = 0; j < 24; j++) Wire.write((uint8_t)0);
    Wire.endTransmission();
  }
}

void pixel(uint8_t f, uint8_t x, uint8_t y, uint8_t pwm) { write8(f, 0x24 + x + y * 16, pwm); }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  write8(0x0B, 0x0A, 0x00);               // shutdown
  delay(10);
  write8(0x0B, 0x0A, 0x01);               // normal operation
  write8(0x0B, 0x00, 0x00);               // picture mode
  write8(0x0B, 0x01, 0x00);               // display frame 1
  write8(0x0B, 0x06, 0x00);               // audio sync off
  for (uint8_t f = 0; f < 8; f++) {
    clearFrame(f);
    for (uint8_t i = 0; i <= 0x11; i++) write8(f, i, 0xFF);   // all LEDs on (PWM 0)
  }
  pixel(0, 0, 0, 255);
  pixel(0, 15, 8, 128);
  pixel(0, 3, 4, 10);
  pixel(1, 5, 5, 200);
  write8(1, 0x00 + 2 * 5, 0xDF);          // frame 2: CA6 bit 5 off -> LED (5,5) dark despite its PWM
  pixel(2, 7, 0, 77);
  Serial.print("PWM0=");
  Serial.println(read8(0, 0x24), HEX);
  write8(0x0B, 0x01, 0x01);               // show frame 2
  Serial.print("CFD=");
  Serial.println(read8(0x0B, 0x07) & 7);
  // auto frame play from frame 2: 2 frames, 1 loop, 5 x 11 ms per frame -> stops in frame 4
  write8(0x0B, 0x02, 0x12);
  write8(0x0B, 0x03, 5);
  unsigned long t0 = millis();
  write8(0x0B, 0x00, 0x08 | 0x01);
  uint8_t s;
  while (!((s = read8(0x0B, 0x07)) & 0x10)) {
  }
  Serial.print("INT CFD=");
  Serial.print(s & 7);
  Serial.print(" MS=");
  Serial.println((millis() - t0 + 5) / 10 * 10);
  Serial.print("AFTER=");
  Serial.println(read8(0x0B, 0x07), HEX);   // INT cleared by the read
  // back to picture mode on frame 1, LED (0,0) blinking with BPT = 0.27 s
  write8(0x0B, 0x00, 0x00);
  write8(0x0B, 0x01, 0x00);
  write8(0, 0x12, 0x01);
  write8(0x0B, 0x05, 0x08 | 1);
  Serial.println("ISDONE");
}

void loop() {
}
