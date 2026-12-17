// Compare outputs at the extreme compare values (ATmega328P data sheet, timers 0/1/2, "Fast PWM Mode" and "Phase Correct
// PWM Mode"). Phase correct: OCRnx = BOTTOM gives a continuously low, OCRnx = TOP a continuously high non-inverted output
// (inverted: the opposite); duty = OCRnx / TOP. Fast PWM: OCRnx = BOTTOM gives a narrow spike (one timer clock) each
// TOP + 1 clocks, OCRnx = TOP a constantly high non-inverted output; duty = (OCRnx + 1) / (TOP + 1).
// CASE 1 (phase correct): D9 OC1A OCR1A = 0 -> low; D10 OC1B OCR1B = ICR1 -> high (timer 1 mode 10, ICR1 = 320);
//   D11 OC2A OCR2A = 255 -> high, D3 OC2B inverted OCR2B = 0 -> high (timer 2 mode 1); D6 OC0A OCR0A = 64 -> 64/255.
// CASE 2 (fast PWM): D3 OC2B OCR2B = 0 with TOP = OCR2A = 3 (mode 7, the Tlc5940 library's GSCLK, here at clk/8) -> 1/4;
//   D9 OC1A OCR1A = ICR1 -> high, D10 OC1B OCR1B = 99 with ICR1 = 399 (mode 14) -> 1/4; D6 OC0A OCR0A = 127 -> 1/2.
#ifndef CASE
#define CASE 1
#endif

void setup() {
  Serial.begin(115200);
  noInterrupts();
  TCCR0A = 0; TCCR0B = 0; TCCR1A = 0; TCCR1B = 0; TCCR2A = 0; TCCR2B = 0;
  TCNT0 = 0; TCNT1 = 0; TCNT2 = 0;
#if CASE == 1
  ICR1 = 320; OCR1A = 0; OCR1B = 320;
  TCCR1A = _BV(COM1A1) | _BV(COM1B1) | _BV(WGM11);
  TCCR1B = _BV(WGM13) | _BV(CS10);
  OCR2A = 255; OCR2B = 0;
  TCCR2A = _BV(COM2A1) | _BV(COM2B1) | _BV(COM2B0) | _BV(WGM20);
  TCCR2B = _BV(CS20);
  OCR0A = 64;
  TCCR0A = _BV(COM0A1) | _BV(WGM00);
  TCCR0B = _BV(CS00);
#else
  OCR2A = 3; OCR2B = 0;
  TCCR2A = _BV(COM2B1) | _BV(WGM21) | _BV(WGM20);
  TCCR2B = _BV(WGM22) | _BV(CS21);       // clk/8: the pin recorder sees edges at the CPU's instruction steps, too coarse for 4 MHz
  ICR1 = 399; OCR1A = 399; OCR1B = 99;
  TCCR1A = _BV(COM1A1) | _BV(COM1B1) | _BV(WGM11);
  TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS10);
  OCR0A = 127;
  TCCR0A = _BV(COM0A1) | _BV(WGM01) | _BV(WGM00);
  TCCR0B = _BV(CS01);
#endif
  DDRB |= _BV(1) | _BV(2) | _BV(3);   // D9, D10, D11
  DDRD |= _BV(3) | _BV(6);            // D3, D6
  interrupts();
  Serial.println(F("PWM EDGES READY"));
}

void loop() {}
