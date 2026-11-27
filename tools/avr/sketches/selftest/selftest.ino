// AVR platform self-test: Serial, millis/micros/delay, digital I/O, PWM, ADC, EEPROM, interrupts.
// Prints one line per check and "SELFTEST DONE".
// Copyright (c) 2026 embeddyn contributors. MIT License.
// (arduino-cli's library discovery does not see includes behind __has_include)
#if defined(ARDUINO_ARCH_AVR) || defined(ARDUINO_ARCH_MEGAAVR)
#include <EEPROM.h>
#define HAVE_EEPROM 1
#endif

// boards whose Serial is native USB can run the test on Serial1 (-DSELFTEST_SERIAL1)
#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

volatile unsigned int int0Count = 0;
void onInt0() { int0Count++; }

void setup() {
  Serial.begin(115200);
  Serial.println(F("SELFTEST START"));
  // ASCII table excerpt (as the IDE example prints it)
  for (int c = 33; c < 38; c++) {
    Serial.write(c); Serial.print(F(", dec: ")); Serial.print(c);
    Serial.print(F(", hex: ")); Serial.print(c, HEX);
    Serial.print(F(", oct: ")); Serial.print(c, OCT);
    Serial.print(F(", bin: ")); Serial.println(c, BIN);
  }
  unsigned long m0 = millis(), u0 = micros();
  delay(250);
  unsigned long m1 = millis(), u1 = micros();
  Serial.print(F("delay250 millis=")); Serial.print(m1 - m0);
  Serial.print(F(" micros=")); Serial.println(u1 - u0);
  unsigned long t = micros();
  delayMicroseconds(1000);
  Serial.print(F("delayMicroseconds1000=")); Serial.println(micros() - t);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);
  Serial.print(F("led=")); Serial.println(digitalRead(LED_BUILTIN));
  pinMode(7, INPUT_PULLUP);
  Serial.print(F("pullup7=")); Serial.println(digitalRead(7));
  analogWrite(6, 128);
#ifdef TCCR0A
  Serial.print(F("analogWrite6 TCCR0A=")); Serial.println(TCCR0A, HEX);
#endif
  Serial.print(F("A0=")); Serial.println(analogRead(A0));
  Serial.print(F("A1=")); Serial.println(analogRead(A1));
#ifdef HAVE_EEPROM
  EEPROM.write(10, 0x5A);
  Serial.print(F("eeprom10=")); Serial.println(EEPROM.read(10), HEX);
#endif
  pinMode(2, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(2), onInt0, FALLING);
  Serial.println(F("waiting for INT0"));
  unsigned long w = millis();
  while (int0Count < 3 && millis() - w < 2000) { }
  Serial.print(F("int0Count=")); Serial.println(int0Count);
  float f = 3.14159f * 2.0f;
  Serial.print(F("float=")); Serial.println(f, 4);
  Serial.println(F("SELFTEST DONE"));
}

void loop() {
  digitalWrite(LED_BUILTIN, (millis() / 500) & 1);
}
