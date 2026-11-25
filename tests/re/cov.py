#!/usr/bin/env python3
"""Zweigabdeckung eines Differenztests.

cov.py LISTING:SEG:VON:BIS[,...] testmodul [SEED] [ANZAHL]  (Aufruf aus tests/re)
LISTING ist eine Ausgabe von tools/re/listing.py. Gezählt werden Sprungziele und
Durchfallstellen der bedingten Sprünge in VON..BIS; testmodul muss main() haben."""
import re
import sys

sys.path.insert(0, '.')
from unicorn import UC_HOOK_CODE  # noqa: E402
from xp01diff import Xp01Diff  # noqa: E402

specs = []
for spec in sys.argv[1].split(","):
    f, sg, lo, hi = spec.split(":")
    specs.append((f, int(sg, 16), int(lo, 16), int(hi, 16)))
targets = {}
for f, sg, lo, hi in specs:
    lines = [l for l in open(f) if re.match(r"^[0-9A-F]{4}  [a-z]", l)]
    addrs = [int(l[:4], 16) for l in lines]
    t = set()
    for i, l in enumerate(lines):
        m = re.match(r"^([0-9A-F]{4})  (j\w+|loop) 0x([0-9a-f]+)", l)
        if m and lo <= addrs[i] < hi:
            t.add(int(m.group(3), 16))
            if m.group(2) != "jmp" and i + 1 < len(lines):
                t.add(addrs[i + 1])
    targets[(sg, lo)] = (sg, t)
hits = set()
orig = Xp01Diff.__init__


def init(self):
    orig(self)
    for sg, t in targets.values():
        cs = self.emu.seg(sg)
        for a in t:
            self.emu.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, u, k=(sg, a): hits.add(k),
                                 begin=cs * 16 + a, end=cs * 16 + a)


Xp01Diff.__init__ = init
mod = __import__(sys.argv[2])
sys.argv = ["x"] + sys.argv[3:]
try:
    mod.main()
except SystemExit:
    pass
for sg, t in targets.values():
    miss = sorted(a for a in t if (sg, a) not in hits)
    print("%04X: %d/%d erreicht, fehlt: %s" % (sg, len(t) - len(miss), len(t), " ".join("%04X" % a for a in miss)))
