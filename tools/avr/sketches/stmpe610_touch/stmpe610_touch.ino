// STMPE610 through Adafruit_STMPE610: I2C at 0x41 (default) or hardware SPI with CS on D8 (-DUSE_SPI=1).
// Prints the version, then every packed sample it drains from the FIFO while touched, and UP when the touch ends.
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_STMPE610.h>

#if USE_SPI
Adafruit_STMPE610 touch(8);
#else
Adafruit_STMPE610 touch(&Wire);
#endif

bool down = false;
uint16_t last_x, last_y;
uint8_t last_z;
unsigned samples = 0;

void setup() {
  Serial.begin(115200);
  if (!touch.begin()) {
    Serial.println("STMPE_NOTFOUND");
    while (1);
  }
  Serial.print("VER=");
  Serial.println(touch.getVersion(), HEX);
  Serial.println("STMPE-OK");
}

void loop() {
  if (touch.touched()) {
    while (!touch.bufferEmpty()) {
      touch.readData(&last_x, &last_y, &last_z);
      samples++;
    }
    touch.writeRegister8(STMPE_INT_STA, 0xFF);
    if (!down && samples) {
      down = true;
      Serial.print("P=");
      Serial.print(last_x); Serial.print(",");
      Serial.print(last_y); Serial.print(",");
      Serial.println(last_z);
    }
  } else if (down) {
    down = false;
    while (!touch.bufferEmpty()) {
      touch.readData(&last_x, &last_y, &last_z);
      samples++;
    }
    Serial.print("UP samples>50:");
    Serial.println(samples > 50 ? "yes" : "no");
  }
  delay(20);
}
