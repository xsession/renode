// ArduinoBLE pairing test: a peripheral with an encrypted characteristic (2A3F, BLEEncryption, value 0x5A) next to
// an open one (2A19); it accepts pairing (Just Works / numeric comparison confirmed) and reports the pairing state.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <ArduinoBLE.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

BLEService secureService("180F");
BLEUnsignedCharCharacteristic levelChar("2A19", BLERead);
BLEUnsignedCharCharacteristic secretChar("2A3F", BLERead | BLEWrite | BLEEncryption);

void setup() {
  Serial.begin(115200);
  BLE.setDisplayCode([](uint32_t code) {
    Serial.print(F("code=")); Serial.println(code);
  });
  BLE.setBinaryConfirmPairing([]() {
    Serial.println(F("confirm=yes"));
    return true;
  });
  if (!BLE.begin()) {
    Serial.println(F("BLE FAIL"));
    while (1) {}
  }
  BLE.setPairable(Pairable::YES);
  BLE.setLocalName("EmbeddynSecure");
  BLE.setAdvertisedService(secureService);
  secureService.addCharacteristic(levelChar);
  secureService.addCharacteristic(secretChar);
  BLE.addService(secureService);
  levelChar.writeValue(77);
  secretChar.writeValue(0x5A);
  BLE.advertise();
  Serial.println(F("advertising"));
}

void loop() {
  BLEDevice central = BLE.central();
  if (central) {
    Serial.println(F("connected"));
    bool reported = false;
    while (central.connected()) {
      if (!reported && BLE.paired()) {
        Serial.println(F("paired=yes"));
        reported = true;
      }
    }
    Serial.println(F("disconnected"));
  }
}
