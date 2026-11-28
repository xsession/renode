// ArduinoBLE peripheral test: advertise "EmbeddynPeri" with a LED service (19B10000-...), one read/write/notify
// byte characteristic (initial 0x2A). Prints connections and writes; after a write it notifies value + 1.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <ArduinoBLE.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

BLEService ledService("19B10000-E8F2-537E-4F6C-D104768A1214");
BLEByteCharacteristic ledChar("19B10001-E8F2-537E-4F6C-D104768A1214", BLERead | BLEWrite | BLENotify);

void setup() {
  Serial.begin(115200);
  if (!BLE.begin()) {
    Serial.println(F("BLE FAIL"));
    while (1) {}
  }
  Serial.print(F("addr=")); Serial.println(BLE.address());
  BLE.setLocalName("EmbeddynPeri");
  BLE.setAdvertisedService(ledService);
  ledService.addCharacteristic(ledChar);
  BLE.addService(ledService);
  ledChar.writeValue(0x2A);
  BLE.advertise();
  Serial.println(F("advertising"));
}

void loop() {
  BLEDevice central = BLE.central();
  if (central) {
    Serial.print(F("central=")); Serial.println(central.address());
    while (central.connected()) {
      if (ledChar.written()) {
        byte v = ledChar.value();
        Serial.print(F("written=")); Serial.println(v);
        delay(50);
        ledChar.writeValue(v + 1);
      }
    }
    Serial.println(F("central gone"));
  }
}
