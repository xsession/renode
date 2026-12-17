// GIGA R1 camera connector with an OV2640 (-DCAM=2640, SCCB 0x30) or an OV5640 (-DCAM=5640, SCCB 0x3C): the core's
// Camera library (DCMI + DMA) with ImageSensor drivers of our own (the core has none for these sensors), written from
// the Linux ov2640/ov5640 drivers' register facts. Checks the chip ID over SCCB, that written registers read back, and
// grabs RGB565 frames at two resolutions, comparing them with the emulator's DCMI test pattern (byte n = n mod 251:
// right only when the DCMI frame size follows the sensor's output size registers).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include "camera.h"

#ifndef CAM
#define CAM 2640
#endif

static int wr8(uint8_t dev, uint8_t reg, uint8_t v) {
  CameraWire.beginTransmission(dev);
  CameraWire.write(reg); CameraWire.write(v);
  return CameraWire.endTransmission();
}
static uint8_t rd8(uint8_t dev, uint8_t reg) {
  CameraWire.beginTransmission(dev);
  CameraWire.write(reg);
  CameraWire.endTransmission();          // SCCB: stop between the address write and the read
  CameraWire.requestFrom(dev, (uint8_t)1);
  return CameraWire.available() ? CameraWire.read() : 0xEE;
}
static int wr16(uint8_t dev, uint16_t reg, uint8_t v) {
  CameraWire.beginTransmission(dev);
  CameraWire.write(reg >> 8); CameraWire.write(reg & 0xFF); CameraWire.write(v);
  return CameraWire.endTransmission();
}
static uint8_t rd16(uint8_t dev, uint16_t reg) {
  CameraWire.beginTransmission(dev);
  CameraWire.write(reg >> 8); CameraWire.write(reg & 0xFF);
  CameraWire.endTransmission(false);
  CameraWire.requestFrom(dev, (uint8_t)1);
  return CameraWire.available() ? CameraWire.read() : 0xEE;
}

class SensorBase : public ImageSensor {
  public:
    bool getMono() { return false; }
    uint32_t getClockFrequency() { return 12000000; }
    int setFrameRate(int32_t) { return 0; }
    int setResolution(int32_t r) { return setResolutionWithZoom(r, r, 0, 0); }
    int enableMotionDetection(md_callback_t) { return 0; }
    int disableMotionDetection() { return 0; }
    int setMotionDetectionWindow(uint32_t, uint32_t, uint32_t, uint32_t) { return 0; }
    int setMotionDetectionThreshold(uint32_t) { return 0; }
    int motionDetected() { return 0; }
    void debug(Stream &) {}
    uint16_t chipId = 0;
};

class OV2640Sensor : public SensorBase {     // bank select 0xFF: 0 DSP, 1 sensor
  public:
    int getID() { return 0x30; }
    int init() {
      CameraWire.begin();
      wr8(0x30, 0xFF, 0x01);
      wr8(0x30, 0x12, 0x80);                 // COM7 SRST
      delay(5);
      wr8(0x30, 0xFF, 0x01);
      chipId = (rd8(0x30, 0x0A) << 8) | rd8(0x30, 0x0B);
      mid = (rd8(0x30, 0x1C) << 8) | rd8(0x30, 0x1D);
      wr8(0x30, 0x12, 0x40);                 // SVGA
      wr8(0x30, 0x11, 0x01);                 // CLKRC
      wr8(0x30, 0xFF, 0x00);
      wr8(0x30, 0xE0, 0x04);                 // RESET DVP
      wr8(0x30, 0xC0, 0x64);                 // HSIZE8 800/8
      wr8(0x30, 0xC1, 0x4B);                 // VSIZE8 600/8
      wr8(0x30, 0xE0, 0x00);
      readback = rd8(0x30, 0xC0);
      return chipId == 0x2642 ? 0 : -1;
    }
    int reset() { return 0; }
    int setPixelFormat(int32_t f) {
      wr8(0x30, 0xFF, 0x00);
      return wr8(0x30, 0xDA, f == CAMERA_RGB565 ? 0x08 : f == CAMERA_BAYER ? 0x04 : 0x00);   // IMAGE_MODE
    }
    int setResolutionWithZoom(int32_t r, int32_t, uint32_t, uint32_t) {
      uint16_t w = restab[r][0] / 4, h = restab[r][1] / 4;
      wr8(0x30, 0xFF, 0x00);
      wr8(0x30, 0x5A, w & 0xFF);             // ZMOW
      wr8(0x30, 0x5B, h & 0xFF);             // ZMOH
      return wr8(0x30, 0x5C, ((w >> 8) & 0x03) | (((h >> 8) & 0x01) << 2));   // ZMHH
    }
    int setVerticalFlip(bool) { return 0; }
    int setHorizontalMirror(bool) { return 0; }
    uint16_t mid = 0;
    uint8_t readback = 0;
};

