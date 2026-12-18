// MH-Z14A analog and PWM outputs on an Arduino Uno: Vo on A0 (0.4-2 V = 0-range ppm, Cppm = (Vo - 0.4) x range / 1.6)
// and PWM on D7 (Cppm = range x (TH - 2 ms) / (TH + TL - 4 ms)), from the Winsen MH-Z14A manuals; range 5000 ppm.
void report() {
  long sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(A0);
  float raw = sum / 16.0;
  float v = raw * 5.0 / 1024;
  long ppmA = (long)((v - 0.4) * 5000 / 1.6 + 0.5);
  unsigned long th = pulseIn(7, HIGH, 2500000UL);
  unsigned long tl = pulseIn(7, LOW, 2500000UL);
  long ppmP = (long)(5000.0 * (th / 1000.0 - 2) / ((th + tl) / 1000.0 - 4) + 0.5);
  Serial.print(F("adc=")); Serial.print((int)(raw + 0.5));
  Serial.print(F(" analog-ppm=")); Serial.print(ppmA / 10 * 10);   // to 10 ppm: one ADC step is 15 ppm
  Serial.print(F(" pwm-ppm=")); Serial.println(ppmP);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  report();
  delay(1500);
  report();
  Serial.println(F("MHZ14A DONE"));
}

void loop() {}
