// MH-Z19B through the MH-Z19 library on SoftwareSerial (RX D10 <- sensor TX, TX D11 -> sensor RX):
// ABC off, range, zero and span calibration, the PWM output (D7) and a zero calibration with HD (D8) held low.
#include <Arduino.h>
#include "MHZ19.h"
#include <SoftwareSerial.h>

MHZ19 mhz;
SoftwareSerial ss(10, 11);

void setup() {
  Serial.begin(9600);
  pinMode(8, INPUT);              // HD released (pulled up in the sensor)
  ss.begin(9600);
  mhz.begin(ss);
  mhz.autoCalibration(false);
  Serial.print("ABC: "); Serial.println(mhz.getABC() ? "ON" : "OFF");
  mhz.setRange(2000);
  Serial.print("Range: "); Serial.println(mhz.getRange());
  Serial.print("CO2 start: "); Serial.println(mhz.getCO2());
  Serial.print("CO2 limited: "); Serial.println(mhz.getCO2(false));
  mhz.calibrate();
  Serial.print("CO2 after zero: "); Serial.println(mhz.getCO2());
  while (digitalRead(7)) {}       // time one high phase of the PWM output by its edges
  while (!digitalRead(7)) {}
  unsigned long t0 = micros();
  while (digitalRead(7)) {}
  unsigned long th = micros() - t0;
  Serial.print("PWM ppm: "); Serial.println((long)(2000.0 * (th / 1000.0 - 2) / 1000.0 + 0.5));
  while (millis() < 6000) {}       // the true CO2 rises at 5 s
  Serial.print("CO2 later: "); Serial.println(mhz.getCO2());
  mhz.zeroSpan(2000);
  Serial.print("CO2 after span: "); Serial.println(mhz.getCO2());
  pinMode(8, OUTPUT);
  digitalWrite(8, LOW);            // HD low for 7.5 s: zero calibration
  delay(7500);
  pinMode(8, INPUT);
  Serial.print("CO2 after HD: "); Serial.println(mhz.getCO2());
  Serial.println("done");
}

void loop() {}
