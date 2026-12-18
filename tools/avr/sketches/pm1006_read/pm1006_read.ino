// Cubic PM1006 (IKEA VINDRIKTNING particle sensor) on SoftwareSerial (RX D2 <- sensor TX, TX D3 -> sensor RX) of an
// Arduino Uno, the frames of revspace.nl/VINDRIKTNING and ESPHome's pm1006 component: request 11 02 0B 01 E1, answer
// 16 11 0B DF1..DF16 CS (sum of all bytes = 0), PM2.5 = DF3 x 256 + DF4. -DLISTEN=1: only listen, as an ESP tapped
// onto the sensor's TX inside a VINDRIKTNING does (the IKEA MCU asks every 20 s).
#include <SoftwareSerial.h>

SoftwareSerial pm(2, 3);
uint8_t f[24];

// read one answer frame; PM2.5 or -1 (timeout), -2 (bad checksum)
int readFrame(unsigned long timeout) {
  uint8_t n = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < timeout) {
    if (!pm.available()) continue;
    uint8_t b = pm.read();
    if (n == 0 && b != 0x16) continue;
    f[n++] = b;
    if (n >= 2 && n == f[1] + 3) {
      uint8_t s = 0;
      for (uint8_t i = 0; i < n; i++) s += f[i];
      if (s != 0) return -2;
      return f[5] << 8 | f[6];
    }
    if (n >= sizeof(f)) n = 0;
  }
  return -1;
}

void setup() {
  Serial.begin(115200);
  pm.begin(9600);
#if LISTEN
  for (int i = 0; i < 3; i++) {
    unsigned long t0 = millis();
    int v = readFrame(5000);
    Serial.print(F("heard pm2.5=")); Serial.print(v); Serial.print(F(" len=")); Serial.println(f[1]);
  }
#else
  const uint8_t req[] = {0x11, 0x02, 0x0B, 0x01, 0xE1};
  for (int i = 0; i < 2; i++) {
    pm.write(req, sizeof(req));
    int v = readFrame(500);
    Serial.print(F("pm2.5=")); Serial.print(v); Serial.print(F(" len=")); Serial.println(f[1]);
    delay(1000);
  }
  const uint8_t bad[] = {0x11, 0x02, 0x0B, 0x01, 0xE2};
  pm.write(bad, sizeof(bad));
  Serial.print(F("bad=")); Serial.println(readFrame(500));
#endif
  Serial.println(F("PM1006 DONE"));
}

void loop() {}
