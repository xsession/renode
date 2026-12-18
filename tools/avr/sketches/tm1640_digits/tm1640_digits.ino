// TM1640 written from its data sheet (V1.0): START = DIN falls while SCLK is high, END = DIN rises while SCLK is high,
// bytes LSB first taken at the SCLK rising edge, no acknowledge. DIN on D4, SCLK on D5.
const int DIN = 4, SCLK = 5;

void start() { digitalWrite(DIN, LOW); delayMicroseconds(2); digitalWrite(SCLK, LOW); }
void end() { digitalWrite(SCLK, LOW); digitalWrite(DIN, LOW); delayMicroseconds(2); digitalWrite(SCLK, HIGH); delayMicroseconds(2); digitalWrite(DIN, HIGH); delayMicroseconds(2); }
void bits(uint8_t b, int n) {
  for (int i = 0; i < n; i++) {
    digitalWrite(SCLK, LOW);
    digitalWrite(DIN, (b >> i) & 1);
    delayMicroseconds(1);
    digitalWrite(SCLK, HIGH);
    delayMicroseconds(1);
  }
}
void send(uint8_t b) { bits(b, 8); }
void command(uint8_t c) { start(); send(c); end(); }

const uint8_t font[16] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, 0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71};

void setup() {
  Serial.begin(115200);
  pinMode(DIN, OUTPUT);
  pinMode(SCLK, OUTPUT);
  digitalWrite(DIN, HIGH);
  digitalWrite(SCLK, HIGH);
  // Figure 3: data command (address + 1), address 00H and 16 bytes, display control (on, 11/16)
  command(0x40);
  start(); send(0xC0); for (int i = 0; i < 16; i++) send(font[i]); end();
  command(0x8C);
  // Figure 4: fixed address - GRID6 gets only the point, GRID16 the minus
  command(0x44);
  start(); send(0xC5); send(0x80); end();
  start(); send(0xCF); send(0x40); send(0x08); end();     // fixed address: the second byte overwrites the first
  // END in the middle of a byte: that byte is invalid, the completed ones stay
  command(0x40);
  start(); send(0xC1); send(0x5B); bits(0xFF, 3); end();
  Serial.println("TM1640DONE");
}

void loop() {}
