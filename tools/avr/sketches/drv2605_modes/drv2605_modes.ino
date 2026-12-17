// DRV2605L: device ID, GO self-clearing and cancel, auto-calibration (time and results), diagnostics, the edge
// trigger on IN/TRIG (D3), DEV_RESET and the PWM input mode (left running), through the Adafruit library's register calls.
// Wiring: parts/drv2605_5a.repl.
#include <Wire.h>
#include "Adafruit_DRV2605.h"

Adafruit_DRV2605 drv;

void pr(const char *name, long v) {
  Serial.print(name);
  Serial.print("=");
  Serial.println(v);
}

// set GO and wait until it self-clears; returns the time it took in ms
long goAndWait() {
  unsigned long t = millis();
  drv.go();
  while (drv.readRegister8(DRV2605_REG_GO) & 1) {
  }
  return (long)(millis() - t);
}

void setup() {
  Serial.begin(115200);
  pinMode(3, OUTPUT);
  digitalWrite(3, LOW);
  if (!drv.begin()) {
    Serial.println("no DRV2605");
    while (1);
  }
  pr("ID", drv.readRegister8(DRV2605_REG_STATUS) >> 5);
  drv.selectLibrary(1);
  drv.setMode(DRV2605_MODE_INTTRIG);
  // effect 16 (1000 ms alert): GO stays set while it plays, clearing it cancels
  drv.setWaveform(0, 16);
  drv.setWaveform(1, 0);
  drv.go();
  delay(100);
  pr("GO playing", drv.readRegister8(DRV2605_REG_GO));
  drv.stop();
  pr("GO stopped", drv.readRegister8(DRV2605_REG_GO));
  // a 50 ms wait (WAIT bit, 5 x 10 ms) before effect 15 (750 ms alert): GO self-clears after the sequence
  drv.setWaveform(0, 0x80 | 5);
  drv.setWaveform(1, 15);
  drv.setWaveform(2, 0);
  pr("SEQ ms", goAndWait());
  // auto-calibration, AUTO_CAL_TIME = 3 (1000 ms)
  drv.setMode(DRV2605_MODE_AUTOCAL);
  drv.writeRegister8(DRV2605_REG_CONTROL4, 0x30);
  pr("CAL ms", goAndWait());
  pr("CAL DIAG", (drv.readRegister8(DRV2605_REG_STATUS) >> 3) & 1);
  pr("CAL COMP", drv.readRegister8(DRV2605_REG_AUTOCALCOMP));
  pr("CAL BEMF", drv.readRegister8(DRV2605_REG_AUTOCALEMP));
  pr("BEMF GAIN", drv.readRegister8(DRV2605_REG_FEEDBACK) & 3);
  // diagnostics
  drv.setMode(DRV2605_MODE_DIAGNOS);
  goAndWait();
  pr("DIAGNOSTIC", (drv.readRegister8(DRV2605_REG_STATUS) >> 3) & 1);
  // external edge trigger: a rising edge on IN/TRIG sets GO
  drv.setMode(DRV2605_MODE_EXTTRIGEDGE);
  drv.setWaveform(0, 47);
  drv.setWaveform(1, 0);
  digitalWrite(3, HIGH);
  pr("EDGE GO", drv.readRegister8(DRV2605_REG_GO));
  digitalWrite(3, LOW);
  delay(1000);
  pr("EDGE DONE", drv.readRegister8(DRV2605_REG_GO));
  // DEV_RESET: registers back to their reset values, standby
  drv.writeRegister8(DRV2605_REG_MODE, 0x80);
  pr("MODE after reset", drv.readRegister8(DRV2605_REG_MODE));
  pr("LIB after reset", drv.readRegister8(DRV2605_REG_LIBRARY));
  // PWM input (out of standby): 25% duty on IN/TRIG (D3, analogWrite 64/255)
  drv.setMode(DRV2605_MODE_PWMANALOG);
  analogWrite(3, 64);
  Serial.println("DONE");
}

void loop() {
}
