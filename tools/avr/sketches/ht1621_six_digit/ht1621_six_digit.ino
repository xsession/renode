// HT1621 written from the data sheet's serial modes, in the way the valerionew HT1621 library drives the common
// 6-digit module (config(), clear(), update(): 8 bits per digit from even addresses, last buffer digit at address 0);
// then a read (110) and a read-modify-write (101 with RD) of RAM, and LCD OFF.
const int CS = 10, WR = 11, DATA = 12, RD = 9;

void wrData(uint8_t data, uint8_t cnt) {      // MSB first, taken at WR rising
  for (uint8_t i = 0; i < cnt; i++) {
    digitalWrite(WR, LOW);
    digitalWrite(DATA, (data & 0x80) ? HIGH : LOW);
    digitalWrite(WR, HIGH);
    data <<= 1;
  }
}

void wrCmd(uint8_t cmd) {                      // 100, then 0 + 8 command bits
  digitalWrite(CS, LOW);
  wrData(0x80, 4);
  wrData(cmd, 8);
  digitalWrite(CS, HIGH);
}

void wrOne(uint8_t addr, uint8_t sdata) {     // 101, 6 address bits, 8 data bits (two addresses)
  digitalWrite(CS, LOW);
  wrData(0xA0, 3);
  wrData(addr << 2, 6);
  wrData(sdata, 8);
  digitalWrite(CS, HIGH);
}

// 110 + address, then n nibbles D0..D3 clocked out by RD
void readNibbles(uint8_t addr, uint8_t n, uint8_t *out) {
  digitalWrite(CS, LOW);
  wrData(0xC0, 3);
  wrData(addr << 2, 6);
  pinMode(DATA, INPUT);
  for (uint8_t k = 0; k < n; k++) {
    uint8_t v = 0;
    for (uint8_t b = 0; b < 4; b++) {
      digitalWrite(RD, LOW);
      digitalWrite(RD, HIGH);
      if (digitalRead(DATA)) v |= 1 << b;
    }
    out[k] = v;
  }
  pinMode(DATA, OUTPUT);
  digitalWrite(CS, HIGH);
}

// segment bits as the library's charToSegBits(): bit 4 A, 5 B, 6 C, 3 D, 2 E, 0 F, 1 G
uint8_t seg(char c) {
  switch (c) {
    case '0': return 0b1111101;
    case '1': return 0b1100000;
    case '2': return 0b0111110;
    case '3': return 0b1111010;
    case '4': return 0b1100011;
    case '5': return 0b1011011;
    case '-': return 0b0000010;
    default: return 0;
  }
}

uint8_t buffer[6];

void update() {
  for (uint8_t i = 0; i < 6; i++) wrOne(2 * i, buffer[5 - i]);
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT);
  pinMode(WR, OUTPUT);
  pinMode(DATA, OUTPUT);
  pinMode(RD, OUTPUT);
  digitalWrite(CS, HIGH);
  digitalWrite(RD, HIGH);
  // config(): BIAS 1/3 4 commons, RC256K, SYS DIS, WDT DIS, SYS EN, LCD ON
  wrCmd(0x52);
  wrCmd(0x30);
  wrCmd(0x00);
  wrCmd(0x0A);
  wrCmd(0x02);
  wrCmd(0x06);
  for (uint8_t a = 0; a < 32; a += 2) wrOne(a, 0);       // clear()
  const char *text = "-12345";
  for (uint8_t i = 0; i < 6; i++) buffer[i] = seg(text[i]);
  buffer[4] |= 0x80;                    // setdecimalseparator(2)
  buffer[1] |= 0x80;                    // setBatteryLevel(2)
  buffer[2] |= 0x80;
  update();
  Serial.println("LCDON");
  uint8_t r[4];
  readNibbles(0, 4, r);
  Serial.print("READ=");
  for (uint8_t k = 0; k < 4; k++) Serial.print(r[k], HEX);
  Serial.println();
  // read-modify-write at SEG31: read D0..D3 with RD, then write D0..D3 = 1 with WR
  digitalWrite(CS, LOW);
  wrData(0xA0, 3);
  wrData(31 << 2, 6);
  pinMode(DATA, INPUT);
  uint8_t v = 0;
  for (uint8_t b = 0; b < 4; b++) {
    digitalWrite(RD, LOW);
    digitalWrite(RD, HIGH);
    if (digitalRead(DATA)) v |= 1 << b;
  }
  pinMode(DATA, OUTPUT);
  wrData(0xF0, 4);
  digitalWrite(CS, HIGH);
  Serial.print("RMW=");
  Serial.println(v, HEX);
  readNibbles(31, 2, r);                // SEG31, then the address wraps to SEG0
  Serial.print("SEG31=");
  Serial.print(r[0], HEX);
  Serial.println(r[1], HEX);
  Serial.println("HTDONE");
#ifdef LCD_OFF_AT_END
  wrCmd(0x04);
#endif
}

void loop() {
}
