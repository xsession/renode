// PMTK command test for MediaTek GNSS modules (CDtop PA1616D / PA1010D, Adafruit Ultimate / Mini GPS) on
// SoftwareSerial (RX D4, TX D3) of an Arduino Uno. The command strings are the Adafruit_GPS library's
// (Adafruit_PMTK.h); the library itself is not installed, so the sentences are read here.
#include <SoftwareSerial.h>

SoftwareSerial ss(4, 3);
char ln[100];
uint8_t n;

bool readLine(unsigned long timeout) {
  unsigned long t0 = millis();
  while (millis() - t0 < timeout) {
    if (!ss.available()) continue;
    char x = ss.read();
    if (x == '$') n = 0;
    if (x == '\r' || x == '\n') { if (n) { ln[n] = 0; n = 0; return true; } continue; }
    if (n < sizeof(ln) - 1) ln[n++] = x;
  }
  return false;
}

bool starts(const char *p) { return strncmp(ln, p, strlen(p)) == 0; }
void noSum() { char *s = strchr(ln, '*'); if (s) *s = 0; }

// wait for a line starting with p; print it (without checksum) after tag
bool expect(const __FlashStringHelper *tag, const char *p, unsigned long timeout) {
  unsigned long t0 = millis();
  while (millis() - t0 < timeout) {
    if (!readLine(timeout)) break;
    if (starts(p)) { noSum(); Serial.print(tag); Serial.println(ln); return true; }
  }
  Serial.print(tag); Serial.println(F("none"));
  return false;
}

void send(const char *s) { while (ss.available()) ss.read(); ss.println(s); }

// which sentences arrive in ms; and the time step between two RMCs
void census(const __FlashStringHelper *tag, unsigned long ms) {
  bool gga = 0, rmc = 0, gsv = 0, gsa = 0, vtg = 0, gp = 0, gn = 0, pcd = 0;
  long t1 = -1, step = -1;
  unsigned long t0 = millis();
  while (millis() - t0 < ms && readLine(ms)) {
    if (strstr(ln, "GGA,")) gga = 1;
    if (strstr(ln, "GSA,")) gsa = 1;
    if (strstr(ln, "GSV,")) gsv = 1;
    if (strstr(ln, "VTG,")) vtg = 1;
    if (starts("$PCD,11,")) pcd = 1;
    if (strstr(ln, "RMC,")) {
      rmc = 1;
      if (starts("$GP")) gp = 1;
      if (starts("$GN")) gn = 1;
      // hhmmss.sss -> ms of the day
      const char *t = ln + 7;
      long now = ((t[0] - '0') * 10 + t[1] - '0') * 3600000L + ((t[2] - '0') * 10 + t[3] - '0') * 60000L +
                 ((t[4] - '0') * 10 + t[5] - '0') * 1000L + atol(t + 7);
      if (t1 >= 0 && step < 0) step = now - t1;
      t1 = now;
    }
  }
  Serial.print(tag); Serial.print(F(" gga=")); Serial.print(gga); Serial.print(F(" gsa=")); Serial.print(gsa);
  Serial.print(F(" gsv=")); Serial.print(gsv); Serial.print(F(" rmc=")); Serial.print(rmc); Serial.print(F(" vtg=")); Serial.print(vtg);
  Serial.print(F(" talker=")); Serial.print(gn ? "GN" : gp ? "GP" : "-"); Serial.print(F(" pcd=")); Serial.print(pcd);
  Serial.print(F(" step=")); Serial.println(step);
}

void setup() {
  Serial.begin(115200);
  ss.begin(9600);
  expect(F("boot: "), "$PMTK011", 500);
  expect(F("boot: "), "$PMTK010", 500);
  delay(2200);
  expect(F("gga: "), "$GNGGA", 1500);
  expect(F("rmc: "), "$GNRMC", 1500);
  census(F("default"), 2100);

  send("$PMTK605*31");
  expect(F("release: "), "$PMTK705", 1500);
  send("$PMTK314,0,1,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0*28");   // PMTK_SET_NMEA_OUTPUT_RMCGGA
  expect(F("ack314: "), "$PMTK001,314", 1500);
  send("$PMTK220,200*2C");                                      // PMTK_SET_NMEA_UPDATE_5HZ
  expect(F("ack220: "), "$PMTK001,220", 1500);
  census(F("rmcgga-5hz"), 1500);
  send("$PMTK220,50*1B");                                       // below 100 ms: refused
  expect(F("ack220-fast: "), "$PMTK001,220", 1500);
  send("$PMTK220,1000*1F");
  expect(F("ack220-1hz: "), "$PMTK001,220", 1500);
  send("$PMTK999*3B");                                          // no such command (checksum right)
  expect(F("ack999: "), "$PMTK001,999", 1500);
  send("$PMTK220,1000*1E");                                     // wrong checksum
  expect(F("bad-sum: "), "$PMTK001,220", 1500);

  send("$PMTK185,0*22");                                        // LOCUS start
  expect(F("locus-start: "), "$PMTK001,185", 1500);
  send("$PMTK183*38");
  expect(F("locus: "), "$PMTKLOG", 1500);
  send("$PMTK185,1*23");
  expect(F("locus-stop: "), "$PMTK001,185", 1500);

  send("$PMTK353,1,0,0,0,0*2A");                                // GPS only
  expect(F("ack353: "), "$PMTK001,353", 1500);
  census(F("gps-only"), 2100);
  send("$CDCMD,33,1*7C");                                       // antenna status (PA1616D)
  census(F("antenna"), 2100);

  send("$PMTK161,0*28");                                        // standby
  expect(F("standby: "), "$PMTK001,161", 1500);
  census(F("asleep"), 1500);
  ss.write(' ');                                                // any byte wakes it
  expect(F("wake: "), "$PMTK010", 1500);

  send("$PMTK251,38400*27");
  delay(50);
  ss.begin(38400);
  census(F("38400"), 2100);
  Serial.println(F("PMTK DONE"));
}

void loop() {}
