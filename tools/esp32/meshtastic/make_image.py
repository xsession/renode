#!/usr/bin/env python3
"""Builds a 4 MB T-Beam flash image from a Meshtastic ESP32 release for the Renode ESP32 platform.

  make_image.py <release dir> <out.bin> [--region EU_433] [--mklittlefs PATH]

The release directory holds the files of firmware-esp32-<version>.zip: firmware-tbeam-<v>.factory.bin (bootloader,
partition table and app at 0), mt-esp32-ota.bin (app1 at 0x260000) and littlefs-tbeam-<v>.bin. The image's LittleFS
(spiffs partition at 0x300000) gets a /prefs/config.proto with Bluetooth off (the emulated ESP32 has no Bluetooth
controller), the LoRa region, LoRa preset on, GPS on and the serial console with debug log on; Meshtastic fills the
remaining settings with its defaults and saves them.
"""
import argparse
import glob
import os
import subprocess
import sys
import tempfile

REGIONS = {"US": 1, "EU_433": 2, "EU_868": 3, "CN": 4, "JP": 5, "ANZ": 6, "KR": 7, "TW": 8, "RU": 9, "IN": 10,
           "NZ_865": 11, "TH": 12, "LORA_24": 13, "UA_433": 14, "UA_868": 15}


def varint(v):
    out = b""
    while True:
        b, v = v & 0x7F, v >> 7
        if v:
            out += bytes([b | 0x80])
        else:
            return out + bytes([b])


def field(num, payload):
    return varint(num << 3 | 2) + varint(len(payload)) + payload


def vfield(num, v):
    return varint(num << 3) + varint(v)


def local_config(region):
    """meshtastic.LocalConfig (localonly.proto / config.proto field numbers)."""
    device = vfield(2, 1)                                             # serial_enabled
    position = vfield(13, 1)                                          # gps_mode = ENABLED
    lora = vfield(1, 1) + vfield(7, REGIONS[region]) + vfield(8, 3) + vfield(9, 1)  # preset, region, hops, tx
    bluetooth = vfield(2, 1) + vfield(3, 123456)                      # enabled = false, fixed PIN
    security = vfield(5, 1) + vfield(6, 1)                            # serial_enabled, debug_log_api_enabled
    return field(1, device) + field(2, position) + field(6, lora) + field(7, bluetooth) + vfield(8, 24) + \
        field(9, security)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("release")
    ap.add_argument("out")
    ap.add_argument("--region", default="EU_433", choices=sorted(REGIONS))
    ap.add_argument("--mklittlefs", default="mklittlefs")
    a = ap.parse_args()
    factory = glob.glob(os.path.join(a.release, "firmware-tbeam-*.factory.bin"))
    if len(factory) != 1:
        sys.exit("need exactly one firmware-tbeam-*.factory.bin in " + a.release)
    image = bytearray(b"\xff" * 0x400000)
    f = open(factory[0], "rb").read()
    image[0:len(f)] = f
    ota = os.path.join(a.release, "mt-esp32-ota.bin")
    if os.path.exists(ota):
        o = open(ota, "rb").read()
        image[0x260000:0x260000 + len(o)] = o
    with tempfile.TemporaryDirectory() as tmp:
        root = os.path.join(tmp, "fs")
        os.makedirs(os.path.join(root, "prefs"))
        os.makedirs(os.path.join(root, "static"))
        open(os.path.join(root, "static", ".gitkeep"), "w").close()
        open(os.path.join(root, "prefs", "config.proto"), "wb").write(local_config(a.region))
        fs = os.path.join(tmp, "littlefs.bin")
        subprocess.run([a.mklittlefs, "-c", root, "-b", "4096", "-p", "256", "-s", str(0x100000), fs], check=True,
                       stdout=subprocess.DEVNULL)
        lfs = open(fs, "rb").read()
        image[0x300000:0x300000 + len(lfs)] = lfs
    open(a.out, "wb").write(image)
    print("wrote", a.out)


if __name__ == "__main__":
    main()
