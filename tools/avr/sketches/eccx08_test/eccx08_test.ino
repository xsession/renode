// ArduinoECCX08 test: version, serial number, random, configuration and lock, key generation, ECDSA sign/verify
// and SHA-256 of "abc".
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <ArduinoECCX08.h>
#include <utility/ECCX08DefaultTLSConfig.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

void setup() {
  Serial.begin(115200);
  if (!ECCX08.begin()) {
    Serial.println(F("ECC BEGIN FAILED"));
    return;
  }
  Serial.print(F("serial=")); Serial.println(ECCX08.serialNumber());
  Serial.print(F("random=")); Serial.println(ECCX08.random(1000000) >= 0 ? F("ok") : F("bad"));
  if (!ECCX08.locked()) {
    Serial.print(F("config=")); Serial.println(ECCX08.writeConfiguration(ECCX08_DEFAULT_TLS_CONFIG) ? F("ok") : F("bad"));
    Serial.print(F("lock=")); Serial.println(ECCX08.lock() ? F("ok") : F("bad"));
  }
  Serial.print(F("locked=")); Serial.println(ECCX08.locked());
  byte pub[64], sig[64], msg[32];
  for (int i = 0; i < 32; i++) msg[i] = i;
  Serial.print(F("genkey=")); Serial.println(ECCX08.generatePrivateKey(0, pub) ? F("ok") : F("bad"));
  Serial.print(F("sign=")); Serial.println(ECCX08.ecSign(0, msg, sig) ? F("ok") : F("bad"));
  Serial.print(F("verify=")); Serial.println(ECCX08.ecdsaVerify(msg, sig, pub) ? F("ok") : F("bad"));
  sig[5] ^= 1;
  Serial.print(F("tampered=")); Serial.println(ECCX08.ecdsaVerify(msg, sig, pub) ? F("accepted") : F("rejected"));
  byte digest[32];
  ECCX08.beginSHA256();
  ECCX08.endSHA256((const byte*)"abc", 3, digest);
  Serial.print(F("sha256="));
  for (int i = 0; i < 4; i++) { if (digest[i] < 16) Serial.print('0'); Serial.print(digest[i], HEX); }
  Serial.println();
  Serial.println(F("ECC DONE"));
}

void loop() {}
