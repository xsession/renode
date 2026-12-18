// DRV8323S (default) or DRV8316R (-DCHIP8316) with the Simple FOC library (2.4.0): the library's open-loop velocity
// example; before the PWM starts the chip is set up over SPI (nSCS D8, mode 1) and its PWM mode read back: 6x with
// BLDCDriver6PWM(3, 11, 5, 6, 9, 10), or with -DPWM3 3x with BLDCDriver3PWM(3, 5, 9, 11, 6, 10) (INHx = PWM, INLx = the
// library's per-phase enable pins, as 3x mode reads them). ENABLE / nSLEEP (D7) high. VM 12 V, motor.loopFOC() in loop().
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SimpleFOC.h>
#include <SPI.h>

BLDCMotor motor = BLDCMotor(11);
#ifdef PWM3
BLDCDriver3PWM driver = BLDCDriver3PWM(3, 5, 9, 11, 6, 10);
#else
BLDCDriver6PWM driver = BLDCDriver6PWM(3, 11, 5, 6, 9, 10);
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

#ifdef CHIP8316
uint16_t word16(bool read, uint8_t a, uint8_t d) {
  uint16_t w = (read ? 0x8000 : 0) | ((uint16_t)a << 9) | d;
  uint8_t ones = 0;
  for(uint16_t x = w; x; x >>= 1) ones += x & 1;
  return (ones & 1) ? (w | 0x100) : w;
}
#endif

void setup() {
  Serial.begin(115200);
  SimpleFOCDebug::enable(&Serial);

  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(7, OUTPUT); digitalWrite(7, HIGH);       // ENABLE / nSLEEP
  delay(2);                                        // tWAKE (1 ms max)
  SPI.begin();
#ifdef CHIP8316
#ifdef PWM3
  xfer(word16(false, 4, 0x60 | 4));                // CTRL2: 3x mode
#else
  xfer(word16(false, 4, 0x60));                    // CTRL2: 6x mode
#endif
  xfer(word16(false, 4, 0x61 | (xfer(word16(true, 4, 0)) & 6)));   // CLR_FLT (the NPOR after the wake-up)
  uint16_t mode = xfer(word16(true, 4, 0));
#else
#ifdef PWM3
  xfer((2 << 11) | (1 << 5));                      // Driver Control: 3x mode
#else
  xfer(2 << 11);                                   // Driver Control: 6x mode
#endif
  uint16_t mode = xfer(0x8000 | (2 << 11)) & 0x7FF;
#endif
  SPI.end();
  Serial.print("mode reg=");
  Serial.println(mode, HEX);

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
