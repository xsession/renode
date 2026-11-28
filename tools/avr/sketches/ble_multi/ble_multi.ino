// ArduinoBLE with two connections at once: the sketch (central) connects to the battery peripheral and to the light
// peripheral, writes the light, then reads the battery again with both links up.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <ArduinoBLE.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

BLEDevice find(const char *uuid) {
  BLE.scanForUuid(uuid);
  BLEDevice d;
  unsigned long t = millis();
  while (!d && millis() - t < 3000) d = BLE.available();
  BLE.stopScan();
  return d;
}

void setup() {
  Serial.begin(115200);
  if (!BLE.begin()) {
    Serial.println(F("BLE FAIL"));
    while (1) {}
  }
  BLEDevice sensor = find("180F");
  if (!sensor || !sensor.connect() || !sensor.discoverAttributes()) {
    Serial.println(F("sensor=fail"));
    return;
  }
  Serial.println(F("sensor=connected"));
  BLEDevice light = find("19B10000-E8F2-537E-4F6C-D104768A1214");
  if (!light || !light.connect() || !light.discoverAttributes()) {
    Serial.println(F("light=fail"));
    return;
  }
  Serial.println(F("light=connected"));
  BLECharacteristic sw = light.characteristic("19B10001-E8F2-537E-4F6C-D104768A1214");
  Serial.print(F("write=")); Serial.println(sw && sw.writeValue((byte)1) ? F("ok") : F("fail"));
  byte v = 0;
  BLECharacteristic level = sensor.characteristic("2a19");
  Serial.print(F("battery=")); Serial.println(level && level.readValue(v) ? v : -1);
  Serial.print(F("both=")); Serial.println(sensor.connected() && light.connected() ? F("yes") : F("no"));
  Serial.println(F("MULTI DONE"));
}

void loop() {
}
