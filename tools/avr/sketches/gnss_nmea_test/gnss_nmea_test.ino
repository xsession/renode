// A GNSS receiver on SoftwareSerial (RX D4, TX D3) of an Arduino Uno, parsed with TinyGPSPlus: the standard
// fields (RMC/GGA) plus TinyGPSCustom fields for what TinyGPSPlus does not decode (fix quality, GSA system ID,
// satellites in view per GNSS, RMC mode, antenna text). After RUN_MS it prints one "name=value" per line.
// Build with -DGPS_BAUD=... (default 9600).
#include <TinyGPSPlus.h>
#include <SoftwareSerial.h>

#ifndef GPS_BAUD
#define GPS_BAUD 9600
#endif
#ifndef RUN_MS
#define RUN_MS 4500
#endif

SoftwareSerial ss(4, 3);
TinyGPSPlus gps;
TinyGPSCustom quality(gps, "GNGGA", 6);
TinyGPSCustom gsaSys(gps, "GNGSA", 18);
TinyGPSCustom gsaFix(gps, "GNGSA", 2);
TinyGPSCustom gpView(gps, "GPGSV", 3);
TinyGPSCustom bdView(gps, "BDGSV", 3);
TinyGPSCustom gbView(gps, "GBGSV", 3);
TinyGPSCustom glView(gps, "GLGSV", 3);
TinyGPSCustom gaView(gps, "GAGSV", 3);
TinyGPSCustom rmcMode(gps, "GNRMC", 12);
TinyGPSCustom rmcNav(gps, "GNRMC", 13);
TinyGPSCustom vtgMode(gps, "GNVTG", 9);
TinyGPSCustom zdaYear(gps, "GNZDA", 4);
TinyGPSCustom antenna(gps, "GPTXT", 4);

void setup() {
  Serial.begin(115200);
  ss.begin(GPS_BAUD);
  unsigned long t0 = millis();
  uint32_t lastFailed = 0, failedAtStart = 0;
  bool started = false;
  while (millis() - t0 < RUN_MS) {
    // a sentence the receiver started before the sketch listened arrives cut: not counted
    if (!started && millis() - t0 >= 200) { started = true; failedAtStart = gps.failedChecksum(); }
    while (ss.available()) {
      char c = ss.read();
      gps.encode(c);
#ifdef DEBUG_FAIL
      if (gps.failedChecksum() != lastFailed) { lastFailed = gps.failedChecksum(); Serial.print(F("failed at ")); Serial.println(millis()); }
#endif
    }
  }

  Serial.print(F("lat=")); Serial.println(gps.location.lat(), 6);
  Serial.print(F("lng=")); Serial.println(gps.location.lng(), 6);
  Serial.print(F("valid=")); Serial.println(gps.location.isValid());
  Serial.print(F("sats=")); Serial.println(gps.satellites.value());
  Serial.print(F("hdop=")); Serial.println(gps.hdop.hdop(), 2);
  Serial.print(F("alt=")); Serial.println(gps.altitude.meters(), 2);
  Serial.print(F("speed-kmph=")); Serial.println(gps.speed.kmph(), 2);
  Serial.print(F("course=")); Serial.println(gps.course.deg(), 2);
  char buf[32];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d", gps.date.year(), gps.date.month(), gps.date.day(),
           gps.time.hour(), gps.time.minute(), gps.time.second());
  Serial.print(F("utc=")); Serial.println(buf);
  Serial.print(F("quality=")); Serial.println(quality.value());
  Serial.print(F("gsa-fix=")); Serial.println(gsaFix.value());
  Serial.print(F("gsa-system=")); Serial.println(gsaSys.value());
  Serial.print(F("gp-view=")); Serial.println(gpView.value());
  Serial.print(F("bd-view=")); Serial.println(bdView.value());
  Serial.print(F("gb-view=")); Serial.println(gbView.value());
  Serial.print(F("gl-view=")); Serial.println(glView.value());
  Serial.print(F("ga-view=")); Serial.println(gaView.value());
  Serial.print(F("rmc-mode=")); Serial.println(rmcMode.value());
  Serial.print(F("rmc-nav=")); Serial.println(rmcNav.value());
  Serial.print(F("vtg-mode=")); Serial.println(vtgMode.value());
  Serial.print(F("zda-year=")); Serial.println(zdaYear.value());
  Serial.print(F("antenna=")); Serial.println(antenna.value());
  Serial.print(F("with-fix=")); Serial.println(gps.sentencesWithFix());
  Serial.print(F("passed=")); Serial.println(gps.passedChecksum());
  Serial.print(F("failed=")); Serial.println(gps.failedChecksum() - failedAtStart);
  Serial.println(F("GNSS TEST DONE"));
}

void loop() {}
