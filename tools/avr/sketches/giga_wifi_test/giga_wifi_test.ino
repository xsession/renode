// GIGA R1 Wi-Fi test (mbed WiFi library on the emulated CYW4343W): scan, WPA2 join, DHCP address, DNS and an HTTP
// GET over TCP, reported on Serial1.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <WiFi.h>

void setup() {
  Serial1.begin(115200);
  int n = WiFi.scanNetworks();
  Serial1.print(F("scan=")); Serial1.println(n);
  for (int i = 0; i < n; i++) {
    Serial1.print(F("net=")); Serial1.print(WiFi.SSID(i)); Serial1.print(' '); Serial1.println(WiFi.RSSI(i));
  }
  int st = WiFi.begin("embeddyn", "password");
  Serial1.print(F("status=")); Serial1.println(st);
  Serial1.print(F("ssid=")); Serial1.println(WiFi.SSID());
  Serial1.print(F("ip=")); Serial1.println(WiFi.localIP());
  IPAddress addr;
  WiFi.hostByName("example.com", addr);
  Serial1.print(F("dns=")); Serial1.println(addr);
  WiFiClient client;
  if (client.connect("example.com", 80)) {
    client.println("GET / HTTP/1.1");
    client.println("Host: example.com");
    client.println("Connection: close");
    client.println();
    String body;
    unsigned long t = millis();
    while ((client.connected() || client.available()) && millis() - t < 3000) {
      while (client.available()) body += (char)client.read();
    }
    client.stop();
    Serial1.print(F("http=")); Serial1.println(body.indexOf("200 OK") >= 0 ? F("200") : F("none"));
    int b = body.indexOf("\r\n\r\n");
    Serial1.print(F("body=")); Serial1.println(b >= 0 ? body.substring(b + 4) : String("?"));
  } else {
    Serial1.println(F("http=connect-failed"));
  }
  Serial1.println(F("WIFI DONE"));
}

void loop() {
}
