// Actuator wiring test: A4988 (STEP D3, DIR D4) driven by AccelStepper, L298N channel A (ENA D9 PWM,
// IN1 D8, IN2 D7), relay on D2, 74HC595 (DS D11, SHCP D13, STCP D12) via shiftOut.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <AccelStepper.h>

AccelStepper stepper(AccelStepper::DRIVER, 3, 4);

void setup() {
  Serial.begin(115200);
  stepper.setMaxSpeed(1000);
  stepper.setAcceleration(500);
  stepper.moveTo(200);
  pinMode(8, OUTPUT); pinMode(7, OUTPUT);
  digitalWrite(8, HIGH); digitalWrite(7, LOW);
  analogWrite(9, 191);
  pinMode(2, OUTPUT);
  digitalWrite(2, HIGH);
  pinMode(11, OUTPUT); pinMode(12, OUTPUT); pinMode(13, OUTPUT);
  digitalWrite(12, LOW);
  shiftOut(11, 13, MSBFIRST, 0xA5);
  digitalWrite(12, HIGH);
  Serial.println(F("ACTUATORS READY"));
}

void loop() {
  stepper.run();
}
