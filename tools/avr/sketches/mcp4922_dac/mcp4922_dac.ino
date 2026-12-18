// MCP4922 / MCP4822 dual DAC on an Uno (own sketch from the data sheets DS22250A / DS20002249B): CS D10, LDAC D9,
// SHDN D8, VOUTA -> A0, VOUTB -> A1. Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>
const int CS = 10, LDAC = 9, SHDN = 8;

void dacWrite(bool b, bool buf, bool gain1, bool active, uint16_t data) {
  uint16_t w = (b ? 0x8000 : 0) | (buf ? 0x4000 : 0) | (gain1 ? 0x2000 : 0) | (active ? 0x1000 : 0) | (data & 0x0FFF);
  digitalWrite(CS, LOW);
  SPI.transfer(w >> 8);
  SPI.transfer(w & 0xFF);
  digitalWrite(CS, HIGH);
}

void show(const char *what) {
  delay(2);
  Serial.print(what); Serial.print(F(" A0=")); Serial.print(analogRead(A0));
  Serial.print(F(" A1=")); Serial.println(analogRead(A1));
}

void setup() {
  Serial.begin(115200);
  digitalWrite(CS, HIGH); pinMode(CS, OUTPUT);
  digitalWrite(LDAC, HIGH); pinMode(LDAC, OUTPUT);
  digitalWrite(SHDN, HIGH); pinMode(SHDN, OUTPUT);
  SPI.begin();
  SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
  show("por");
  dacWrite(false, true, true, true, 2048);     // A: 1x, half scale (12-bit code; the 10/8-bit parts ignore low bits)
  dacWrite(true, false, false, true, 4095);    // B: 2x, full scale
  show("written ldac high");
  digitalWrite(LDAC, LOW); delayMicroseconds(5); digitalWrite(LDAC, HIGH);
  show("after ldac pulse");
  digitalWrite(LDAC, LOW);                     // from now on update at the CS rise
  dacWrite(false, true, true, true, 1024);
  show("ldac low write");
  digitalWrite(CS, LOW); SPI.transfer(0x30); digitalWrite(CS, HIGH);   // 8 clocks only: aborted
  show("short write");
  dacWrite(true, false, false, false, 4095);  // B shut down by the SHDN bit
  show("b shdn bit");
  digitalWrite(SHDN, LOW);
  show("shdn pin low");
  digitalWrite(SHDN, HIGH);
  show("shdn pin high");
  Serial.println(F("DAC DONE"));
}

void loop() {}
