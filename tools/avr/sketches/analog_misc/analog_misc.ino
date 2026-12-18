// SCT-013-000 on A0 and SCT-013-030 on A1 (rms current over ten 50 Hz cycles, offset removed, as an energy monitor does it:
// ICAL = turns / burden = 2000 / 33 for the 000, 30 A per volt for the 030), TEMT6000 on A2 (raw code), a 10k B3950 NTC
// module on A3 (temperature by the B equation, NTC on the VCC side), an A3144 Hall switch on D3 (pull-up).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <math.h>

float irms(int pin, float ical) {
  // ten whole 50 Hz cycles: the mean is the bias, the rms of the rest the current
  unsigned long start = micros();
  long n = 0, sum = 0;
  float sq = 0;
  while (micros() - start < 200000UL) {
    int v = analogRead(pin);
    sum += v;
    sq += (float)v * v;
    n++;
  }
  float mean = (float)sum / n;
  return sqrt(sq / n - mean * mean) * (5.0 / 1024.0) * ical;
}

void setup() {
  Serial.begin(115200);
  pinMode(3, INPUT_PULLUP);
}

void loop() {
  float i0 = irms(A0, 2000.0 / 33.0);
  float i1 = irms(A1, 30.0);
  int light = analogRead(A2);
  int code = analogRead(A3);
  float r = 10000.0 * (1023.0 / code - 1.0);
  float t = 1.0 / (1.0 / 298.15 + log(r / 10000.0) / 3950.0) - 273.15;
  Serial.print(F("ct="));
  Serial.print(i0, 1);
  Serial.print(F(" ct30="));
  Serial.print(i1, 1);
  Serial.print(F(" light="));
  Serial.print(light);
  Serial.print(F(" ntc="));
  Serial.print(code);
  Serial.print(F(" t="));
  Serial.print(t, 1);
  Serial.print(F(" hall="));
  Serial.println(digitalRead(3));
}
