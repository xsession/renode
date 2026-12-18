// CH422G test following the command sequence of ESPHome's ch422g component / Espressif's esp_io_expander_ch422g:
// one byte at each command address (0x24 mode, 0x38 IO0-7, 0x23 OC0-3, 0x26 read IO0-7).
#include <Wire.h>

static void cmd(uint8_t a, uint8_t v) { Wire.beginTransmission(a); Wire.write(v); Wire.endTransmission(); }
static uint8_t readIo() { Wire.requestFrom((uint8_t)0x26, (uint8_t)1); return Wire.read(); }
static void hex(const char *n, uint16_t v) { Serial.print(n); Serial.print('='); Serial.println(v, HEX); }

void setup() {
  Serial.begin(115200);
  hex("in-idle", readIo());                    // inputs: button released (high) on IO5, others floating low
  cmd(0x38, 0x01); cmd(0x23, 0x0B);            // outputs first (IO0 high, OC2 low), then the mode
  cmd(0x24, 0x01);                             // IO_OE: IO0-7 outputs
  hex("out", readIo());
  cmd(0x24, 0x00);                             // back to inputs to read the button (as ESPHome does)
  Serial.println("CH-READY");
}

uint8_t state = 0;
void loop() {
  if (state == 0 && millis() > 1100) {
    hex("in-pressed", readIo());
    cmd(0x38, 0x01); cmd(0x24, 0x05);          // IO outputs again, OC open drain
    Serial.println("CH-DONE");
    state = 1;
  }
}
