// Two MCP23S17 on one chip select (D10), told apart by their hardware address (A2..A0 = 000 and 101), with the Adafruit
// MCP23017 library (begin_SPI with a hardware address, enableAddrPins()).
#include <Adafruit_MCP23X17.h>

Adafruit_MCP23X17 mcpA, mcpB;

void setup() {
  Serial.begin(115200);
  if (!mcpA.begin_SPI(10, &SPI, 0) || !mcpB.begin_SPI(10, &SPI, 5)) {
    Serial.println("Error.");
    while (1);
  }
  // HAEN = 0 after power-on: every chip answers to the address 000
  mcpA.pinMode(0, OUTPUT);
  mcpA.digitalWrite(0, HIGH);
  Serial.print("before-haen-A=0x"); Serial.println(mcpA.readGPIOAB(), HEX);
  // HAEN = 1 (the library writes IOCON to 000 and to 101)
  mcpB.enableAddrPins();
  mcpB.pinMode(1, OUTPUT);
  mcpB.digitalWrite(1, HIGH);
  mcpA.pinMode(2, OUTPUT);
  mcpA.digitalWrite(2, HIGH);
  Serial.print("A=0x"); Serial.println(mcpA.readGPIOAB(), HEX);
  Serial.print("B=0x"); Serial.println(mcpB.readGPIOAB(), HEX);
  Serial.println("HAEN-DONE");
}

void loop() {
}
