// IT8951 e-paper controller over SPI, written from the IT8951 data sheet's host interface chapter (packets with
// preamble words 6000h / 0000h / 1000h) without a library: Uno hardware SPI, CS D10, HRDY D2, RESET D8.
// Steps: reset, SYS_RUN, I80CPCR = 1 (packed write), GET_DEV_INFO, LISAR from the image buffer address, VCOM write
// and read back, a 64x32 image area at (100,100) in 4 bpp (left half black 0h, right half grey 8h), DPY_AREA in
// GC16 (mode 2), LUTAFSR polled until the update is over. Prints what it reads.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, HRDY = 2, RST = 8;

static void ready() {
  while(digitalRead(HRDY) == LOW) {
  }
}

static void sendWord(uint16_t w) {
  SPI.transfer(w >> 8);
  SPI.transfer(w & 0xFF);
}

static void command(uint16_t c) {
  ready();
  digitalWrite(CS, LOW);
  sendWord(0x6000);
  ready();
  sendWord(c);
  digitalWrite(CS, HIGH);
}

static void writeWord(uint16_t w) {
  ready();
  digitalWrite(CS, LOW);
  sendWord(0x0000);
  ready();
  sendWord(w);
  digitalWrite(CS, HIGH);
}

static void readWords(uint16_t *buf, int n) {
  ready();
  digitalWrite(CS, LOW);
  sendWord(0x1000);
  ready();
  sendWord(0);                              // dummy
  for(int i = 0; i < n; i++) {
    uint16_t h = SPI.transfer(0);
    buf[i] = (h << 8) | SPI.transfer(0);
  }
  digitalWrite(CS, HIGH);
}

static void writeRegister(uint16_t a, uint16_t v) {
  command(0x0011);
  writeWord(a);
  writeWord(v);
}

static uint16_t readRegister(uint16_t a) {
  uint16_t v;
  command(0x0010);
  writeWord(a);
  readWords(&v, 1);
  return v;
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT);
  pinMode(RST, OUTPUT);
  pinMode(HRDY, INPUT);
  digitalWrite(CS, HIGH);
  SPI.begin();
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(RST, LOW);
  delay(1);
  digitalWrite(RST, HIGH);
  command(0x0001);                      // SYS_RUN
  writeRegister(0x0004, 0x0001);        // I80CPCR: packed write
  uint16_t info[20];
  command(0x0302);                      // GET_DEV_INFO
  readWords(info, 20);
  Serial.print(F("PANEL="));
  Serial.print(info[0]);
  Serial.print('x');
  Serial.println(info[1]);
  Serial.print(F("BUF="));
  Serial.println(((uint32_t)info[3] << 16) | info[2], HEX);
  writeRegister(0x020A, info[3]);       // LISAR high, then low
  writeRegister(0x0208, info[2]);
  command(0x0039); writeWord(0x0001); writeWord(1650);    // VCOM -1.65 V
  uint16_t vcom;
  command(0x0039); writeWord(0x0000); readWords(&vcom, 1);
  Serial.print(F("VCOM="));
  Serial.println(vcom);
  command(0x0021);                      // LD_IMG_AREA: little endian, 4 bpp, no rotation
  writeWord((0 << 8) | (2 << 4) | 0);
  writeWord(100); writeWord(100); writeWord(64); writeWord(32);
  ready();
  digitalWrite(CS, LOW);
  sendWord(0x0000);
  for(int y = 0; y < 32; y++) {
    for(int x = 0; x < 64; x += 4) {
      uint16_t v = x < 32 ? 0x0000 : 0x8888;
      sendWord(v);
    }
  }
  digitalWrite(CS, HIGH);
  command(0x0022);                      // LD_IMG_END
  command(0x0034);                      // DPY_AREA x, y, w, h, mode GC16
  writeWord(100); writeWord(100); writeWord(64); writeWord(32); writeWord(2);
  unsigned long t = millis();
  int polls = 0;
  while(readRegister(0x1224) != 0) {
    polls++;
    delay(5);
  }
  Serial.print(F("UPDATEDS="));
  Serial.println((millis() - t + 50) / 100);
  Serial.print(F("POLLS>0="));
  Serial.println(polls > 0 ? 1 : 0);
  command(0x0003);                      // SLEEP
  Serial.println(F("IT8951DONE"));
}

void loop() {
}
