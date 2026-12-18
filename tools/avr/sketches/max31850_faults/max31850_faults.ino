// MAX31850K on 1-Wire (D2) with the OneWire library: ROM search, then every 0.3 s a conversion (44), the scratchpad (BE) with its CRC, the
// thermocouple and cold-junction temperatures, the fault bits and the address pins, from the MAX31850 data sheet's layout.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <OneWire.h>

OneWire ow(2);

uint8_t rom[8];

void setup() {
  Serial.begin(115200);
  if (!ow.search(rom)) { Serial.println(F("no device")); while (1); }
  Serial.print(F("family 0x")); Serial.print(rom[0], HEX);
  Serial.print(F(" rom crc ")); Serial.println(OneWire::crc8(rom, 7) == rom[7] ? F("ok") : F("bad"));
}

void loop() {
  ow.reset(); ow.select(rom); ow.write(0x44);
  delay(100);
  ow.reset(); ow.select(rom); ow.write(0xBE);
  uint8_t s[9];
  for (uint8_t i = 0; i < 9; i++) s[i] = ow.read();
  Serial.print(F("crc ")); Serial.println(OneWire::crc8(s, 8) == s[8] ? F("ok") : F("bad"));
  int16_t tc = (int16_t)(s[1] << 8 | (s[0] & 0xFC)) >> 2;
  int16_t cj = (int16_t)(s[3] << 8 | (s[2] & 0xF0)) >> 4;
  Serial.print(F("tc ")); Serial.print(tc * 0.25, 2); Serial.print(F(" cj ")); Serial.println(cj * 0.0625, 4);
  Serial.print(F("fault ")); Serial.print(s[0] & 1); Serial.print(F(" oc ")); Serial.print(s[2] & 1);
  Serial.print(F(" scg ")); Serial.print(s[2] >> 1 & 1); Serial.print(F(" scv ")); Serial.println(s[2] >> 2 & 1);
  Serial.print(F("ad ")); Serial.println(s[4] & 0x0F);
  delay(200);
}
