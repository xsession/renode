// Fills 750 of the ATmega168's 1024 SRAM bytes, checks them, and reports the stack pointer and the EEPROM's last byte.
#include <EEPROM.h>
static volatile uint8_t big[750];
void setup() {
  Serial.begin(9600);
  Serial.print(F("SP=0x")); Serial.println(SP, HEX);
  Serial.print(F("RAMEND=0x")); Serial.println(RAMEND, HEX);
  for (int i = 0; i < 750; i++) big[i] = (uint8_t)(i * 7 + 3);
  unsigned long sum = 0; int bad = 0;
  for (int i = 0; i < 750; i++) { sum += big[i]; if (big[i] != (uint8_t)(i * 7 + 3)) bad++; }
  Serial.print(F("sum=")); Serial.print(sum); Serial.print(F(" bad=")); Serial.println(bad);
  EEPROM.write(511, 0xA5);
  Serial.print(F("ee511=")); Serial.println(EEPROM.read(511), HEX);
  Serial.print(F("eelen=")); Serial.println(EEPROM.length());
  Serial.println(F("RAM168DONE"));
}
void loop() {}
