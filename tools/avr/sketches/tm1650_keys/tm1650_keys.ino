// TM1650 written from its data sheet (V1.0 English, V2.0 Chinese): two wires like I2C without a device address, MSB first,
// the chip acknowledges each byte. 48H + system parameters, 68H/6AH/6CH/6EH + digit, 4FH = read the key code.
// SCL on D6, SDA on D7, both open drain (driven low or released to the pull-up).
const int SCL_PIN = 6, SDA_PIN = 7;

void line(int pin, int level) { if (level) pinMode(pin, INPUT_PULLUP); else { pinMode(pin, OUTPUT); digitalWrite(pin, LOW); } }
void start() { line(SDA_PIN, 1); line(SCL_PIN, 1); delayMicroseconds(2); line(SDA_PIN, 0); delayMicroseconds(2); line(SCL_PIN, 0); }
void stop() { line(SDA_PIN, 0); line(SCL_PIN, 1); delayMicroseconds(2); line(SDA_PIN, 1); delayMicroseconds(2); }
bool writeByte(uint8_t b) {
  for (int i = 7; i >= 0; i--) {
    line(SDA_PIN, (b >> i) & 1);
    delayMicroseconds(1); line(SCL_PIN, 1); delayMicroseconds(1); line(SCL_PIN, 0);
  }
  line(SDA_PIN, 1);
  delayMicroseconds(1); line(SCL_PIN, 1); delayMicroseconds(1);
  bool ack = digitalRead(SDA_PIN) == LOW;
  line(SCL_PIN, 0);
  return ack;
}
uint8_t readByte() {
  uint8_t v = 0;
  line(SDA_PIN, 1);
  for (int i = 0; i < 8; i++) {
    delayMicroseconds(1); line(SCL_PIN, 1); delayMicroseconds(1);
    v = (v << 1) | (digitalRead(SDA_PIN) ? 1 : 0);
    line(SCL_PIN, 0);
  }
  delayMicroseconds(1); line(SCL_PIN, 1); delayMicroseconds(1); line(SCL_PIN, 0);   // 9th clock, no ACK from us
  return v;
}
int acks = 0;
void write2(uint8_t a, uint8_t b) { start(); acks += writeByte(a); acks += writeByte(b); stop(); }
uint8_t readKey() { start(); acks += writeByte(0x4F); uint8_t k = readByte(); stop(); return k; }

uint8_t last = 0xFF;

void setup() {
  Serial.begin(115200);
  line(SCL_PIN, 1); line(SDA_PIN, 1);
  Serial.print("K0="); Serial.println(readKey(), HEX);     // power-on code 2E (display off: no scan)
  write2(0x48, 0x71);                                       // level 7, 8-segment mode, display on
  write2(0x68, 0x06); write2(0x6A, 0x5B); write2(0x6C, 0x4F); write2(0x6E, 0xE6);   // "1234."
  Serial.print("ACKS="); Serial.println(acks);
}

void loop() {
  uint8_t k = readKey();
  if (k != last) { last = k; Serial.print("KEY="); Serial.println(k, HEX); }
  if (millis() > 900 && millis() < 950) { write2(0x48, 0x29); }                     // level 2, 7-segment mode, on
  if (millis() > 1300 && millis() < 1350) { write2(0x48, 0x2D); }                   // standby
  delay(20);
}
