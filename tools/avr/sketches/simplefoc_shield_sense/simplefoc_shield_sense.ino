// SimpleFOC Shield v2 on an Uno with the Simple FOC library: the shield's inline current sense
// (InlineCurrentSense(0.01, 50, A0, A2), as the library's SimpleFOCShield v2 example) reads the phase currents while the
// driver holds a fixed voltage vector: Ua = 8 V, Ub = Uc = 4 V of 12 V. The rotor aligns and stops, so with no back-EMF
// the star point sits at (8 + 4 + 4) / 3 V and, with 5 ohm phases, ia = 2.667 / 5 = 0.533 A, ib = ic = -0.267 A.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SimpleFOC.h>

BLDCDriver3PWM driver = BLDCDriver3PWM(9, 5, 6, 8);
InlineCurrentSense current_sense = InlineCurrentSense(0.01f, 50.0f, A0, A2);

void setup() {
  Serial.begin(115200);
  driver.voltage_power_supply = 12;
  if (!driver.init()) { Serial.println(F("driver init failed")); return; }
  current_sense.linkDriver(&driver);
  driver.enable();
  driver.setPwm(0, 0, 0);
  if (!current_sense.init()) { Serial.println(F("sense init failed")); return; }
  driver.setPwm(8, 4, 4);
  _delay(1500);                                      // the rotor settles (SimpleFOC's _delay: timer 0 runs at 32 kHz)
  float a = 0, b = 0;
  for (int i = 0; i < 50; i++) { PhaseCurrent_s c = current_sense.getPhaseCurrents(); a += c.a; b += c.b; }
  a /= 50; b /= 50;
  int ma = (int)(a * 1000), mb = (int)(b * 1000);
  Serial.print(F("ia mA=")); Serial.println(ma);
  Serial.print(F("ib mA=")); Serial.println(mb);
  // the ADC step is 5 V / 1024 / 0.5 V/A = 9.8 mA
  Serial.println(abs(ma - 533) <= 20 && abs(mb + 267) <= 20 ? F("SENSE OK") : F("SENSE BAD"));
  driver.disable();
  _delay(10);
  PhaseCurrent_s c = current_sense.getPhaseCurrents();
  Serial.println(fabs(c.a) < 0.03 && fabs(c.b) < 0.03 ? F("OFF OK") : F("OFF BAD"));
  Serial.println(F("SHIELD DONE"));
}

void loop() {}
