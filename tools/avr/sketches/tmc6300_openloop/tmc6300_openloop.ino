// TMC6300 (six-line control) with the Simple FOC library (2.4.0): the library's open-loop velocity example with a
// BLDCDriver6PWM on the Uno's six PWM pins (phase A 3/11 on timer 2, B 5/6 on timer 0, C 9/10 on timer 1, as the
// library's 6PWM documentation pairs them), VS 8 V, 3 V limit, motor.loopFOC() in loop() as 2.4.0 needs.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SimpleFOC.h>

BLDCMotor motor = BLDCMotor(11);
BLDCDriver6PWM driver = BLDCDriver6PWM(3, 11, 5, 6, 9, 10);

float target_velocity = 0;
Commander command = Commander(Serial);
void doTarget(char* cmd) { command.scalar(&target_velocity, cmd); }

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);
  driver.voltage_power_supply = 8;
  driver.voltage_limit = 6;
  if(!driver.init()){
    Serial.println("Driver init failed!");
    return;
  }
  motor.linkDriver(&driver);
  motor.voltage_limit = 3;
  motor.controller = MotionControlType::velocity_openloop;
  if(!motor.init()){
    Serial.println("Motor init failed!");
    return;
  }
  command.add('T', doTarget, "target velocity");
  Serial.println("Motor ready!");
  _delay(1000);
}

void loop() {
  motor.move(target_velocity);
  motor.loopFOC();
  command.run();
}
