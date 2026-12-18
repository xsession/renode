// Three IR2110 drivers: HIN/LIN A = D9/D10, HIN/LIN B = D11/D4, HIN/LIN C = D7/D8, SD (shared) = D12. A high, B low,
// then LIN A as well (shoot-through: the IR2110 has no interlock), SD high (all off), SD low.
// Copyright (c) 2026 embeddyn contributors. MIT License.
const uint8_t PINS[7] = {9, 10, 11, 4, 7, 8, 12};
void setup() {
  Serial.begin(115200);
  for (uint8_t k = 0; k < 7; k++) pinMode(PINS[k], OUTPUT);
  digitalWrite(9, HIGH); delay(1);
  digitalWrite(4, HIGH); delay(1);
  digitalWrite(10, HIGH); delay(1);
  digitalWrite(10, LOW); delay(1);
  digitalWrite(12, HIGH); delay(1);
  digitalWrite(12, LOW); delay(1);
  Serial.println(F("IR2110 DONE"));
}
void loop() {}
