// PMS5003 raw frames on SoftwareSerial (RX D2 <- sensor TX, TX D3 -> sensor RX), SET on D4:
// prints every word of a checked frame, then sleeps the sensor with SET low and checks that it is silent.
#include <SoftwareSerial.h>
SoftwareSerial pms(2, 3);
uint8_t f[32];

bool readFrame(unsigned long timeout) {
  unsigned long t0 = millis();
  uint8_t n = 0;
  while (millis() - t0 < timeout) {
    if (!pms.available()) continue;
    uint8_t c = pms.read();
    if ((n == 0 && c != 0x42) || (n == 1 && c != 0x4D)) { n = 0; continue; }
    f[n++] = c;
    if (n == 32) {
      uint16_t sum = 0;
      for (uint8_t i = 0; i < 30; i++) sum += f[i];
      return sum == ((f[30] << 8) | f[31]) && f[2] == 0 && f[3] == 28;
    }
  }
  return false;
}

uint16_t w(uint8_t i) { return (f[4 + 2 * i] << 8) | f[5 + 2 * i]; }

void setup() {
  Serial.begin(9600);
  pinMode(4, OUTPUT);
  digitalWrite(4, HIGH);
  pms.begin(9600);
  if (readFrame(4000)) {
    Serial.print("CF1 "); Serial.print(w(0)); Serial.print(' '); Serial.print(w(1)); Serial.print(' '); Serial.println(w(2));
    Serial.print("ATM "); Serial.print(w(3)); Serial.print(' '); Serial.print(w(4)); Serial.print(' '); Serial.println(w(5));
    Serial.print("CNT");
    for (uint8_t i = 6; i < 12; i++) { Serial.print(' '); Serial.print(w(i)); }
    Serial.println();
  } else {
    Serial.println("no frame");
  }
  digitalWrite(4, LOW);           // SET low: sleep
  delay(100);
  while (pms.available()) pms.read();
  delay(5000);
  Serial.print("asleep bytes: "); Serial.println(pms.available());
  digitalWrite(4, HIGH);          // wake
  Serial.println(readFrame(4000) ? "awake frame ok" : "awake no frame");
}

void loop() {}
