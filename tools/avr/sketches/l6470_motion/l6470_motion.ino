// L6470 dSPIN, own sketch from the command set of the data sheet DocID16737 Rev 7 (9.2; no L6470 library is
// installed): CS D10, SPI mode 3, one byte per CS frame; STBY\RST D8, BUSY D4, FLAG D2 (open drain: pull-ups).
// Defaults: 1/128 microsteps, ACC = DEC = 2008 step/s^2, MAX_SPEED 991.8 step/s, MIN_SPEED 0.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, STBY = 8, BUSY = 4, FLAG = 2;

uint8_t xfer(uint8_t b) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE3));
  digitalWrite(CS, LOW);
  uint8_t r = SPI.transfer(b);
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  delayMicroseconds(1);
  return r;
}

void cmd3(uint8_t c, uint32_t v) {
  xfer(c); xfer(v >> 16); xfer(v >> 8); xfer(v);
}

uint32_t getParam(uint8_t p, uint8_t len) {
  xfer(0x20 | p);
  uint32_t v = 0;
  for(uint8_t i = 0; i < len; i++) v = (v << 8) | xfer(0);
  return v;
}

void setParam(uint8_t p, uint32_t v, uint8_t len) {
  xfer(p);
  for(int8_t i = len - 1; i >= 0; i--) xfer(v >> (8 * i));
}

uint16_t getStatus() {
  xfer(0xD0);
  uint16_t s = xfer(0) << 8;
  return s | xfer(0);
}

long absPos() {
  long v = getParam(0x01, 3);
  if(v & 0x200000) v -= 0x400000;
  return v;
}

void hex(const __FlashStringHelper* name, uint32_t v) { Serial.print(name); Serial.println(v, HEX); }
void dec(const __FlashStringHelper* name, long v) { Serial.print(name); Serial.println(v); }

unsigned long waitBusy() {
  unsigned long t0 = millis();
  while(digitalRead(BUSY) == LOW) {}
  return millis() - t0;
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(BUSY, INPUT_PULLUP); pinMode(FLAG, INPUT_PULLUP);
  pinMode(STBY, OUTPUT);
  digitalWrite(STBY, LOW); delay(1); digitalWrite(STBY, HIGH); delay(1);   // reset (tSTBY 10 us, tlogicwu 45 us)
  SPI.begin();

  dec(F("flag after reset="), digitalRead(FLAG));
  hex(F("status="), getStatus());                  // UVLO flag low after a reset, bridges High Z
  dec(F("flag after getstatus="), digitalRead(FLAG));
  hex(F("status again="), getStatus());
  hex(F("acc="), getParam(0x05, 2));
  hex(F("maxspeed="), getParam(0x07, 2));
  hex(F("kvalrun="), getParam(0x0A, 1));
  hex(F("ocdth="), getParam(0x13, 1));
  hex(F("stepmode="), getParam(0x16, 1));
  hex(F("config="), getParam(0x18, 2));

  // Move 2000 full steps forward (256000 microsteps)
  cmd3(0x41, 2000UL * 128);
  unsigned long t0 = millis();
  delay(1000);
  setParam(0x05, 0x100, 2);                         // ACC while running: not performable
  dec(F("flag notperf="), digitalRead(FLAG));
  hex(F("status move="), getStatus());
  hex(F("acc unchanged="), getParam(0x05, 2));
  while(digitalRead(BUSY) == LOW) {}
  unsigned long ms = millis() - t0;
  // theory: 2 x 991.8 / 2008 s of ramps + (2000 - 2 x 244.9) / 991.8 s = 2510.5 ms; millis() and the BUSY polling: +-1.5
  Serial.print(F("move ms=")); Serial.print(ms); Serial.println(ms >= 2509 && ms <= 2512 ? F(" OK") : F(" BAD"));
  dec(F("abs after move="), absPos());
  hex(F("status stopped="), getStatus());

  // GoTo -1000 full steps (shorter way: reverse), then GoHome
  cmd3(0x60, (uint32_t)(-128000L) & 0x3FFFFF);
  waitBusy();
  dec(F("abs after goto="), absPos());
  // GoTo while busy is not performable
  cmd3(0x60, 0);
  delay(10);
  cmd3(0x60, 12800);
  hex(F("status goto busy="), getStatus() & 0x0180);
  waitBusy();
  xfer(0x70);                                       // GoHome
  waitBusy();
  dec(F("abs after gohome="), absPos());

  // Run forward at 500 step/s (SPD = 500 * 2^28 * 250 ns = 33554)
  cmd3(0x51, 33554);
  unsigned long r = waitBusy();
  // theory: 500 / 2008 s = 249.0 ms
  Serial.print(F("run ms to speed=")); Serial.print(r); Serial.println(r >= 248 && r <= 250 ? F(" RUN OK") : F(" RUN BAD"));
  dec(F("speed reg="), getParam(0x04, 3));
  delay(200);
  xfer(0xB0);                                       // SoftStop
  dec(F("softstop ms="), waitBusy());
  dec(F("abs after run="), absPos());
  xfer(0xA8);                                       // HardHiZ
  hex(F("status hiz="), getStatus());
  xfer(0xE8);                                       // no such command
  dec(F("flag wrong="), digitalRead(FLAG));
  hex(F("status wrong="), getStatus() & 0x0100);
  xfer(0xD8);                                       // ResetPos
  dec(F("abs after resetpos="), absPos());
  Serial.println(F("MOTION DONE"));
}

void loop() {
  // GoUntil (ACT = 0: ABS_POS reset at the switch, SW_MODE = 0: HardStop) at 10 s; the test closes SW at 10.5 s and opens it at 10.6 s
  static bool started = false, reported = false;
  if(!started && millis() >= 10000) {
    started = true;
    cmd3(0x83, 13422);                              // GoUntil forward, 200 step/s
  }
  if(started && !reported && millis() >= 10800) {
    reported = true;
    hex(F("status sw="), getStatus());
    dec(F("abs after sw="), absPos());
    dec(F("busy after sw="), digitalRead(BUSY));
  }
}
