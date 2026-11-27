#!/usr/bin/env python3
"""Write a small FAT16 SD card image (no partition table, 8.3 names) for the sd_card example:

  fat_image.py out.img [NAME=TEXT | DIR/NAME=TEXT ...]

16 MB, 512-byte sectors, 4 sectors per cluster, 2 FATs, 512 root entries. Subdirectories (one level) are
created for names with a '/'."""
import struct
import sys

SECTOR = 512
SPC = 4                     # sectors per cluster
TOTAL = 32768               # sectors (16 MB)
RESERVED = 1
FATS = 2
ROOT_ENTRIES = 512
CLUSTERS = TOTAL // SPC
FAT_SECTORS = (CLUSTERS * 2 + SECTOR - 1) // SECTOR
ROOT_SECTOR = RESERVED + FATS * FAT_SECTORS
DATA_SECTOR = ROOT_SECTOR + ROOT_ENTRIES * 32 // SECTOR
DATE = ((2026 - 1980) << 9) | (11 << 5) | 26        # 2026-11-26
TIME = (12 << 11)


def short_name(name):
    base, _, ext = name.upper().partition(".")
    if not base or len(base) > 8 or len(ext) > 3:
        raise SystemExit("not an 8.3 name: " + name)
    return (base.ljust(8) + ext.ljust(3)).encode("ascii")


def entry(name11, attr, cluster, size):
    return struct.pack("<11sBBBHHHHHHHI", name11, attr, 0, 0, TIME, DATE, DATE, 0, TIME, DATE, cluster, size)


def make(path, files):
    img = bytearray(TOTAL * SECTOR)
    boot = struct.pack("<3s8sHBHBHHBHHHII", b"\xEB\x3C\x90", b"EMBEDDYN", SECTOR, SPC, RESERVED, FATS, ROOT_ENTRIES,
                       TOTAL, 0xF8, FAT_SECTORS, 32, 64, 0, 0)
    boot += struct.pack("<BBBI11s8s", 0x80, 0, 0x29, 0x20261126, b"EMBEDDYN   ", b"FAT16   ")
    img[0:len(boot)] = boot
    img[510:512] = b"\x55\xAA"
    fat = [0xFFF8, 0xFFFF] + [0] * (CLUSTERS - 2)
    next_cluster = [2]

    def allocate(data):
        n = max(1, (len(data) + SPC * SECTOR - 1) // (SPC * SECTOR))
        first = next_cluster[0]
        for i in range(n):
            fat[first + i] = first + i + 1 if i < n - 1 else 0xFFFF
        off = (DATA_SECTOR + (first - 2) * SPC) * SECTOR
        img[off:off + len(data)] = data
        next_cluster[0] += n
        return first

    root = [entry(b"EMBEDDYN   ", 0x08, 0, 0)]
    dirs = {}
    for spec, text in files:
        data = text.encode()
        if "/" in spec:
            d, name = spec.split("/", 1)
            dirs.setdefault(d, []).append((name, data))
        else:
            root.append(entry(short_name(spec), 0x20, allocate(data), len(data)))
    for d, items in dirs.items():
        first = next_cluster[0]
        next_cluster[0] += 1
        fat[first] = 0xFFFF
        entries = [entry(b".          ", 0x10, first, 0), entry(b"..         ", 0x10, 0, 0)]
        for name, data in items:
            entries.append(entry(short_name(name), 0x20, allocate(data), len(data)))
        off = (DATA_SECTOR + (first - 2) * SPC) * SECTOR
        blob = b"".join(entries)
        img[off:off + len(blob)] = blob
        root.append(entry(short_name(d), 0x10, first, 0))
    blob = b"".join(root)
    img[ROOT_SECTOR * SECTOR:ROOT_SECTOR * SECTOR + len(blob)] = blob
    table = struct.pack("<%dH" % CLUSTERS, *fat)
    for i in range(FATS):
        off = (RESERVED + i * FAT_SECTORS) * SECTOR
        img[off:off + len(table)] = table
    open(path, "wb").write(img)
    return len(img)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    make(sys.argv[1], [a.split("=", 1) for a in sys.argv[2:]])
