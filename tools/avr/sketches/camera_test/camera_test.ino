// GIGA R1 camera test: the Camera library with an OV7670 (DCMI + DMA), one QVGA RGB565 snapshot checked against the
// emulator's test pattern (byte n of the frame = n mod 251).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include "camera.h"
#include "ov767x.h"

OV7670 ov767x;
Camera cam(ov767x);
FrameBuffer fb;

void setup() {
  Serial1.begin(115200);
  if (!cam.begin(CAMERA_R320x240, CAMERA_RGB565, 30)) {
    Serial1.println(F("camera=fail"));
    return;
  }
  Serial1.println(F("camera=ok"));
  Serial1.print(F("id=")); Serial1.println(cam.getID(), HEX);
  int r = cam.grabFrame(fb, 3000);
  Serial1.print(F("grab=")); Serial1.println(r == 0 ? F("ok") : F("fail"));
  uint8_t *p = fb.getBuffer();
  uint32_t size = cam.frameSize();
  uint32_t bad = 0;
  for (uint32_t n = 0; n < size; n++) {
    if (p[n] != (uint8_t)(n % 251)) bad++;
  }
  Serial1.print(F("size=")); Serial1.println(size);
  Serial1.print(F("bad=")); Serial1.println(bad);
  Serial1.println(F("CAMERA DONE"));
}

void loop() {
}
