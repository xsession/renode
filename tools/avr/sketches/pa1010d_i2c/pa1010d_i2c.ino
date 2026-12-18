// PA1010D on I2C (address 0x10) of an Arduino Uno, read as the Adafruit_GPS library does it (32-byte reads, LF not
// preceded by CR is filler) and parsed with TinyGPSPlus; a PMTK command written over I2C (each byte in its own
// transfer, as Adafruit_GPS writes) turns the output down to RMC only.
#include <Wire.h>
#include <TinyGPSPlus.h>

TinyGPSPlus gps;
char last = 0;
unsigned long rmc = 0, gga = 0, filler = 0, chars = 0;
char ln[100];
uint8_t n;

void feed(char c) {
  chars++;
  gps.encode(c);
  if (c == '$') n = 0;
  if (n < sizeof(ln) - 1) ln[n++] = c;
  if (c == '\n') {
    ln[n] = 0;
    if (strstr(ln, "RMC,")) rmc++;
    if (strstr(ln, "GGA,")) gga++;
    n = 0;
  }
}

void poll() {
  Wire.requestFrom(0x10, 32);
  while (Wire.available()) {
    char c = Wire.read();
    if (c == 0x0A && last != 0x0D) { filler++; last = c; continue; }
    last = c;
    feed(c);
  }
}

void run(unsigned long ms) {
  unsigned long t0 = millis();
  while (millis() - t0 < ms) { poll(); delay(5); }
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  run(4000);
  Serial.print(F("lat=")); Serial.println(gps.location.lat(), 6);
  Serial.print(F("lng=")); Serial.println(gps.location.lng(), 6);
  Serial.print(F("sats=")); Serial.println(gps.satellites.value());
  Serial.print(F("alt=")); Serial.println(gps.altitude.meters(), 1);
  Serial.print(F("passed=")); Serial.print(gps.passedChecksum() > 10); Serial.print(F(" failed=")); Serial.println(gps.failedChecksum());
  Serial.print(F("filler=")); Serial.println(filler > 0);
  const char *cmd = "$PMTK314,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0*29\r\n";   // PMTK_SET_NMEA_OUTPUT_RMCONLY
  for (const char *p = cmd; *p; p++) { Wire.beginTransmission(0x10); Wire.write(*p); Wire.endTransmission(); }
  run(1500);
  rmc = gga = 0;
  run(2500);
  Serial.print(F("rmc-only rmc=")); Serial.print(rmc > 0); Serial.print(F(" gga=")); Serial.println(gga);
  Serial.println(F("I2C DONE"));
}

void loop() {}
