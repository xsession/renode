// Light, UV, gas and water-quality modules on the Mega's analog inputs (popular parts batch 4; MIT).
// A0 ML8511 (EN on D8), A1 MiCS-5524 (EN on D9, high = heater off), A2..A4 MiCS-6814 RED/OX/NH3, A5 MQ-6, A6 MQ-131,
// A7 GL5528 LDR module (DO D22), A8 KY-026 flame (DO D23), A9 DFRobot TDS SEN0244, A10 DFRobot pH SEN0161,
// A11 PH-4502C (DO D24). Conversions: ML8511 line through 1.0 V dark and 2.2 V at 10 mW/cm2; TDS and SEN0161 pH as
// DFRobot's sample code (25 C); PH-4502C 2.5 V at pH 7, -0.1775 V/pH (3 x 59.16 mV).
float volts(int raw) { return raw * 5.0 / 1024.0; }

void setup() {
  Serial.begin(115200);
  pinMode(8, OUTPUT); digitalWrite(8, HIGH);
  pinMode(9, OUTPUT); digitalWrite(9, LOW);
  pinMode(22, INPUT); pinMode(23, INPUT); pinMode(24, INPUT);
  Serial.println("env ready");
}

void loop() {
  unsigned long t = millis();
  digitalWrite(8, t < 2000 ? HIGH : LOW);
  digitalWrite(9, t < 2500 ? LOW : HIGH);
  delay(5);
  int a[12];
  for (int i = 0; i < 12; i++) a[i] = analogRead(A0 + i);
  float v = volts(a[9]);
  float tds = (133.42 * v * v * v - 255.86 * v * v + 857.39 * v) * 0.5;
  Serial.print("raw=");
  for (int i = 0; i < 12; i++) { Serial.print(a[i]); Serial.print(i < 11 ? "," : " "); }
  Serial.print("do="); Serial.print(digitalRead(22)); Serial.print(digitalRead(23)); Serial.print(digitalRead(24));
  Serial.print(" uv="); Serial.print((volts(a[0]) - 1.0) / 0.12, 1);
  Serial.print(" tds="); Serial.print(tds, 0);
  Serial.print(" ph="); Serial.print(3.5 * volts(a[10]), 2);
  Serial.print(" ph2="); Serial.println(7 + (2.5 - volts(a[11])) / 0.1775, 2);
  delay(200);
}
