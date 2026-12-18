// ISD1820 module: REC D2, PLAYE D3, PLAYL D4; RECLED -> D5 (input). Records 1.5 s, plays it edge-triggered, then
// level-triggered for 0.5 s. Copyright (c) 2026 embeddyn contributors. MIT License.
const int REC = 2, PLAYE = 3, PLAYL = 4, LED = 5;
void setup() {
  Serial.begin(115200);
  pinMode(REC, OUTPUT); pinMode(PLAYE, OUTPUT); pinMode(PLAYL, OUTPUT); pinMode(LED, INPUT);
  Serial.print(F("led idle=")); Serial.println(digitalRead(LED));
  digitalWrite(REC, HIGH);
  delay(100);
  Serial.print(F("led rec=")); Serial.println(digitalRead(LED));
  delay(1400);
  digitalWrite(REC, LOW);
  delay(10);
  digitalWrite(PLAYE, HIGH); delay(50); digitalWrite(PLAYE, LOW);
  unsigned long t0 = millis();
  while(digitalRead(LED) == HIGH && millis() - t0 < 3000) {}
  Serial.print(F("eom after ms=")); Serial.println((millis() - t0 + 50) / 100 * 100);
  delay(100);
  digitalWrite(PLAYL, HIGH); delay(500); digitalWrite(PLAYL, LOW);
  Serial.println(F("ISD DONE"));
}

void loop() {}
