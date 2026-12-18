// SX1509 test with the register sequences of SparkFun's SX1509 library (begin, pinMode, digitalWrite, ledDriverInit,
// analogWrite, enableInterrupt, interruptSource) - the library itself is not installed. 16-bit words: B register first.
#include <Wire.h>
#define SX 0x3E

static uint8_t rd(uint8_t r) {
  Wire.beginTransmission(SX); Wire.write(r); Wire.endTransmission(false);
  Wire.requestFrom((uint8_t)SX, (uint8_t)1); return Wire.read();
}
static uint16_t rdw(uint8_t r) {
  Wire.beginTransmission(SX); Wire.write(r); Wire.endTransmission(false);
  Wire.requestFrom((uint8_t)SX, (uint8_t)2); uint16_t h = Wire.read(); return (h << 8) | Wire.read();
}
static void wr(uint8_t r, uint8_t v) { Wire.beginTransmission(SX); Wire.write(r); Wire.write(v); Wire.endTransmission(); }
static void wrw(uint8_t r, uint16_t v) {
  Wire.beginTransmission(SX); Wire.write(r); Wire.write(v >> 8); Wire.write(v & 0xFF); Wire.endTransmission();
}
static void hex(const char *n, uint16_t v) { Serial.print(n); Serial.print('='); Serial.println(v, HEX); }

void setup() {
  Serial.begin(115200);
  pinMode(2, INPUT);
  wr(0x7D, 0x12); wr(0x7D, 0x34);              // software reset
  hex("check", rdw(0x13));                      // SparkFun begin(): readWord(REG_INTERRUPT_MASK_A) == 0xFF00
  wr(0x1E, 0x40);                               // clock(INTERNAL_CLOCK_2MHZ)
  wr(0x1F, (rd(0x1F) & ~0x70) | 0x10);
  // pinMode(0, OUTPUT) with initial LOW then digitalWrite(0, HIGH)
  wrw(0x10, rdw(0x10) & ~1); wrw(0x0E, rdw(0x0E) & ~1);
  wrw(0x10, rdw(0x10) | 1);
  // pinMode(7, INPUT_PULLUP)
  wrw(0x0E, rdw(0x0E) | 0x80); wrw(0x06, rdw(0x06) | 0x80); wrw(0x08, rdw(0x08) & ~0x80);
  hex("data", rdw(0x10));
  // pinMode(15, ANALOG_OUTPUT): ledDriverInit(15) then analogWrite(15, 200)
  wrw(0x00, rdw(0x00) | 0x8000); wrw(0x06, rdw(0x06) & ~0x8000); wrw(0x0E, rdw(0x0E) & ~0x8000);
  wr(0x1E, (rd(0x1E) & ~0x60) | 0x40); wr(0x1F, rd(0x1F) | 0x10);
  wrw(0x20, rdw(0x20) | 0x8000); wrw(0x10, rdw(0x10) & ~0x8000);
  wr(0x65, 200);                                // REG_I_ON[15]
  hex("led-en", rdw(0x20));
  // enableInterrupt(7, FALLING): mask bit 0, sense bits 15:14 of the 0x16/0x17 word = 10
  wrw(0x12, rdw(0x12) & ~0x80);
  wrw(0x16, (rdw(0x16) & ~(3 << 14)) | (2 << 14));
  wr(0x1F, rd(0x1F) | 1);                       // RegMisc bit 0: no auto-clear (as the Linux driver sets)
  Serial.print("nint-idle="); Serial.println(digitalRead(2));
  Serial.println("SX-READY");
}

uint8_t state = 0;
void loop() {
  if (state == 0 && digitalRead(2) == LOW) {
    hex("source", rdw(0x18));
    hex("data-pressed", rdw(0x10) & 0x80);
    Serial.print("nint-still="); Serial.println(digitalRead(2));
    wrw(0x18, 0xFFFF);                          // interruptSource(true)
    Serial.print("nint-cleared="); Serial.println(digitalRead(2));
    state = 1;
  }
  if (state == 1 && millis() > 1500) {
    // released at 1.2 s: a rising edge, not a sensed one
    hex("source-after-release", rdw(0x18));
    wr(0x65, 0);                                // analogWrite(15, 0)
    Serial.println("SX-DONE");
    state = 2;
  }
}
