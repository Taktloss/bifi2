#!/usr/bin/env python3
"""Differenztest XP01 1060:02CF game_init_resources (echte Ressourcen: DIALOG.DAT, BFROOM.DAT,
PSMP2L.DAT) mit verschiedenen Klang-Einstellungen und Schaltern."""
import struct
import sys

from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args


def main():
    d = Xp01Diff()
    e = d.emu
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    snap = e.snapshot()
    for music, digital, args in ((1, 1, []), (0, 0, []), (1, 0, []), (0, 1, ["#MemStat"]),
                                 (1, 1, ["#DeBug"]), (1, 1, ["#MasterCheat", "#JumpCheat"])):
        e.restore(snap)
        d.heap.init(0x3060, 0x6800)
        set_args(e, ds, area, args)
        e.write(ds, 0x02AC, struct.pack("<H", music))
        e.write(ds, 0x02B0, struct.pack("<H", digital))
        d.check("1060:02CF", [], "Musik %d Digital %d %s" % (music, digital, args), 0)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
