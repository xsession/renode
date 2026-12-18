// HLW8012 power meter without a library (the HLW8012 library is not installed): SEL on D5, CF on D2, CF1 on D3.
// Each output's frequency is timed over 16 periods, and the data sheet's transfer functions are turned
// round: P = F_CF * 128 Vref^2 Rv / (48 fosc Rs), I = F_CF1 * 512 Vref / (24 fosc Rs) with SEL high (current),
// V = F_CF1 * 512 Vref Rv / (2 fosc) with SEL low (voltage). Rs = 1 mOhm, Rv = 2351 (5 x 470k + 1k over 1k).
// Copyright (c) 2026 embeddyn contributors. MIT License.
const int SEL = 5, CF = 2, CF1 = 3;
const float FOSC = 3579000.0, VREF = 2.43, RS = 0.001, RV = 2351.0;

// frequency from the time of 16 whole periods (rising edge to rising edge; 0 if the output does not move for 2 s)
float freq(int pin) {
  unsigned long t0 = 0, start = millis();
  int last = digitalRead(pin);
  for (int edges = -1; edges < 16;) {
    int now = digitalRead(pin);
    if (now && !last) {
      if (edges < 0) t0 = micros();
      edges++;
    }
    last = now;
    if (millis() - start > 2000) return 0;
  }
  return 16e6 / (float)(micros() - t0);
}

void setup() {
  Serial.begin(115200);
  pinMode(SEL, OUTPUT);
  pinMode(CF, INPUT);
  pinMode(CF1, INPUT);
}

void loop() {
  digitalWrite(SEL, HIGH);
  delay(20);
  float fi = freq(CF1);
  digitalWrite(SEL, LOW);
  delay(20);
  float fv = freq(CF1);
  float fp = freq(CF);
  float amps = fi * 512.0 * VREF / (24.0 * FOSC * RS);
  float volts = fv * 512.0 * VREF * RV / (2.0 * FOSC);
  float watts = fp * 128.0 * VREF * VREF * RV / (48.0 * FOSC * RS);
  Serial.print(F("V="));
  Serial.print(volts, 0);
  Serial.print(F(" I="));
  Serial.print(amps, 2);
  Serial.print(F(" P="));
  Serial.print(watts, 0);
  Serial.print(F(" PF="));
  Serial.println(volts * amps > 0 ? watts / (volts * amps) : 0, 2);
}
