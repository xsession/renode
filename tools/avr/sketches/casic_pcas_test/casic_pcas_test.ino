// CASIC $PCAS command test (Quectel L76K / AT6558R receivers) on SoftwareSerial (RX D4, TX D3) of an Arduino Uno,
// written from the L76K protocol specification and the CASIC specification (no library speaks $PCAS).
#include <SoftwareSerial.h>

SoftwareSerial ss(4, 3);
char ln[100];
uint8_t n;

void pcas(const char *body) {   // body without $ and checksum
  uint8_t c = 0;
  for (const char *p = body; *p; p++) c ^= *p;
  char buf[8];
  snprintf(buf, sizeof(buf), "*%02X\r\n", c);
  ss.print('$'); ss.print(body); ss.print(buf);
}

// next complete line (without CR/LF) within the timeout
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

// which sentence types came in ms milliseconds (1 = at least one)
void census(const __FlashStringHelper *tag, unsigned long ms) {
  int gga = 0, rmc = 0, gsv = 0, glgsv = 0, bdgsv = 0, other = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    if (!readLine(ms)) break;
    if (strstr(ln, "GGA,")) gga++;
    else if (strstr(ln, "RMC,")) rmc++;
    else if (strstr(ln, "GSV,")) { gsv++; if (starts("$GLGSV")) glgsv++; if (starts("$BDGSV")) bdgsv++; }
    else other++;
  }
  Serial.print(tag); Serial.print(F(" gga=")); Serial.print(gga > 0); Serial.print(F(" rmc=")); Serial.print(rmc > 0);
  Serial.print(F(" gsv=")); Serial.print(gsv > 0); Serial.print(F(" gl=")); Serial.print(glgsv > 0); Serial.print(F(" bd=")); Serial.print(bdgsv > 0);
  Serial.print(F(" other=")); Serial.println(other > 0);
}

void setup() {
  Serial.begin(115200);
  ss.begin(9600);
  delay(2600);   // past the first fix
  // the first GGA after the fix, without its checksum
  while (readLine(1500)) if (strstr(ln, "GGA,")) { char *s = strchr(ln, '*'); if (s) *s = 0; Serial.print(F("gga: ")); Serial.println(ln); break; }
  while (readLine(1500)) if (strstr(ln, "RMC,")) { char *s = strchr(ln, '*'); if (s) *s = 0; Serial.print(F("rmc: ")); Serial.println(ln); break; }
  delay(1100);
  while (ss.available()) ss.read();

  pcas("PCAS06,0");
  bool sw = false;
  unsigned long t0 = millis();
  while (!sw && millis() - t0 < 1200 && readLine(1200)) if (starts("$GPTXT,01,01,02,SW=")) { sw = true; char *s = strchr(ln, '*'); if (s) *s = 0; Serial.print(F("version: ")); Serial.println(ln + 16); }
  if (!sw) Serial.println(F("version: none"));

  census(F("default"), 2000);
  pcas("PCAS04,5");   // GPS + GLONASS
  delay(1200);
  census(F("gps+glo"), 2000);
  pcas("PCAS03,0,0,0,0,1,0,0,0,0,0,,,0,0");   // RMC only
  delay(1200);
  census(F("rmc-only"), 2000);
  pcas("PCAS10,8");   // output off
  delay(1200);
  census(F("off"), 2000);
  pcas("PCAS10,9");
  pcas("PCAS01,3");   // 38400 bps
  delay(100);
  ss.begin(38400);
  delay(1200);
  census(F("38400"), 2000);
  Serial.println(F("PCAS DONE"));
}

void loop() {}
