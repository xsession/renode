// Pulse and motion modules on the Uno (popular parts batch 4; MIT): KY-038 sound module AO -> A0, DO -> D2 (INT0),
// HC-020K slot sensor (20-slot disc) -> D3 (INT1), AM312 PIR -> D4. Every second: DO and slot pulses counted in it,
// the lowest A0 reading, the speed in rpm; PIR edges are printed with the time in tenths of a second.
volatile unsigned int snd = 0, slots = 0;
void onSound() { snd++; }
void onSlot() { slots++; }

void setup() {
  Serial.begin(115200);
  pinMode(2, INPUT); pinMode(3, INPUT); pinMode(4, INPUT);
  attachInterrupt(digitalPinToInterrupt(2), onSound, RISING);
  attachInterrupt(digitalPinToInterrupt(3), onSlot, RISING);
  Serial.println("pulse ready");
}

unsigned long next = 1000;
int lastPir = 0, lowest = 1023;

void loop() {
  int a = analogRead(A0);
  if (a < lowest) lowest = a;
  int pir = digitalRead(4);
  if (pir != lastPir) {
    lastPir = pir;
    Serial.print("pir="); Serial.print(pir); Serial.print(" t="); Serial.println((millis() + 50) / 100);
  }
  if (millis() >= next) {
    next += 1000;
    noInterrupts(); unsigned int s = snd, k = slots; snd = 0; slots = 0; interrupts();
    Serial.print("snd="); Serial.print(s); Serial.print(" a0min="); Serial.print(lowest);
    Serial.print(" slots="); Serial.print(k); Serial.print(" rpm="); Serial.println(k * 60UL / 20);
    lowest = 1023;
  }
}
