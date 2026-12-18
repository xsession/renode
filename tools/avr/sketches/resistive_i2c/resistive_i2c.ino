// TSC2007 through Adafruit_TSC2007 (default), or NS2009 (-DNS2009=1) with its command bytes from the NS2009 data
// sheet (table 3 / table 5: C3 = 1, C2 = 1 low-power mode, C1 C0 = X 00, Y 01, Z1 10, Z2 11; PD0 = 0; 12 bits).
#include <Wire.h>
#if !NS2009
#include <Adafruit_TSC2007.h>
Adafruit_TSC2007 touch;
#endif

#if NS2009
static uint16_t ns_read(uint8_t cmd) {
  Wire.beginTransmission(0x48);
  Wire.write(cmd);
  Wire.endTransmission();
  delayMicroseconds(200);
  Wire.requestFrom(0x48, 2);
  uint16_t hi = Wire.read(), lo = Wire.read();
  return (hi << 4) | (lo >> 4);
}
#endif

bool printed = false;

void setup() {
  Serial.begin(115200);
  pinMode(2, INPUT);
#if NS2009
  Wire.begin();
#else
  if (!touch.begin(0x48)) {
    Serial.println("TSC_NOTFOUND");
    while (1);
  }
#endif
  Serial.println("TSC-OK");
}

void loop() {
  uint16_t x, y, z1, z2;
#if NS2009
  z1 = ns_read(0xE0);
  z2 = ns_read(0xF0);
  x = ns_read(0xC0);
  y = ns_read(0xD0);
  bool ok = z1 > 50;
#else
  bool ok = touch.read_touch(&x, &y, &z1, &z2) && z1 > 50;
#endif
  if (ok && !printed) {
    printed = true;
    Serial.print("T=");
    Serial.print(x); Serial.print(",");
    Serial.print(y); Serial.print(",");
    Serial.print(z1); Serial.print(",");
    Serial.print(z2);
    Serial.print(" PEN=");                 // PENIRQ on D2, low active
    Serial.println(digitalRead(2));
  }
  if (!ok && printed) {
    printed = false;
    Serial.print("UP PEN=");
    Serial.println(digitalRead(2));
  }
  delay(50);
}
