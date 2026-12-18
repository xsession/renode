// HX710B with Rob Tillaart's HX711 library (0.6.x): the HX710B is read like an HX711; the pulses after the 24 data bits are
// 25 = differential 10 Hz (set_gain(128)), 26 = DVDD-AVDD 40 Hz (set_gain(32)), 27 = differential 40 Hz (set_gain(64)).
// DOUT on D6, PD_SCK on D7. MIT.
#include <HX711.h>

HX711 adc;

static unsigned long waitReady()
{
  unsigned long t = millis();
  while (!adc.is_ready() && millis() - t < 2000) {}
  return millis() - t;
}

void setup()
{
  Serial.begin(115200);
  unsigned long t0 = millis();
  adc.begin(6, 7);                       // power down/up, then one read that selects differential 10 Hz
  Serial.print("first ");
  Serial.println(millis() - t0 >= 380 ? "settled" : "early");
  Serial.print("diff10 ");
  Serial.println((long)adc.read());

  waitReady();                           // the next 10 Hz result: one period later
  unsigned long t1 = millis();
  adc.read();
  waitReady();
  unsigned long p10 = millis() - t1;
  Serial.print("period10 ");
  Serial.println(p10 >= 95 && p10 <= 105 ? "ok" : "bad");

  adc.set_gain(HX711_CHANNEL_A_GAIN_64);  // its own read() sends 27 pulses: differential at 40 Hz, 4 periods to settle
  unsigned long s = waitReady();
  Serial.print("settle40 ");
  Serial.println(s >= 95 && s <= 105 ? "ok" : "bad");
  Serial.print("diff40 ");
  Serial.println((long)adc.read());
  waitReady();
  unsigned long t2 = millis();
  adc.read();
  waitReady();
  adc.read();
  waitReady();
  unsigned long p40 = (millis() - t2) / 2;
  Serial.print("period40 ");
  Serial.println(p40 >= 23 && p40 <= 27 ? "ok" : "bad");

  adc.set_gain(HX711_CHANNEL_B_GAIN_32);  // 26 pulses: DVDD-AVDD at 40 Hz
  waitReady();
  Serial.print("supply ");
  Serial.println((long)adc.read());

  adc.set_gain(HX711_CHANNEL_A_GAIN_128);
  waitReady();
  Serial.print("diff10b ");
  Serial.println((long)adc.read());
  Serial.println("end");
}

void loop()
{
}
