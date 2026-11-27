// Arduino UNO Q Bridge test: prints through Monitor, echoes what Monitor receives in upper case, calls a Linux-side
// method ("temp") and provides one ("add") for the Linux side to call.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Arduino_RouterBridge.h>

int add(int a, int b) { return a + b; }

void setup() {
  Bridge.begin();
  Monitor.begin();
  Bridge.provide("add", add);
  Monitor.println("MONITOR OK");
  int t = 0;
  if (Bridge.call("temp").result(t)) {
    Monitor.print("temp=");
    Monitor.println(t);
  }
}

void loop() {
  while (Monitor.available()) {
    char c = Monitor.read();
    Monitor.print((char)toupper(c));
  }
  delay(10);
}
