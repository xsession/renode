"""Collapse repeated short loops in PC traces (one PC per line), in place: a cycle of 1-3 PCs repeated back to back
is kept once. Busy-wait loops then compare equal whatever their iteration count."""
import sys


def squash(pcs):
    out = []
    for pc in pcs:
        out.append(pc)
        for n in (1, 2, 3):
            if len(out) >= 2 * n and out[-n:] == out[-2 * n:-n]:
                del out[-n:]
                break
    return out


for path in sys.argv[1:]:
    with open(path) as f:
        pcs = f.read().split()
    with open(path, "w") as f:
        f.write("\n".join(squash(pcs)) + "\n")
