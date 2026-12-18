// DFRobot C4001 (SEN0610) over UART on an Uno (SoftwareSerial D10 RX / D11 TX at 9600, as the DFRobot_C4001 library
// does on an Uno), OUT on D2. Own sketch (the library is not installed) sending the library's text commands without a
// terminator, 100 ms apart, and parsing replies as it does: "Res..." then space-separated numbers, $DFHPD presence at
// the 8th character, $DFDMD fields 1, 3, 4, 5.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SoftwareSerial.h>
SoftwareSerial radar(10, 11);
char buf[160];
int blen;

// collects what arrives for ms milliseconds
void collect(unsigned long ms) {
  unsigned long t = millis();
  blen = 0;
  while (millis() - t < ms) {
    while (radar.available() && blen < (int)sizeof(buf) - 1) buf[blen++] = radar.read();
  }
  buf[blen] = 0;
}

void cmd(const char *text) {
  radar.print(text);
  collect(100);
}

// a getter as the library's wRCMD: stop, command, read 200 ms, the numbers after "Res", start
float r1, r2, r3;
bool get(const char *text) {
  cmd("sensorStop");
  radar.print(text);
  collect(200);
  char *p = strstr(buf, "Res");
  r1 = r2 = r3 = 0;
  if (p == NULL) return false;
  p = strchr(p, ' ');
  if (p) { r1 = atof(p + 1); p = strchr(p + 1, ' '); }
  if (p) { r2 = atof(p + 1); p = strchr(p + 1, ' '); }
  if (p) { r3 = atof(p + 1); }
  cmd("sensorStart");
  return true;
}

void stream(const char *tag) {
  collect(250);
  Serial.print(tag);
  char *p = strstr(buf, "$DFHPD");
  if (p) { Serial.print(F(" exist=")); Serial.print(p[7]); }
  p = strstr(buf, "$DFDMD");
  if (p) {
    char *f[8];
    int n = 0;
    for (char *q = strtok(p, ","); q && n < 8; q = strtok(NULL, ",")) f[n++] = q;
    if (n >= 6) {
      Serial.print(F(" n=")); Serial.print(atoi(f[1]));
      Serial.print(F(" range=")); Serial.print(lround(atof(f[3]) * 100));
      Serial.print(F(" speed=")); Serial.print(lround(atof(f[4]) * 100));
      Serial.print(F(" energy=")); Serial.print(atol(f[5]));
    }
  }
  if (!strchr(buf, '$')) Serial.print(F(" quiet"));
  Serial.print(F(" out=")); Serial.println(digitalRead(2));
}

void setup() {
  Serial.begin(115200);
  radar.begin(9600);
  pinMode(2, INPUT);
  delay(200);
  stream("start");
  cmd("sensorStop");
  Serial.print(F("stop echo=")); Serial.print(strstr(buf, "sensorStop") != NULL);
  Serial.print(F(" done=")); Serial.println(strstr(buf, "Done") != NULL);
  stream("stopped");
  cmd("setRunApp 1"); cmd("saveConfig"); cmd("sensorStart");   // setSensorMode(eSpeedMode)
  stream("speed");
  get("getRange");
  Serial.print(F("range min=")); Serial.print(lround(r1 * 100)); Serial.print(F(" max=")); Serial.println(lround(r2 * 100));
  cmd("sensorStop"); cmd("setRange 0.5 4.0"); cmd("setTrigRange 3.0"); cmd("saveConfig"); cmd("sensorStart");
  get("getRange");
  Serial.print(F("range min=")); Serial.print(lround(r1 * 100)); Serial.print(F(" max=")); Serial.println(lround(r2 * 100));
  get("getTrigRange");
  Serial.print(F("trig=")); Serial.println(lround(r1 * 100));
  cmd("sensorStop"); cmd("setSensitivity 255 3"); cmd("saveConfig"); cmd("sensorStart");
  get("getSensitivity");
  Serial.print(F("sens=")); Serial.print((int)r1); Serial.print(' '); Serial.println((int)r2);
  cmd("sensorStop"); cmd("setLatency 0.5 10.0"); cmd("saveConfig"); cmd("sensorStart");
  get("getLatency");
  Serial.print(F("latency trig=")); Serial.print((int)(r1 * 100 + 0.5)); Serial.print(F(" keep=")); Serial.println((int)(r2 * 2 + 0.5));
  get("getPwm");
  Serial.print(F("pwm=")); Serial.print((int)r1); Serial.print(' '); Serial.print((int)r2); Serial.print(' '); Serial.println((int)r3);
  cmd("sensorStop"); cmd("bogusCommand");
  Serial.print(F("bogus error=")); Serial.println(strstr(buf, "Error") != NULL);
  cmd("setRange 2.0 4.0"); cmd("setRunApp 0"); cmd("saveConfig"); cmd("sensorStart");
  stream("far");
  cmd("sensorStop"); cmd("setGpioMode 1 0"); cmd("saveConfig"); cmd("sensorStart");
  get("getGpioMode 1");
  Serial.print(F("gpio=")); Serial.println((int)r2);
  stream("inverted");
  Serial.println(F("C4001 done"));
}

void loop() {}
