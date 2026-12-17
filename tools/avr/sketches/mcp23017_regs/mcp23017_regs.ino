// MCP23017 register-level test with plain Wire calls: sequential and byte mode, roll-over, BANK = 1 map,
// IPOL, port B outputs, and an active-high INTB from an interrupt-on-change on GPB7 (driven from the monitor).
// Wiring: parts/mcp23017_20.repl (INTB -> D7).
#include <Wire.h>

const uint8_t ADDR = 0x20;
int fails = 0;
int interrupts_seen = 0;

void wr(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.write(v);
  Wire.endTransmission();
}

void readFrom(uint8_t reg, uint8_t n) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(ADDR, n);
}

uint8_t rd(uint8_t reg) {
  readFrom(reg, 1);
  return Wire.read();
}

void check(const char *name, uint8_t got, uint8_t want) {
  Serial.print(name);
  Serial.print(got == want ? " ok " : " BAD ");
  Serial.println(got, HEX);
  if (got != want) fails++;
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(7, INPUT);
  check("IODIRA", rd(0x00), 0xFF);
  check("IODIRB", rd(0x01), 0xFF);
  // sequential write (SEQOP = 0): OLATA, OLATB
  Wire.beginTransmission(ADDR);
  Wire.write(0x14);
  Wire.write(0x5A);
  Wire.write(0xA5);
  Wire.endTransmission();
  check("OLATA", rd(0x14), 0x5A);
  check("OLATB", rd(0x15), 0xA5);
  // the pointer rolls over from 0x15 to 0x00
  readFrom(0x15, 2);
  check("roll OLATB", Wire.read(), 0xA5);
  check("roll IODIRA", Wire.read(), 0xFF);
  // port B as outputs drives OLATB onto GPB
  wr(0x01, 0x00);
  check("GPIOB", rd(0x13), 0xA5);
  // port A inputs with pull-ups read 0xFF, IPOL inverts the low nibble
  wr(0x0C, 0xFF);
  wr(0x02, 0x0F);
  check("GPIOA IPOL", rd(0x12), 0xF0);
  // byte mode with BANK = 0: the pointer toggles between GPIOA and GPIOB
  wr(0x0A, 0x20);
  readFrom(0x12, 3);
  check("byte A", Wire.read(), 0xF0);
  check("byte B", Wire.read(), 0xA5);
  check("byte A again", Wire.read(), 0xF0);
  // BANK = 1: IOCON at 0x05, GPIOB 0x19, OLATB 0x1A
  wr(0x0A, 0x80);
  check("IOCON bank1", rd(0x05), 0x80);
  check("GPIOB bank1", rd(0x19), 0xA5);
  wr(0x1A, 0x3C);
  check("OLATB bank1", rd(0x1A), 0x3C);
  check("GPIOB pins", rd(0x19), 0x3C);
  // back to BANK = 0 through IOCON's bank-1 address
  wr(0x05, 0x00);
  check("IODIRB bank0", rd(0x01), 0x00);
  // GPB7 input with pull-up, interrupt on change, INTB active high
  wr(0x01, 0x80);
  wr(0x0D, 0x80);
  wr(0x0A, 0x02);
  wr(0x05, 0x80);
  check("INTB idle", digitalRead(7), 0);
  Serial.println(fails ? "REGS FAIL" : "REGS PASS");
}

void loop() {
  if (digitalRead(7)) {
    interrupts_seen++;
    uint8_t f = rd(0x0F);
    uint8_t c = rd(0x11);    // reading INTCAPB clears the interrupt
    Serial.print("INTB ");
    Serial.print(interrupts_seen);
    Serial.print(" INTFB ");
    Serial.print(f, HEX);
    Serial.print(" INTCAPB ");
    Serial.println(c, HEX);
  }
}
