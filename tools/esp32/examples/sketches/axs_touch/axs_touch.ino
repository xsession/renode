// AXS15231B touch side read the way Espressif's esp_lcd_axs15231b does (touch_axs15231b_read_data): write the 11-byte
// read command B5 AB A5 5A 00 00 00 08 00 00 00 to 0x3B, read 8 bytes (gesture, points, event|X[11:8], X[7:0],
// Y[11:8], Y[7:0], ...). Written for this test (MIT). I2C on SDA 32 / SCL 33, INT on GPIO 35 (falling edge).
#include <Wire.h>

volatile bool irq = false;
void IRAM_ATTR onInt() { irq = true; }

static bool readPoint(uint8_t *d)
{
  static const uint8_t cmd[11] = {0xB5, 0xAB, 0xA5, 0x5A, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00};
  Wire.beginTransmission(0x3B);
  Wire.write(cmd, sizeof(cmd));
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(0x3B, 8) != 8) return false;
  for (int i = 0; i < 8; i++) d[i] = Wire.read();
  return true;
}

void setup()
{
  Serial.begin(115200);
  Wire.begin(32, 33);
  pinMode(35, INPUT);
  attachInterrupt(35, onInt, FALLING);
  uint8_t d[8];
  Serial.println(readPoint(d) ? "AXSOK" : "AXSFAIL");
}

int lastPoints = -1;

void loop()
{
  if (irq) {
    irq = false;
    uint8_t d[8];
    if (readPoint(d)) {
      int points = d[1];
      int ev = d[2] >> 6;
      int x = ((d[2] & 0x0F) << 8) | d[3];
      int y = ((d[4] & 0x0F) << 8) | d[5];
      if (points != lastPoints) {
        Serial.printf("T points=%d ev=%d x=%d y=%d\n", points, ev, x, y);
        lastPoints = points;
      }
    }
  }
  delay(2);
}
