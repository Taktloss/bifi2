#!/usr/bin/env python3
"""Differenztest XP01 1B7E (Übergang, Vorhang, Bänder, Abblenden, Grafikzustand) auf dem ganzen Speicher
samt DAC. Wartestellen über die Stubs des Prüfstands (Watchdog: DS:1CF6 += 1)."""
import random
import sys

from xp01diff import Xp01Diff


def main():
    rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 4)
    d = Xp01Diff()
    e = d.emu
    buf = e.alloc(64000 + 16)
    clip = e.alloc(16)
    sv = e.alloc(32)
    ds = e.dgroup

    def setup():
        e.write(buf, 0, bytes([0x40, 1, 0xC8, 0, 8, 0, buf & 255, buf >> 8]) +
                bytes(rng.randrange(256) for _ in range(64000)))
        e.write(0xA000, 0, bytes(rng.randrange(256) for _ in range(64000)))
        e.write(ds, 0x19E8, bytes(rng.randrange(64) for _ in range(768)))
        e.write(clip, 0, bytes(rng.randrange(256) for _ in range(16)))
        return [("POKE:0000", [ds, 0x1D24, 0]), ("POKE:0000", [ds, 0x1D26, buf]),
                ("POKE:0000", [ds, 0x19E4, 0]), ("POKE:0000", [ds, 0x19E6, clip]),
                ("POKE:0000", [ds, 0x02C4, 0]), ("POKE:0000", [ds, 0x02C6, 0xA000])]

    for mask in range(0, 8):
        d.check_seq(setup() + [("1B7E:0215", [mask], 0)], "transition %d" % mask)
    for k in range(3):
        d.check_seq(setup() + [("1B7E:039F", [], 0)], "curtain %d" % k)
        d.check_seq(setup() + [("1B7E:0C80", [], 0)], "bands_in %d" % k)
        d.check_seq(setup() + [("1B7E:0D39", [], 0)], "bands_out %d" % k)
        d.check_seq(setup() + [("1B7E:0A70", [], 0)], "palette_fade_out %d" % k)
        d.check_seq(setup() + [("1B7E:00F0", [0, sv], 0), ("1B7E:053C", [], 0), ("2B72:0224", [0, 0], 0),
                               ("1B7E:013B", [0, sv], 0)], "state %d" % k)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
