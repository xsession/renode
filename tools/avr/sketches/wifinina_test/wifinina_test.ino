// WiFiNINA test against the emulated NINA-W102: firmware version, scan, join with WPA2, IP, DNS, an HTTP GET over
// TCP, NTP-free time and the NINA GPIO (RGB LED on the MKR WiFi 1010).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>
#include <WiFiNINA.h>
#include <utility/wifi_drv.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

void setup() {
  Serial.begin(115200);
  if (WiFi.status() == WL_NO_MODULE) {
    Serial.println(F("NO MODULE"));
    return;
  }
  Serial.print(F("fw=")); Serial.println(WiFi.firmwareVersion());
  int n = WiFi.scanNetworks();
  Serial.print(F("scan=")); Serial.println(n);
  for (int i = 0; i < n; i++) {
    Serial.print(F("net=")); Serial.print(WiFi.SSID(i)); Serial.print(' '); Serial.println(WiFi.RSSI(i));
  }
  Serial.print(F("badpass=")); Serial.println(WiFi.begin("embeddyn", "wrong"));
  int st = WiFi.begin("embeddyn", "password");
  Serial.print(F("status=")); Serial.println(st);
  Serial.print(F("ssid=")); Serial.println(WiFi.SSID());
  Serial.print(F("ip=")); Serial.println(WiFi.localIP());
  Serial.print(F("rssi=")); Serial.println(WiFi.RSSI());
  IPAddress addr;
  WiFi.hostByName("example.com", addr);
  Serial.print(F("dns=")); Serial.println(addr);
  Serial.print(F("time=")); Serial.println(WiFi.getTime() > 1700000000UL ? F("ok") : F("bad"));

  WiFiClient client;
  if (client.connect("example.com", 80)) {
    client.println(F("GET / HTTP/1.1"));
    client.println(F("Host: example.com"));
    client.println(F("Connection: close"));
    client.println();
    String body;
    unsigned long t = millis();
    while ((client.connected() || client.available()) && millis() - t < 2000) {
      while (client.available()) body += (char)client.read();
    }
    client.stop();
    Serial.print(F("http=")); Serial.println(body.indexOf("200 OK") >= 0 ? F("200") : F("none"));
    int b = body.indexOf("\r\n\r\n");
    Serial.print(F("body=")); Serial.println(b >= 0 ? body.substring(b + 4) : String("?"));
  } else {
    Serial.println(F("http=connect-failed"));
  }

  WiFiDrv::pinMode(25, OUTPUT);
  WiFiDrv::analogWrite(25, 128);
  Serial.println(F("NINA DONE"));
}

void loop() {
}
