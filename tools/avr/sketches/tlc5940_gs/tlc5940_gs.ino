// TLC5940 written from the data sheet (8.4.2-8.4.5), on the pins the Tlc5940 library uses on an Uno (SIN D11, SCLK D13,
// XLAT D9, BLANK D10, GSCLK D3) plus VPRG D8, DCPRG D7, SOUT to D12, XERR to D2. Everything is bit-banged here so
// every GSCLK pulse is counted: dot correction, grayscale (with the extra SCLK pulse after dot correction), one
// full 4096-pulse PWM cycle, then a latch in the middle of a cycle and the status information read from SOUT.
const int SIN = 11, SCLK = 13, XLAT = 9, BLANK = 10, GSCLK = 3, VPRG = 8, DCPRG = 7, SOUT = 12, XERR = 2;
uint16_t gs[16];

void pulse(int pin) {
  digitalWrite(pin, HIGH);
  digitalWrite(pin, LOW);
}

void bits(uint16_t v, int8_t n) {
  for (int8_t b = n - 1; b >= 0; b--) {
    digitalWrite(SIN, (v >> b) & 1);
    pulse(SCLK);
  }
}

void sendGs() {
  for (int8_t c = 15; c >= 0; c--) bits(gs[c], 12);
}

void gsclk(uint16_t n) {
  for (uint16_t i = 0; i < n; i++) {
    PORTD |= _BV(3);
    PORTD &= ~_BV(3);
  }
}

void setup() {
  Serial.begin(115200);
  int outs[] = {SIN, SCLK, XLAT, BLANK, GSCLK, VPRG, DCPRG};
  for (int p : outs) pinMode(p, OUTPUT);
  pinMode(SOUT, INPUT);
  pinMode(XERR, INPUT);
  digitalWrite(BLANK, HIGH);
  // dot correction: channel n = 63 - n, OUT15 first, from the DC register (DCPRG high)
  digitalWrite(DCPRG, HIGH);
  digitalWrite(VPRG, HIGH);
  for (int8_t c = 15; c >= 0; c--) bits(63 - c, 6);
  pulse(XLAT);
  digitalWrite(VPRG, LOW);
  for (int c = 0; c < 16; c++) gs[c] = 10 * c;
  gs[0] = 4095;
  gs[1] = 2048;
  gs[2] = 1;
  gs[3] = 0;
  gs[15] = 100;
  sendGs();
  pulse(XLAT);
  pulse(SCLK);                  // the first GS input after dot correction
  // one grayscale cycle
  digitalWrite(BLANK, LOW);
  gsclk(4096);
  digitalWrite(BLANK, HIGH);
  Serial.println("CYCLE");
  // a new cycle; after 10 pulses latch the same data again, while channels 0, 1 (and 4..15) are on
  digitalWrite(BLANK, LOW);
  gsclk(10);
  Serial.print("XERR=");
  Serial.println(digitalRead(XERR));
  sendGs();
  pulse(XLAT);
  // status information: 192 bits, first one on SOUT now
  Serial.print("SID=");
  for (uint8_t i = 0; i < 48; i++) {
    uint8_t nib = 0;
    for (uint8_t k = 0; k < 4; k++) {
      nib = (nib << 1) | digitalRead(SOUT);
      digitalWrite(SIN, LOW);
      pulse(SCLK);
    }
    Serial.print(nib, HEX);
  }
  Serial.println();
  gsclk(4096);
  digitalWrite(BLANK, HIGH);
  Serial.println("TLC40DONE");
}

void loop() {
}
