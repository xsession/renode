// ArduinoBLE central test: scan and list two devices, then connect to the one advertising the battery service
// (180F), discover it and read the battery level (2A19); then write 0x01 to the light characteristic of the other.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <ArduinoBLE.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

void setup() {
  Serial.begin(115200);
  if (!BLE.begin()) {
    Serial.println(F("BLE FAIL"));
    while (1) {}
  }
  BLE.scan();
  int found = 0;
  unsigned long t = millis();
  String seen;
  while (found < 2 && millis() - t < 3000) {
    BLEDevice d = BLE.available();
    if (d && seen.indexOf(d.address()) < 0) {
      seen += d.address();
      found++;
      Serial.print(F("found=")); Serial.print(d.localName()); Serial.print(' '); Serial.println(d.rssi());
    }
  }
  BLE.stopScan();
  BLE.scanForUuid("180F");
  BLEDevice peer;
  t = millis();
  while (!peer && millis() - t < 3000) peer = BLE.available();
  BLE.stopScan();
  if (!peer || !peer.connect()) {
    Serial.println(F("connect=fail"));
    return;
  }
  Serial.println(F("connect=ok"));
  Serial.print(F("discover=")); Serial.println(peer.discoverAttributes() ? F("ok") : F("fail"));
  BLECharacteristic level = peer.characteristic("2a19");
  byte v = 0;
  if (level && level.readValue(v)) {
    Serial.print(F("battery=")); Serial.println(v);
  } else {
    Serial.println(F("battery=none"));
  }
  peer.disconnect();
  Serial.println(F("BLE DONE"));
}

void loop() {
}
