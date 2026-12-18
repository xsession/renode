// Current, temperature and field sensors on the Uno's analog inputs (popular parts batch 4; MIT).
// A0 INA169 breakout (0.1 Ohm, 10 kOhm: 1 V/A), A1 ACS758LCB-050B (40 mV/A, zero VCC/2), A2 ACS723-05AB (400 mV/A),
// A3 ACS758LCB-100U (40 mV/A, zero 0.12 VCC), A4 AD8495 breakout (1.25 V + 5 mV/C), A5 SS49E (2.5 V + 1.4 mV/G).
// The conversions are the data sheets' nominal transfer functions; A1 is also read as rms over 200 ms (AC current).
const float VREF = 5.0;

float volts(int raw) { return raw * VREF / 1024.0; }

void setup() {
  Serial.begin(115200);
  Serial.println("analog current ready");
}

void loop() {
  int a[6];
  for (int i = 0; i < 6; i++) a[i] = analogRead(A0 + i);
  double sum = 0; long n = 0;
  unsigned long t0 = micros();
  while (micros() - t0 < 200000UL) {
    float i1 = (volts(analogRead(A1)) - 2.5) / 0.040;
    sum += i1 * i1; n++;
  }
  Serial.print("ina="); Serial.print(volts(a[0]) / 1.0, 2);
  Serial.print(" acs758="); Serial.print((volts(a[1]) - 2.5) / 0.040, 1);
  Serial.print(" acs723="); Serial.print((volts(a[2]) - 2.5) / 0.400, 2);
  Serial.print(" acs100u="); Serial.print((volts(a[3]) - 0.6) / 0.040, 1);
  Serial.print(" tc="); Serial.print((volts(a[4]) - 1.25) / 0.005, 1);
  Serial.print(" hall="); Serial.print((volts(a[5]) - 2.5) / 0.0014, 0);
  Serial.print(" rms="); Serial.print(sqrt(sum / n), 1);
  Serial.print(" raw="); for (int i = 0; i < 6; i++) { Serial.print(a[i]); Serial.print(i < 5 ? "," : "\n"); }
}
