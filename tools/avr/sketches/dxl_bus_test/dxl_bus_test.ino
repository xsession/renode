// Two DYNAMIXEL XL430-W250 (IDs 1 and 2) on Serial1 of an Arduino Mega with the DIR line on D2,
// driven through the Dynamixel2Arduino library; results on Serial, one "name=value" or "name ok|FAIL" per line.
// Expected values come from the ROBOTIS e-manual (XL430-W250 control table, Protocol 2.0).
#include <Dynamixel2Arduino.h>

#define DXL_SERIAL Serial1
const int DXL_DIR_PIN = 2;
Dynamixel2Arduino dxl(DXL_SERIAL, DXL_DIR_PIN);
using namespace ControlTableItem;

uint8_t buf[64];
int fails = 0;

void check(const char *name, long got, long want, long tol = 0) {
  Serial.print(name); Serial.print('='); Serial.print(got);
  if (labs(got - want) <= tol) Serial.println(" ok");
  else { Serial.print(" FAIL want "); Serial.println(want); fails++; }
}

long waitArrive(uint8_t id, int32_t goal) {
  unsigned long t0 = millis();
  while (millis() - t0 < 5000) {
    if ((int32_t)dxl.getPresentPosition(id) == goal && dxl.readControlTableItem(MOVING, id) == 0) break;
  }
  return millis() - t0;
}