class OV5640Sensor : public SensorBase {     // 16-bit register addresses
  public:
    int getID() { return 0x3C; }
    int init() {
      CameraWire.begin();
      wr16(0x3C, 0x3103, 0x11);
      wr16(0x3C, 0x3008, 0x82);              // software reset
      delay(5);
      chipId = (rd16(0x3C, 0x300A) << 8) | rd16(0x3C, 0x300B);
      // the start of the Linux driver's init table
      static const uint16_t init[][2] = {{0x3103, 0x03}, {0x3630, 0x36}, {0x3631, 0x0e}, {0x3632, 0xe2}, {0x3633, 0x12},
                                         {0x3621, 0xe0}, {0x3704, 0xa0}, {0x3703, 0x5a}, {0x3715, 0x78}, {0x3717, 0x01},
                                         {0x370b, 0x60}, {0x3705, 0x1a}, {0x3905, 0x02}, {0x3906, 0x10}, {0x3901, 0x0a},
                                         {0x3731, 0x12}, {0x3600, 0x08}, {0x3601, 0x33}, {0x302d, 0x60}};
      for (auto &e : init) wr16(0x3C, e[0], e[1]);
      readback = rd16(0x3C, 0x3630);
      wr16(0x3C, 0x3008, 0x02);              // power up
      return chipId == 0x5640 ? 0 : -1;
    }
    int reset() { return 0; }
    int setPixelFormat(int32_t f) {
      if (f == CAMERA_RGB565) { wr16(0x3C, 0x4300, 0x6F); return wr16(0x3C, 0x501F, 0x01); }
      wr16(0x3C, 0x4300, 0x30); return wr16(0x3C, 0x501F, 0x00);
    }
    int setResolutionWithZoom(int32_t r, int32_t, uint32_t, uint32_t) {
      uint16_t w = restab[r][0], h = restab[r][1];
      wr16(0x3C, 0x3808, w >> 8); wr16(0x3C, 0x3809, w & 0xFF);
      wr16(0x3C, 0x380A, h >> 8); return wr16(0x3C, 0x380B, h & 0xFF);
    }
    int setVerticalFlip(bool) { return 0; }
    int setHorizontalMirror(bool) { return 0; }
    uint8_t readback = 0;
};

#if CAM == 5640
OV5640Sensor sensor;
#else
OV2640Sensor sensor;
#endif
Camera cam(sensor);
FrameBuffer fb;

void grab(const char *what) {
  int r = cam.grabFrame(fb, 3000);
  uint8_t *p = fb.getBuffer();
  uint32_t size = cam.frameSize(), bad = 0;
  for (uint32_t n = 0; n < size; n++) if (p[n] != (uint8_t)(n % 251)) bad++;
  Serial1.print(what); Serial1.print(F(" grab=")); Serial1.print(r == 0 ? F("ok") : F("fail"));
  Serial1.print(F(" size=")); Serial1.print(size); Serial1.print(F(" bad=")); Serial1.println(bad);
}

void setup() {
  Serial1.begin(115200);
  if (!cam.begin(CAMERA_R160x120, CAMERA_RGB565, 30)) {
    Serial1.print(F("camera=fail chip=")); Serial1.println(sensor.chipId, HEX);
    return;
  }
  Serial1.println(F("camera=ok"));
  Serial1.print(F("chip=")); Serial1.println(sensor.chipId, HEX);
#if CAM != 5640
  Serial1.print(F("mid=")); Serial1.println(sensor.mid, HEX);
#endif
  Serial1.print(F("readback=")); Serial1.println(sensor.readback, HEX);
  Serial1.print(F("addr=")); Serial1.println(cam.getID(), HEX);
  grab("qqvga");
  cam.setResolution(CAMERA_R320x240);
  grab("qvga");
  Serial1.println(F("CAMERA DONE"));
}

void loop() {
}
