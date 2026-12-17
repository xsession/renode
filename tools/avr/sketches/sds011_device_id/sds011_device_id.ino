// SDS011 through the Nova Fitness library on SoftwareSerial (RX D10 <- sensor TX, TX D11 -> sensor RX):
// query mode, device ID (the library's setDeviceId() puts the ID into the target field, so the sensor ignores
// it; the new-ID command is built here with the library's own SetDeviceIdCommand), commands addressed by ID,
// a query, sleep (the sensor then ignores queries) and wake-up.
#include "SdsDustSensor.h"
SdsDustSensor sds(10, 11);

void printId(Result r) {
  Serial.print(r.deviceId()[0], HEX); Serial.print(' '); Serial.println(r.deviceId()[1], HEX);
}

void setup() {
  Serial.begin(9600);
  sds.begin();
  Serial.println(sds.setQueryReportingMode().toString());
  Serial.println(sds.queryReportingMode().toString());
  Serial.print("id before: "); printId(sds.queryFirmwareVersion());
  Serial.print("library setDeviceId: "); Serial.println(sds.setDeviceId(0x12, 0x34).statusToString());
  const byte data[1] = {0x05};
  SetDeviceIdCommand set(0xB4, data, 1, 0xC5);       // to every sensor (FF FF): new ID 12 34
  set.setNewDeviceId(0x12, 0x34);
  Status st = sds.execute(set);
  Serial.print("new id: "); Serial.print(st == Status::Ok ? "ok " : "fail "); printId(Result(st, sds.getLastResponse()));
  const byte fw[1] = {0x07};
  Command other(0xB4, fw, 1, 0xC5, 0xA1, 0x60);      // to the old ID: not answered
  Serial.print("old id: "); Serial.println(sds.execute(other) == Status::Ok ? "answered" : "ignored");
  Command mine(0xB4, fw, 1, 0xC5, 0x12, 0x34);       // to the new ID
  Serial.print("new id cmd: "); Serial.println(sds.execute(mine) == Status::Ok ? "answered" : "ignored");
  Serial.println(sds.queryPm().toString());
  Serial.println(sds.sleep().toString());
  Serial.print("query asleep: "); Serial.println(sds.queryPm().statusToString());
  Serial.println(sds.wakeup().toString());
  Serial.println(sds.queryWorkingState().toString());
  Serial.println(sds.queryWorkingPeriod().toString());
}

void loop() {}
