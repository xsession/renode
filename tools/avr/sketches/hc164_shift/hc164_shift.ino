// 74HC164 with Arduino's shiftOut() (the usual way to drive it; no library), from TI SCLS115G.
const int A = 4, CLK = 5, CLR = 6;

void setup() {
  Serial.begin(115200);
  pinMode(A, OUTPUT); pinMode(CLK, OUTPUT); pinMode(CLR, OUTPUT);
  digitalWrite(CLR, HIGH);
  shiftOut(A, CLK, MSBFIRST, 0x81);    // QA = last bit shifted in = bit 0
  Serial.println("SHIFTED");
  delay(200);
  shiftOut(A, CLK, LSBFIRST, 0xA5);    // QA = bit 7 of 0xA5 = 1 ... QH = bit 0 = 1
  Serial.println("SHIFTED2");
  delay(200);
  digitalWrite(CLR, LOW);              // clear
  delayMicroseconds(10);
  digitalWrite(CLR, HIGH);
  Serial.println("CLEARED");
}

void loop() {
}
