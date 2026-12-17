// TM1638 written from the data sheet's protocol (STB/CLK/DIO, LSB first), the way the TM1638plus library drives an
// "LED & KEY" module: digits on the even display registers, LEDs on bit 0 of the odd ones, buttons read with 0x42.
const int STB = 4, CLK = 6, DIO = 7;

void sendData(uint8_t b) { shiftOut(DIO, CLK, LSBFIRST, b); }

void sendCommand(uint8_t b) {
  digitalWrite(STB, LOW);
  sendData(b);
  digitalWrite(STB, HIGH);
}

// the four key-scan bytes, BYTE1..BYTE4
void readKeys(uint8_t *k) {
  digitalWrite(STB, LOW);
  sendData(0x42);
  pinMode(DIO, INPUT);
  for (uint8_t i = 0; i < 4; i++) k[i] = shiftIn(DIO, CLK, LSBFIRST);
  pinMode(DIO, OUTPUT);
  digitalWrite(STB, HIGH);
}

const uint8_t digits[16] = {0x06, 0x01, 0x5B, 0x00, 0x4F, 0x01, 0x66, 0x00, 0x6D, 0x00, 0x7D, 0x00, 0x07, 0x00, 0xFF, 0x01};
uint8_t last = 0xFF;
uint8_t lastKeys[4] = {0xFF, 0xFF, 0xFF, 0xFF};

void setup() {
  Serial.begin(115200);
  pinMode(STB, OUTPUT);
  pinMode(CLK, OUTPUT);
  pinMode(DIO, OUTPUT);
  digitalWrite(STB, HIGH);
  // clear the 16 registers (auto increment from 00H)
  sendCommand(0x40);
  digitalWrite(STB, LOW);
  sendData(0xC0);
  for (int i = 0; i < 16; i++) sendData(0x00);
  digitalWrite(STB, HIGH);
  // "12345678." and LEDs 1, 3, 8 in one auto-increment transfer
  sendCommand(0x40);
  digitalWrite(STB, LOW);
  sendData(0xC0);
  for (int i = 0; i < 16; i++) sendData(digits[i]);
  digitalWrite(STB, HIGH);
  // fixed address: digit 7 = 'A', LED 2 on
  sendCommand(0x44);
  digitalWrite(STB, LOW);
  sendData(0xCC);
  sendData(0x77);
  digitalWrite(STB, HIGH);
  digitalWrite(STB, LOW);
  sendData(0xC3);
  sendData(0x01);
  digitalWrite(STB, HIGH);
  // display on, pulse width 4/16
  sendCommand(0x8A);
  Serial.println("TM1638DONE");
}

void loop() {
  uint8_t k[4];
  readKeys(k);
  uint8_t buttons = 0;
  for (uint8_t i = 0; i < 4; i++) buttons |= k[i] << i;   // TM1638plus readButtons()
  if (buttons != last || memcmp(k, lastKeys, 4)) {
    char line[48];
    snprintf(line, sizeof line, "BTN=%02X KEYS=%02X %02X %02X %02X", buttons, k[0], k[1], k[2], k[3]);
    Serial.println(line);
    last = buttons;
    memcpy(lastKeys, k, 4);
  }
  delay(20);
}
