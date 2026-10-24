#!/usr/bin/env python3
"""Differenztest XP01 1060:06C7 debug_flags_from_cmdline (mit 05BA/067C), 1104:0E6C
cmdline_option, 3044:010E str_cmp, 3044:0272 str_upper – zufällige Kommandozeilen."""
import random
import struct
import sys

from xp01diff import Xp01Diff

FULL = 0xFFFFFFFF
NAMES = ["#DeBug", "#MasterBug", "#MasterCheat", "#JumpCheat", "#KillDiag", "#MemStat",
         "#HighSpeed", "#InfoRaum"]
OTHER = ["#debug", "/TEXT:12", "#DeBugX", "#Deb", "/VERSION", "x", "", "#", "\xe4\xfc"]


def set_args(e, ds, area, args):
    """argv[0] = program directory, then args; DS:005F argc, DS:0061 argv."""
    strs = ["C:\\BIFI2\\"] + args
    off = 4 * len(strs)
    table = b""
    data = b""
    for a in strs:
        table += struct.pack("<HH", off + len(data), area)
        data += a.encode("latin-1") + b"\0"
    e.write(area, 0, table + data)
    e.write(ds, 0x5F, struct.pack("<HHH", len(strs), 0, area))


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 5)
    d = Xp01Diff()
    e = d.emu
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    s1, s2 = e.alloc(0x100), e.alloc(0x100)
    alpha = "aAzZ09#\xe4\xc4\x81"
    for k in range(60):
        a = "".join(rng.choice(alpha) for _ in range(rng.randrange(0, 6)))
        b = a if rng.random() < 0.3 else "".join(rng.choice(alpha) for _ in range(rng.randrange(0, 6)))
        e.write(s1, 0, a.encode("latin-1") + b"\0")
        e.write(s2, 0, b.encode("latin-1") + b"\0")
        d.check("3044:010E", [0, s1, 0, s2], "str_cmp %r %r" % (a, b))
        d.check("3044:0272", [0, s1], "str_upper %r" % a, FULL)
    for k in range(80):
        args = rng.sample(NAMES + OTHER, rng.randrange(0, 5))
        set_args(e, ds, area, args)
        d.check("1060:06C7", [], "flags %s" % args)
        name = rng.choice(["/TEXT:", "/VERSION", "#DeBug", "X"])
        e.write(s1, 0, name.encode() + b"\0")
        for mode in range(4):
            d.check("1104:0E6C", [0, s1, mode], "opt %s %d %s" % (name, mode, args), FULL)
    set_args(e, ds, area, [])
    e.write(ds, 0x5F, struct.pack("<H", 0))
    d.check("1060:06C7", [], "argc 0")
    sys.exit(d.report())


if __name__ == "__main__":
    main()
