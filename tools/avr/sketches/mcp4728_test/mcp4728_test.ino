// MCP4728 test written from the data sheet DS22187E (the Adafruit MCP4728 library is not installed): read-back,
// fast write, multi-write with the internal reference and gain, single write to EEPROM with RDY/BSY, LDAC, power-down
// and the general calls (wake-up, software update, reset).
#include <Wire.h>
#define DAC 0x60
#define LDAC 7
#define RDY 8

static uint8_t buf[24];
static void readAll() {
  Wire.requestFrom((uint8_t)DAC, (uint8_t)24);
  for (uint8_t i = 0; i < 24; i++) buf[i] = Wire.read();
}
// channel c: input register (ee = 0) or EEPROM (ee = 1): "vref pd gx code"
static void show(const char *n, uint8_t c, uint8_t ee) {
  uint8_t *p = buf + c * 6 + ee * 3;
  Serial.print(n); Serial.print('='); Serial.print(p[1] >> 7); Serial.print('-'); Serial.print((p[1] >> 5) & 3);
  Serial.print('-'); Serial.print((p[1] >> 4) & 1); Serial.print('-'); Serial.println(((p[1] & 15) << 8) | p[2]);
}
static void gcall(uint8_t cmd) { Wire.beginTransmission(0); Wire.write(cmd); Wire.endTransmission(); }
static void multi(uint8_t ch, uint8_t udac, uint8_t vref, uint8_t pd, uint8_t gx, uint16_t code) {
  Wire.beginTransmission(DAC);
  Wire.write(0x40 | ch << 1 | udac);
  Wire.write(vref << 7 | pd << 5 | gx << 4 | code >> 8);
  Wire.write(code & 0xFF);
  Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  pinMode(LDAC, OUTPUT); digitalWrite(LDAC, LOW);
  pinMode(RDY, INPUT);
  readAll();
  Serial.print("status-a=0x"); Serial.println(buf[0], HEX);
  Serial.print("status-d-ee=0x"); Serial.println(buf[21], HEX);
  show("factory-a", 0, 1);
  // fast write A..D (VDD reference after the factory internal one? fast write keeps VREF: internal 2.048 V, gain 1)
  Wire.beginTransmission(DAC);
  uint16_t codes[4] = {1000, 2000, 3000, 4095};
  for (uint8_t c = 0; c < 4; c++) { Wire.write(codes[c] >> 8); Wire.write(codes[c] & 0xFF); }
  Wire.endTransmission();
  Serial.print("fast-a0="); Serial.println(analogRead(A0));      // 2.048 * 1000/4096 = 0.5 V -> 102
  // multi-write: B on VDD (vref 0), code 2048 -> 2.5 V
  multi(1, 0, 0, 0, 0, 2048);
  Serial.print("multi-a1="); Serial.println(analogRead(A1));     // 512
  // internal reference, gain 2 on B: 2.048 * 2 * 2000/4096 = 2 V
  multi(1, 0, 1, 0, 1, 2000);
  Serial.print("gain2-a1="); Serial.println(analogRead(A1));     // 409
  // LDAC high: a multi-write with UDAC = 1 does not reach the output until LDAC falls
  digitalWrite(LDAC, HIGH);
  multi(0, 1, 0, 0, 0, 4000);
  Serial.print("held-a0="); Serial.println(analogRead(A0));      // still 102
  digitalWrite(LDAC, LOW);
  Serial.print("ldac-a0="); Serial.println(analogRead(A0));      // 5 * 4000/4096 = 4.88 V -> 1000
  // single write to A with EEPROM: VDD, code 1234
  Wire.beginTransmission(DAC); Wire.write(0x58 | 0 << 1 | 0); Wire.write(0x00 | (1234 >> 8)); Wire.write(1234 & 0xFF);
  Wire.endTransmission();
  Serial.print("rdy-during="); Serial.println(digitalRead(RDY));
  readAll();
  Serial.print("busy-bit="); Serial.println(buf[0] >> 7);
  delay(30);
  Serial.print("rdy-after="); Serial.println(digitalRead(RDY));
  readAll();
  show("ee-a", 0, 1);
  // power-down A (101x: PD A = 10 = 100 k), then general call wake-up
  Wire.beginTransmission(DAC); Wire.write(0xA0 | 0x02 << 2); Wire.write(0x00); Wire.endTransmission();
  Serial.print("pd-a0="); Serial.println(analogRead(A0));        // 0
  gcall(0x09);
  Serial.print("wake-a0="); Serial.println(analogRead(A0));      // 5 * 1234/4096 = 1.506 V -> 308
  // gain bits: 110x GA GB GC GD (B back to gain 1)
  Wire.beginTransmission(DAC); Wire.write(0xC0); Wire.endTransmission();
  Serial.print("gain1-a1="); Serial.println(analogRead(A1));     // 2.048 * 2000/4096 = 1 V -> 204
  // general call reset: EEPROM -> registers (A = 1234 on VDD, B = factory: internal, code 0)
  gcall(0x06);
  readAll();
  show("reset-a", 0, 0); show("reset-b", 1, 0);
  Serial.print("reset-a1="); Serial.println(analogRead(A1));     // 0
  Serial.println("MCP4728-DONE");
}

void loop() {
}
