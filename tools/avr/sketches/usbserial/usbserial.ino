// Native-USB Serial test (Leonardo, Micro, Pro Micro): waits for the host to open the port (DTR), prints a
// greeting with millis(), then echoes each line it receives in upper case. Serial1 (USART1) prints too.
// Copyright (c) 2026 embeddyn contributors. MIT License.

// boards whose native USB port is SerialUSB (Arduino Due) build with -DUSE_SERIALUSB
#ifdef USE_SERIALUSB
#undef Serial
#define Serial SerialUSB
#endif

void setup() {
  Serial1.begin(115200);
  Serial1.println(F("SERIAL1 UP"));
  Serial.begin(115200);
  while (!Serial) { }
  Serial.print(F("USB SERIAL OK at "));
  Serial.println(millis());
  Serial1.println(F("USB OPEN"));
  pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
  if (Serial.available()) {
    String s = Serial.readStringUntil('\n');
    s.toUpperCase();
    Serial.print(F("ECHO "));
    Serial.println(s);
  }
  digitalWrite(LED_BUILTIN, (millis() / 250) & 1);
}
