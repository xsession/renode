// T-Beam V1.1 self-test for the Renode ESP32 platform: each check prints "PASS <name>" or "FAIL <name>".
// Uses only the Arduino core and the LoRa library (sandeepmistry); pins as on the board.
#include <Wire.h>
#include <SPI.h>
#include <LoRa.h>

static int failures = 0;

static void check(const char *name, bool ok)
{
    Serial.printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        failures++;
    }
}

static int axpRead(uint8_t reg)
{
    Wire.beginTransmission(0x34);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) {
        return -1;
    }
    if (Wire.requestFrom(0x34, 1) != 1) {
        return -1;
    }
    return Wire.read();
}

static bool axpWrite(uint8_t reg, uint8_t value)
{
    Wire.beginTransmission(0x34);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("T-Beam selftest");

    // I2C: AXP192 and OLED
    Wire.begin(21, 22);
    int found = 0;
    for (uint8_t a = 1; a < 127; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) {
            Serial.printf("i2c device 0x%02X\n", a);
            found |= (a == 0x34) ? 1 : (a == 0x3C) ? 2 : 0;
        }
    }
    check("i2c_scan", found == 3);
    check("axp192_id", axpRead(0x03) == 0x03);
    // power the LoRa radio (LDO2) and the GPS (LDO3)
    int out = axpRead(0x12);
    check("axp192_rails", out >= 0 && axpWrite(0x12, out | 0x0C) && (axpRead(0x12) & 0x0C) == 0x0C);
    int vh = axpRead(0x78), vl = axpRead(0x79);
    float vbat = ((vh << 4) | (vl & 0xF)) * 1.1f / 1000;
    Serial.printf("battery %.3f V\n", vbat);
    check("axp192_battery", vbat > 3.0f && vbat < 4.3f);

    // OLED: display on
    Wire.beginTransmission(0x3C);
    Wire.write(0x00);
    Wire.write(0xAF);
    check("oled_on", Wire.endTransmission() == 0);

    // LoRa on VSPI
    SPI.begin(5, 19, 27, 18);
    LoRa.setPins(18, 23, 26);
    bool lora = LoRa.begin(433E6);
    check("lora_begin", lora);
    if (lora) {
        LoRa.beginPacket();
        LoRa.print("hello from t-beam");
        check("lora_send", LoRa.endPacket() == 1);
    }

    // GPS on UART1 (RX 34, TX 12)
    Serial1.begin(9600, SERIAL_8N1, 34, 12);
    unsigned long t0 = millis();
    String line;
    bool nmea = false;
    while (millis() - t0 < 2500 && !nmea) {
        while (Serial1.available()) {
            char c = Serial1.read();
            if (c == '\n') {
                if (line.startsWith("$GPRMC") || line.startsWith("$GPGGA")) {
                    Serial.printf("gps %s\n", line.c_str());
                    nmea = true;
                }
                line = "";
            } else if (c != '\r') {
                line += c;
            }
        }
        delay(5);
    }
    check("gps_nmea", nmea);

    // user button (pulled up) and LED (low = on)
    pinMode(38, INPUT);
    check("button_released", digitalRead(38) == HIGH);
    pinMode(4, OUTPUT);
    digitalWrite(4, LOW);

    Serial.printf("SELFTEST DONE failures=%d\n", failures);
}

void loop()
{
    static unsigned n;
    digitalWrite(4, n & 1);
    Serial.printf("tick %u\n", n++);
    delay(500);
}