void setup() {
  Serial.begin(115200);
  dxl.begin(57600);
  dxl.setPortProtocolVersion(2.0);

  // broadcast ping: both answer, in ID order
  DYNAMIXEL::InfoFromPing_t info[4];
  uint8_t n = dxl.DYNAMIXEL::Master::ping(DXL_BROADCAST_ID, info, 4, 100);
  check("ping_count", n, 2);
  if (n == 2) {
    check("ping0_id", info[0].id, 1);
    check("ping1_id", info[1].id, 2);
    check("ping0_model", info[0].model_number, 1060);
    check("ping_fw", info[0].firmware_version, 44);
  }
  check("ping1", dxl.ping(1), 1);
  check("model2", dxl.getModelNumber(2), 1060);

  // EEPROM defaults (e-manual)
  check("return_delay", (uint8_t)dxl.readControlTableItem(RETURN_DELAY_TIME, 1), 250);
  check("baud_index", dxl.readControlTableItem(BAUD_RATE, 1), 1);
  check("op_mode", dxl.readControlTableItem(OPERATING_MODE, 1), 3);
  check("temp_limit", dxl.readControlTableItem(TEMPERATURE_LIMIT, 1), 72);
  check("max_volt", dxl.readControlTableItem(MAX_VOLTAGE_LIMIT, 1), 140);
  check("velocity_limit", dxl.readControlTableItem(VELOCITY_LIMIT, 1), 265);
  check("max_pos_limit", dxl.readControlTableItem(MAX_POSITION_LIMIT, 1), 4095);
  check("shutdown", dxl.readControlTableItem(SHUTDOWN, 1), 52);
  check("status_level", dxl.readControlTableItem(STATUS_RETURN_LEVEL, 1), 2);
  check("present_voltage", dxl.readControlTableItem(PRESENT_INPUT_VOLTAGE, 1), 120);
  check("present_pos", (long)dxl.getPresentPosition(1), 2048);

  // EEPROM is locked while the torque is on: access error 7
  dxl.torqueOn(1);
  check("torque", dxl.getTorqueEnableStat(1), 1);
  bool w = dxl.writeControlTableItem(RETURN_DELAY_TIME, 1, 100);
  check("eeprom_locked_write", w, 0);
  check("eeprom_locked_err", dxl.getLastStatusPacketError() & 0x7F, 7);
  // goal outside the position limits: data limit error 6
  w = dxl.setGoalPosition(1, 5000);
  check("limit_err", dxl.getLastStatusPacketError() & 0x7F, 6);

  // LED
  dxl.ledOn(2);
  check("led2", dxl.readControlTableItem(DXL_LED, 2), 1);

  // trapezoidal profile: PV 100 (22.9 rpm = 1563.3 pulse/s), PA 10 (2145.77 rev/min^2 = 2441.4 pulse/s^2)
  // 2048 -> 3500: t = d/v + v/a = 928.8 + 640.3 ms
  dxl.writeControlTableItem(PROFILE_VELOCITY, 1, 100);
  dxl.writeControlTableItem(PROFILE_ACCELERATION, 1, 10);
  unsigned long tg = millis();
  dxl.setGoalPosition(1, 3500);
  delay(400);
  check("moving", dxl.readControlTableItem(MOVING, 1), 1);
  check("moving_status", dxl.readControlTableItem(MOVING_STATUS, 1), 0x32);
  // still accelerating: 2441.4 pulse/s^2 = 156.1 velocity units (0.229 rpm) per second
  long v = (long)dxl.getPresentVelocity(1);
  check("velocity_mid", v, 156.1 * (millis() - tg) / 1000, 2);
  waitArrive(1, 3500);
  long t = millis() - tg;
  check("profile_ms", t, 1569, 30);
  check("arrived_status", dxl.readControlTableItem(MOVING_STATUS, 1) & 0x03, 1);

  // SYNC_WRITE goals (Velocity Limit speed) then SYNC_READ present positions
  dxl.torqueOn(2);
  dxl.writeControlTableItem(PROFILE_VELOCITY, 1, 0);
  dxl.writeControlTableItem(PROFILE_ACCELERATION, 1, 0);
  int32_t goals[2] = {1000, 3000};
  DYNAMIXEL::XELInfoSyncWrite_t swx[2];
  DYNAMIXEL::InfoSyncWriteInst_t sw;
  sw.packet.p_buf = nullptr; sw.packet.is_completed = false;
  sw.addr = 116; sw.addr_length = 4; sw.p_xels = swx; sw.xel_count = 2; sw.is_info_changed = true;
  for (int i = 0; i < 2; i++) { swx[i].id = i + 1; swx[i].p_data = (uint8_t *)&goals[i]; }
  check("sync_write", dxl.syncWrite(&sw), 1);
  delay(800);   // 2500 pulses at 265 x 0.229 rpm (4143 pulse/s) = 603 ms
  int32_t pos[2];
  DYNAMIXEL::XELInfoSyncRead_t srx[2];
  DYNAMIXEL::InfoSyncReadInst_t sr;
  sr.packet.p_buf = buf; sr.packet.buf_capacity = sizeof(buf); sr.packet.is_completed = false;
  sr.addr = 132; sr.addr_length = 4; sr.p_xels = srx; sr.xel_count = 2; sr.is_info_changed = true;
  for (int i = 0; i < 2; i++) { srx[i].id = i + 1; srx[i].p_recv_buf = (uint8_t *)&pos[i]; }
  check("sync_read_count", dxl.syncRead(&sr), 2);
  check("sync_read_1", pos[0], 1000);
  check("sync_read_2", pos[1], 3000);

  // BULK_READ: ID 1 Present Position (4 bytes), ID 2 LED (1 byte)
  int32_t bpos = 0; uint8_t bled = 0;
  DYNAMIXEL::XELInfoBulkRead_t brx[2];
  DYNAMIXEL::InfoBulkReadInst_t br;
  br.packet.p_buf = buf; br.packet.buf_capacity = sizeof(buf); br.packet.is_completed = false;
  br.p_xels = brx; br.xel_count = 2; br.is_info_changed = true;
  brx[0].id = 1; brx[0].addr = 132; brx[0].addr_length = 4; brx[0].p_recv_buf = (uint8_t *)&bpos;
  brx[1].id = 2; brx[1].addr = 65; brx[1].addr_length = 1; brx[1].p_recv_buf = &bled;
  check("bulk_read_count", dxl.bulkRead(&br), 2);
  check("bulk_pos1", bpos, 1000);
  check("bulk_led2", bled, 1);

  // BULK_WRITE: ID 1 LED on, ID 2 goal 2000
  uint8_t on = 1; int32_t g2 = 2000;
  DYNAMIXEL::XELInfoBulkWrite_t bwx[2];
  DYNAMIXEL::InfoBulkWriteInst_t bw;
  bw.packet.p_buf = nullptr; bw.packet.is_completed = false;
  bw.p_xels = bwx; bw.xel_count = 2; bw.is_info_changed = true;
  bwx[0].id = 1; bwx[0].addr = 65; bwx[0].addr_length = 1; bwx[0].p_data = &on;
  bwx[1].id = 2; bwx[1].addr = 116; bwx[1].addr_length = 4; bwx[1].p_data = (uint8_t *)&g2;
  check("bulk_write", dxl.bulkWrite(&bw), 1);
  delay(400);
  check("bulk_led1", dxl.readControlTableItem(DXL_LED, 1), 1);
  check("bulk_goal2", (long)dxl.getPresentPosition(2), 2000);

  // REG_WRITE to both, nothing moves until ACTION (broadcast)
  int32_t g = 2500;
  dxl.regWrite(1, 116, (uint8_t *)&g, 4);
  dxl.regWrite(2, 116, (uint8_t *)&g, 4);
  check("registered", dxl.readControlTableItem(REGISTERED_INSTRUCTION, 1), 1);
  delay(100);
  check("reg_not_moved", (long)dxl.getPresentPosition(1), 1000);
  dxl.action(DXL_BROADCAST_ID);
  delay(500);
  check("action_pos1", (long)dxl.getPresentPosition(1), 2500);
  check("action_pos2", (long)dxl.getPresentPosition(2), 2500);
  check("registered_after", dxl.readControlTableItem(REGISTERED_INSTRUCTION, 1), 0);

  // velocity mode on ID 2: Goal Velocity 100 at Profile Acceleration 0
  dxl.torqueOff(2);
  dxl.setOperatingMode(2, OP_VELOCITY);
  check("op_mode2", dxl.readControlTableItem(OPERATING_MODE, 2), 1);
  dxl.torqueOn(2);
  dxl.setGoalVelocity(2, 100);
  delay(200);
  check("velocity2", (long)dxl.getPresentVelocity(2), 100);

  // REBOOT ID 2: RAM back to defaults (torque off, LED off), EEPROM kept (velocity mode)
  dxl.reboot(2);
  delay(50);
  check("reboot_torque", dxl.readControlTableItem(TORQUE_ENABLE, 2), 0);
  check("reboot_led", dxl.readControlTableItem(DXL_LED, 2), 0);
  check("reboot_mode", dxl.readControlTableItem(OPERATING_MODE, 2), 1);
  // FACTORY_RESET ID 2 keeping ID and baud rate (0x02): operating mode back to position
  dxl.factoryReset(2, 0x02);
  delay(50);
  check("reset_mode", dxl.readControlTableItem(OPERATING_MODE, 2), 3);
  check("reset_id_kept", dxl.ping(2), 1);

  // change ID 2 -> 3 and back
  dxl.setID(2, 3);
  check("new_id", dxl.ping(3), 1);
  check("old_id_gone", dxl.ping(2), 0);
  dxl.setID(3, 2);

  Serial.print("DXL TEST DONE fails=");
  Serial.println(fails);
}

void loop() {}
