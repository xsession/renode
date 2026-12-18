// TM1621E written from its data sheet (V1.2): CS, WR, DATA; mode ID 100 + 9-bit commands, 101 + 6-bit address + D0..D3.
// It sends three commands the TM1621E does not have (TONE ON, WDT DIS, XTAL 32K), then data on bonded and unbonded lines.
// CS on D10, WR on D11, DATA on D12.
const int CS = 10, WR = 11, DATA = 12;

void bitsMsb(uint16_t v, int n) {
  for (int i = n - 1; i >= 0; i--) {
    digitalWrite(WR, LOW);
    digitalWrite(DATA, (v >> i) & 1);
    delayMicroseconds(2);
    digitalWrite(WR, HIGH);
    delayMicroseconds(2);
  }
}
void commands(const uint8_t *c, int n) {
  digitalWrite(CS, LOW);
  bitsMsb(0b100, 3);
  for (int i = 0; i < n; i++) bitsMsb((uint16_t)c[i] << 1, 9);   // C8..C1 then C0 = X
  digitalWrite(CS, HIGH);
}
void write(uint8_t address, const uint8_t *nibbles, int n) {
  digitalWrite(CS, LOW);
  bitsMsb(0b101, 3);
  bitsMsb(address, 6);
  for (int i = 0; i < n; i++)
    for (int b = 0; b < 4; b++) bitsMsb((nibbles[i] >> b) & 1, 1);   // D0 first
  digitalWrite(CS, HIGH);
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); pinMode(WR, OUTPUT); pinMode(DATA, OUTPUT);
  digitalWrite(CS, HIGH); digitalWrite(WR, HIGH);
  const uint8_t init[] = {0x18, 0x01, 0x29, 0x09, 0x05, 0x14, 0x03};   // RC256K, SYS EN, BIAS 1/3 4 COM, TONE ON, WDT DIS, XTAL, LCD ON
  commands(init, sizeof(init));
  const uint8_t a8[] = {0xF, 0x0, 0x0, 0x5};       // SEG8 = all four, SEG9, SEG10 = 0, SEG11 = COM0 + COM2
  write(8, a8, 4);
  const uint8_t a0[] = {0xA};                       // SEG0 (not bonded on the TM1621E)
  write(0, a0, 1);
  const uint8_t a23[] = {0x8};                      // SEG23 = COM3
  write(23, a23, 1);
  Serial.println("TM1621DONE");
}

void loop() {}
