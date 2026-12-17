// TFMPlus on a Mega's Serial2 (TF-Luna or TFmini-S in UART mode): mm format, trigger mode, save, the
// low-strength distance and the 9600 baud switch. Results on Serial.
#include <TFMPlus.h>
TFMPlus tfm;
int16_t d, f, t;

void show(const char *what) {
  bool ok = tfm.getData(d, f, t);
  Serial.print(what); Serial.print(ok ? " ok " : " fail "); Serial.print(tfm.status);
  Serial.print(" dist "); Serial.print(d); Serial.print(" flux "); Serial.print(f); Serial.print(" temp "); Serial.println(t);
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(115200);
  delay(20);
  tfm.begin(&Serial2);
  show("cm");
  Serial.print("mm cmd "); Serial.println(tfm.sendCommand(STANDARD_FORMAT_MM, 0));
  delay(30);
  show("mm");
  tfm.sendCommand(STANDARD_FORMAT_CM, 0);
  Serial.print("trigger mode "); Serial.println(tfm.sendCommand(SET_FRAME_RATE, FRAME_0));
  delay(100);
  while (Serial2.available()) Serial2.read();
  delay(100);
  Serial.print("silent bytes "); Serial.println(Serial2.available());
  tfm.sendCommand(TRIGGER_DETECTION, 0);
  show("triggered");
  Serial.print("save "); Serial.println(tfm.sendCommand(SAVE_SETTINGS, 0));
  tfm.sendCommand(SET_FRAME_RATE, FRAME_100);
  while (millis() < 2000) {}       // the strength drops to 50 at 1.5 s
  while (Serial2.available()) Serial2.read();   // drop the frames queued while waiting
  delay(30);
  show("weak");
  Serial.print("baud cmd "); Serial.println(tfm.sendCommand(SET_BAUD_RATE, BAUD_9600));
  Serial2.end();
  Serial2.begin(9600);
  delay(100);
  show("9600");
  Serial.println("done");
}

void loop() {}
