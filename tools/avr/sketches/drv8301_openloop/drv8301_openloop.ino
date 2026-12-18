// DRV8301 with the Simple FOC library (2.4.0): the library's open-loop velocity example; before the PWM starts the
// DRV8301 is set up over SPI (nSCS D8, mode 1): PWM_MODE (6-PWM: BLDCDriver6PWM(3, 11, 5, 6, 9, 10, 7); with -DPWM3
// 3-PWM: BLDCDriver3PWM(3, 5, 9, 7)), OCP_MODE current limit, OC_ADJ_SET 24 (1.043 V), gain 10. EN_GATE (D7) is the
// driver's enable pin. PVDD 12 V, motor.loopFOC() in loop() as 2.4.0 needs. SPI.end() hands D11 back to the PWM.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SimpleFOC.h>
#include <SPI.h>

BLDCMotor motor = BLDCMotor(11);
#ifdef PWM3
BLDCDriver3PWM driver = BLDCDriver3PWM(3, 5, 9, 7);
#else
BLDCDriver6PWM driver = BLDCDriver6PWM(3, 11, 5, 6, 9, 10, 7);
#endif

const int CS = 8;
float target_velocity = 0;
Commander command = Commander(Serial);
void doTarget(char* cmd) { command.scalar(&target_velocity, cmd); }

uint16_t xfer(uint16_t w) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE1));
  digitalWrite(CS, LOW);
  uint16_t r = SPI.transfer16(w);
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  return r;
}

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);

  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(7, OUTPUT); digitalWrite(7, HIGH);       // EN_GATE
  delay(10);                                       // tSPI_READY
  SPI.begin();
#ifdef PWM3
  xfer((2 << 11) | (24 << 6) | (1 << 3));          // Control 1: 3-PWM
#else
  xfer((2 << 11) | (24 << 6));                     // Control 1: 6-PWM
#endif
  xfer(3 << 11);                                   // Control 2: gain 10, OCTW both
  xfer(0x8000 | (2 << 11));
  uint16_t c1 = xfer(0x8000);
  SPI.end();
  Serial.print("DRV8301 control1=");
  Serial.println(c1, HEX);

  driver.voltage_power_supply = 12;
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
