// ODrive ASCII protocol test written from the ODrive 0.5.6 ASCII protocol documentation (the ODriveArduino library is
// not installed): reads, writes, axis state machine, position / velocity / trajectory commands, checksums, errors.
char buf[64];
static const char *ask(const char *cmd) {
  while (Serial1.available()) Serial1.read();
  Serial1.print(cmd); Serial1.print('\n');
  uint8_t n = 0; unsigned long t = millis();
  while (millis() - t < 30) {
    if (!Serial1.available()) continue;
    char c = Serial1.read();
    if (c == '\r') continue;
    if (c == '\n') break;
    if (n < sizeof(buf) - 1) buf[n++] = c;
  }
  buf[n] = 0;
  return buf;
}
static void say(const char *cmd) { Serial1.print(cmd); Serial1.print('\n'); delay(2); }
static void show(const char *k, const char *v) { Serial.print(k); Serial.print('='); Serial.println(v); }
static void showi(const char *k, long v) { Serial.print(k); Serial.print('='); Serial.println(v); }
static float pos() { ask("f 0"); return atof(buf); }
static float vel() { ask("f 0"); char *s = strchr(buf, ' '); return s ? atof(s + 1) : -99; }

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);
  delay(5);
  show("vbus", ask("r vbus_voltage"));
  show("state", ask("r axis0.current_state"));
  show("velgain", ask("r axis0.controller.config.vel_gain"));
  say("w axis0.requested_state 8");          // not calibrated: INVALID_STATE
  show("err", ask("r axis0.error"));
  show("state-after", ask("r axis0.current_state"));
  say("sc");
  show("err-cleared", ask("r axis0.error"));
  say("w axis0.requested_state 3");
  show("calib", ask("r axis0.current_state"));   // 4 MOTOR_CALIBRATION
  delay(1100);
  show("calibrated", ask("r axis0.motor.is_calibrated"));
  show("ready", ask("r axis0.encoder.is_ready"));
  show("state-idle", ask("r axis0.current_state"));
  say("w axis0.requested_state 8");
  show("closed", ask("r axis0.current_state"));
  say("p 0 1.5");                            // position control to 1.5 turns (vel_limit 2 turn/s)
  delay(1500);
  float p = pos();
  showi("pos-ok", p > 1.49 && p < 1.51);
  say("v 0 1.0");                            // velocity control 1 turn/s
  delay(1000);
  float v = vel();
  showi("vel-ok", v > 0.98 && v < 1.02);
  showi("mode", atoi(ask("r axis0.controller.config.control_mode")));
  say("v 0 0");
  delay(500);
  float p0 = pos();
  char hold[32]; dtostrf(p0, 1, 4, hold + 4); memcpy(hold, "p 0 ", 4);
  say(hold);                                 // hold here first: in velocity mode pos_setpoint still is input_pos (1.5)
  delay(300);
  p0 = pos();
  // trajectory 2 turns: accel / decel 0.5 turn/s^2 -> 2 s up to 1 turn/s, 2 s down
  char cmd[32]; dtostrf(p0 + 2.0, 1, 4, cmd + 4); memcpy(cmd, "t 0 ", 4);
  say(cmd);
  delay(2000);
  float pm = pos();
  showi("traj-mid-ok", pm - p0 > 0.95 && pm - p0 < 1.05);
  show("traj-done-mid", ask("r axis0.controller.trajectory_done"));
  delay(2300);
  float pe = pos();
  showi("traj-end-ok", pe - p0 > 1.99 && pe - p0 < 2.01);
  show("traj-done", ask("r axis0.controller.trajectory_done"));
  // checksum: XOR of "r axis0.current_state" is sent after '*'
  uint8_t cs = 0; const char *q = "r axis0.current_state"; for (const char *c = q; *c; c++) cs ^= *c;
  char line[40]; sprintf(line, "%s*%u", q, cs);
  show("cs", ask(line));
  sprintf(line, "%s*%u", q, (uint8_t)(cs ^ 1));
  show("cs-bad", ask(line));
  show("motor2", ask("f 2"));
  show("unknown", ask("x"));
  show("noprop", ask("r axis0.nothing"));
  show("format", ask("p"));
  show("es", ask("es l 1 8192"));
  show("pos1", ask("r axis1.encoder.pos_estimate"));
  show("info", ask("i"));
  Serial.println("ODRIVE-DONE");
}

void loop() {
}
