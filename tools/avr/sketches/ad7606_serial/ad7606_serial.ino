// AD7606 in serial mode on hardware SPI (DOUTA on MISO, CS D10), CONVST A/B on D9/D8, RESET D7, RANGE D6, OS0..2 on D4, D5,
// A0, BUSY D2, FRSTDATA D3. Written from the AD7606 data sheet (no AD7606 library installed): reset pulse, a conversion
// of all 8 channels at +-5 V, FRSTDATA, one CS frame per channel, the +-10 V range, oversampling 4 (BUSY 19 us), reading
// during a conversion (the previous results). Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, CONVA = 9, CONVB = 8, RST = 7, RANGE = 6, OS0 = 4, OS1 = 5, OS2 = A0, BUSY = 2, FRST = 3;

static void convst() {
  digitalWrite(CONVA, LOW); digitalWrite(CONVB, LOW);
  digitalWrite(CONVA, HIGH); digitalWrite(CONVB, HIGH);      // the later rising edge starts the conversion
}

static int word16() { int hi = SPI.transfer(0); return hi << 8 | SPI.transfer(0); }

static void readAll(int *v) {
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE2));
  digitalWrite(CS, LOW);
  for (int i = 0; i < 8; i++) v[i] = word16();
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
}

static void print(const char *name, int *v) {
  Serial.print(name);
  for (int i = 0; i < 8; i++) { Serial.print(' '); Serial.print(v[i]); }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  const int outs[] = {CONVA, CONVB, RST, RANGE, OS0, OS1, OS2};
  for (int p : outs) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  pinMode(BUSY, INPUT); pinMode(FRST, INPUT);
  SPI.begin();
  digitalWrite(RST, HIGH); delayMicroseconds(1); digitalWrite(RST, LOW);   // a reset after power-up

  int v[8];
  convst();
  int busy = digitalRead(BUSY);
  while (digitalRead(BUSY)) {}
  Serial.print("busy "); Serial.println(busy);
  readAll(v);
  print("range5", v);

  convst();                                                   // a new conversion: the next read starts at V1
  while (digitalRead(BUSY)) {}
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE2));       // one CS frame per channel; FRSTDATA marks V1
  digitalWrite(CS, LOW);
  SPI.transfer(0);                                            // (the pin is driven from the first SCLK in this model)
  int first = digitalRead(FRST);
  SPI.transfer(0);
  int after = digitalRead(FRST);
  digitalWrite(CS, HIGH);
  digitalWrite(CS, LOW);
  int second = word16();
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  Serial.print("frstdata "); Serial.print(first); Serial.print(' '); Serial.print(after);
  Serial.print(" v2 "); Serial.println(second);

  digitalWrite(RANGE, HIGH);                                  // +-10 V
  convst();
  while (digitalRead(BUSY)) {}
  readAll(v);
  print("range10", v);

  unsigned long plain = micros();
  convst();                                                   // without oversampling: 4 us (plus the time of convst())
  while (digitalRead(BUSY)) {}
  plain = micros() - plain;
  digitalWrite(OS0, HIGH); digitalWrite(OS1, HIGH);          // OS = 011: oversampling 8, latched at the end of this conversion
  convst();
  while (digitalRead(BUSY)) {}
  unsigned long t = micros();
  convst();                                                   // now with oversampling: 8 * 4 + 7 * 1 = 39 us
  while (digitalRead(BUSY)) {}
  t = micros() - t;
  long longer = (long)t - (long)plain;                       // 39 us - 4 us, micros() counts in steps of 4 us
  Serial.print("oversampled "); Serial.println(longer >= 31 && longer <= 39 ? "ok" : "bad");
  convst();
  SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE2));       // read V1, V2 during the conversion: previous results
  digitalWrite(CS, LOW);
  int d1 = word16(), d2 = word16();
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  int still = digitalRead(BUSY);
  while (digitalRead(BUSY)) {}
  Serial.print("during "); Serial.print(d1); Serial.print(' '); Serial.print(d2); Serial.print(" busy "); Serial.println(still);
  Serial.println("end");
}

void loop() {}
