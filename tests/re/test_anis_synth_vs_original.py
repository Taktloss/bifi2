#!/usr/bin/env python3
"""Differenztest XP01 13F7 mit synthetischem ANIS-Bytecode: ein eigenes ANIS-Objekt
(globales ANI über DS:1F30, Objekt +74 = 0) wird an Ebenen-Sprites eines echten Raums
gebunden – einzeln (Modus 7) oder mit Teilliste (Modus 8, Teil-Sprites Modus 9) – und mit
zufälligen Programmen aus allen Opcodes ausgeführt. Ergänzt test_anim_vs_original.py um die
Pfade, die die Spieldaten nicht erreichen. Programme, die im Original nicht zurückkehren
(Endlosschleife ohne Bildbefehl), werden vorab verworfen.
Aufruf: test_anis_synth_vs_original.py [FÄLLE] [SEED]"""
import random
import struct
import sys

import xp01diff  # noqa: F401 (sets up the import path)
from emu import SENTINEL
from unicorn.x86_const import UC_X86_REG_CS, UC_X86_REG_IP
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_room_load_vs_original import HEAP_END
from test_anim_vs_original import sprites

ROOMS = [1, 2, 5, 10, 20, 30]
OBJ, PARTS, CODE = 0x0040, 0x0100, 0x0400  # A:0000 = global ANI block {"AN", ?, list}


class Gen:
    """Random ANIS program (offsets relative to the base A:0000)."""

    def __init__(self, rng, frames, nseq):
        self.rng, self.frames = rng, frames
        self.instrs = []  # (offset, bytes or callable(targets)->bytes)
        self.nseq = nseq

    def frame(self):
        r = self.rng
        return 0xFF if r.random() < 0.06 else r.randrange(self.frames)

    def instr(self):
        r = self.rng
        f = self.frame
        k = r.random()
        T = lambda: ("T",)  # placeholder for a target word
        if k < 0.36:  # frame commands
            g = r.random()
            if g < 0.45:
                v = r.choices(range(8), [8, 8, 6, 6, 6, 6, 1, 1])[0]
                b = [0x80 | v, f()]
                if v in (2, 4):
                    b += [r.randrange(1, 40)]
                elif v in (3, 5):
                    lo = r.randrange(0, 30)
                    b += [lo, lo + r.randrange(-3, 30) & 0xFF]
                return b
            if g < 0.8:
                v = r.choices(range(8), [8, 8, 6, 6, 6, 6, 1, 1])[0]
                n = r.randrange(1, 5)
                b = [0xA0 | v]
                if v == 2:
                    b += [r.randrange(1, 40)]
                elif v == 3:
                    b += [r.randrange(0, 10), r.randrange(0, 40)]
                b += [n]
                if v == 4:
                    for _ in range(n):
                        b += [f(), r.randrange(1, 30)]
                elif v == 5:
                    for _ in range(n):
                        lo = r.randrange(0, 20)
                        b += [f(), lo, lo + r.randrange(0, 20)]
                else:
                    b += [f() for _ in range(n)]
                return b
            grp = r.choice([0x88, 0x90, 0x98])
            m = r.choices(range(8), [6, 6, 6, 6, 6, 6, 1, 1])[0]
            b = [grp | m]
            if m == 2:
                b += [r.randrange(1, 30)]
            elif m == 3:
                b += [r.randrange(0, 10), r.randrange(0, 30)]
            if m in (6, 7):
                return b
            n = r.randrange(1, 6)
            b += [n]
            for _ in range(n):
                b += [f()]
                if m == 4:
                    b += [r.randrange(1, 30)]
                elif m == 5:
                    lo = r.randrange(0, 20)
                    b += [lo, lo + r.randrange(0, 20)]
            return b
        op = r.choices(range(0x1A), [3, 7, 7, 4, 5, 2, 2, 2, 2, 2, 2, 5, 4, 2, 1, 4, 2, 2, 1, 1, 1, 1, 2, 1, 2, 1])[0]
        if op == 0x19:  # invalid group (ends the sequence)
            return [r.choice([0x19, 0x40, 0x7F, 0xA8, 0xF0])]
        if op in (0, 1, 2, 5, 6):
            return [op]
        if op in (3, 4, 0xC, 0xD):
            return [op, T()]
        if op == 7:
            return [op, f()]
        if op == 8:
            n = r.randrange(0, 4)
            return [op, n] + [f() for _ in range(n)]
        if op == 9:
            n = r.randrange(0, 3)
            b = [op, n]
            for _ in range(n):
                b += [f(), r.choice([0xFF, r.randrange(self.nseq)]), T()]
            return b
        if op == 0xA:
            return [op, r.randrange(0, 60)]
        if op == 0xB:
            return [op, r.randrange(0, 5), T()]
        if op in (0xE, 0xF):
            n = r.randrange(1, 4)
            return [op, n] + [T() for _ in range(n)]
        if op == 0x10:
            return [op, r.randrange(0, 40)]
        if op == 0x11:
            lo = r.randrange(0, 20)
            return [op, lo, lo + r.randrange(-2, 30) & 0xFF]
        if op in (0x12, 0x13):
            return [op, ("W", r.randrange(-12, 13))]
        if op in (0x14, 0x15):
            return [op, ("W", r.randrange(0, 300))]
        if op == 0x16:
            return [op] + [("W", r.randrange(-8, 9)), ("W", r.randrange(-8, 9)),
                           ("W", r.choice([0, 0, 10, 30])), ("W", r.choice([0, 0, 12, 25]))]
        if op == 0x17:
            return [op, ("W", r.randrange(0, 100))]
        return [0x18, r.choice([0, 1, 2, 2, 3])]

    def build(self, count):
        layout, off = [], CODE
        for _ in range(count):
            b = self.instr()
            layout.append((off, b))
            off += sum(2 if isinstance(x, tuple) else 1 for x in b)
        starts = [o for o, _ in layout]
        out = bytearray()
        for _, b in layout:
            for x in b:
                if isinstance(x, tuple):
                    v = (self.rng.choice(starts) if self.rng.random() < 0.95 else 0) if x[0] == "T" else x[1]
                    out += struct.pack("<H", v & 0xFFFF)
                else:
                    out.append(x)
        seqs = [self.rng.choice(starts) for _ in range(self.nseq)]
        return bytes(out), seqs


def main():
    n_cases = int(sys.argv[1]) if len(sys.argv) > 1 else 60
    rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 11)
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    A = e.alloc(0x2000)
    base = e.snapshot()
    loaded = {}
    for r in ROOMS:
        e.restore(base)
        d.heap.init(0x3060, HEAP_END)
        d.check_seq([("1060:02CF", [], 0), ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0),
                     ("19B6:0004", [], 0), ("2C3C:1FC4", [], 0), ("16E3:01E1", [], 0)], "Raum %d laden" % r)
        loaded[r] = e.snapshot()

    def u16(s, o):
        return struct.unpack("<H", e.read(s, o, 2))[0]

    def returns(calls):
        snap = e.snapshot()
        ok = True
        for addr, args, _ in calls:
            sg, of = (int(x, 16) for x in addr.split(":"))
            e.call_far(e.seg(sg), of, args, max_insns=4_000_000)
            if (e.uc.reg_read(UC_X86_REG_CS), e.uc.reg_read(UC_X86_REG_IP)) != (SENTINEL[0], SENTINEL[1]):
                ok = False
                break
        e.restore(snap)
        return ok

    skipped = 0
    for case in range(n_cases):
        r = rng.choice(ROOMS)
        e.restore(loaded[r])
        e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
        sp = [s for s in sprites(e, ds) if s[2] not in (6,)]
        rng.shuffle(sp)
        main_s = sp[0]
        cnt = max(1, e.read(main_s[0], main_s[1] + 0x15, 1)[0])
        composite = rng.random() < 0.45 and len(sp) > 2
        sid = e.read(main_s[0], main_s[1] + 0x13, 1)[0]
        found = not composite and sid != 0 and rng.random() < 0.35  # bound later by ani_find_for_sprite
        nseq = rng.randrange(1, 5)
        g = Gen(rng, 8 if composite else min(cnt, 8), nseq)
        code, seqs = g.build(rng.randrange(6, 40))
        e.write(A, 0, bytes(0x2000))
        obj = bytearray(0x78 + 2 * nseq)
        obj[4] = nseq
        obj[0xE] = rng.randrange(1, 30)
        obj[0xC] = rng.randrange(0, 10)
        obj[0xD] = obj[0xC] + rng.randrange(0, 20)
        struct.pack_into("<HH", obj, 0x70, main_s[1], main_s[0])
        for i, o in enumerate(seqs):
            struct.pack_into("<H", obj, 0x78 + 2 * i, o)
        struct.pack_into("<h", obj, 2, -e.read(main_s[0], main_s[1] + 0x13, 1)[0])

        def bind(s, mode):
            e.write(s[0], s[1] + 0x12, bytes([mode]))
            e.write(s[0], s[1] + 1, b"\x01")
            e.write(s[0], s[1] + 0x18, struct.pack("<HH", OBJ, A))
            fl = e.read(s[0], s[1] + 2, 1)[0] | 1
            e.write(s[0], s[1] + 2, bytes([fl & 0xFD]))
            e.write(s[0], s[1] + 0x16, struct.pack("<H", 0))

        if found:
            struct.pack_into("<HH", obj, 0x70, 0, 0)
            e.write(main_s[0], main_s[1] + 0x12, b"\0")
            e.write(main_s[0], main_s[1] + 2, bytes([e.read(main_s[0], main_s[1] + 2, 1)[0] | 1]))
        else:
            bind(main_s, 8 if composite else 7)
        if composite:
            parts = [main_s] + sp[1:rng.randrange(2, min(6, len(sp)) + 1)]
            off = PARTS
            pb = bytearray()
            for i, s in enumerate(parts):
                c = max(1, e.read(s[0], s[1] + 0x15, 1)[0])
                per_frame = rng.random() < 0.35
                nxt = 0 if i == len(parts) - 1 else off + 0x4A
                ent = bytearray(0x4A)
                struct.pack_into("<HH", ent, 0, nxt, 0x100 if per_frame else (0 if i == 0 else rng.randrange(1, 8)))
                struct.pack_into("<HH", ent, 6, s[1], s[0])
                if i > 0:
                    bind(s, 9)
                fr = lambda: rng.randrange(c) if i == 0 or rng.random() > 0.1 else 0xFF
                if per_frame:
                    for f in range(8):
                        struct.pack_into("<BBhh", ent, 0xA + 8 * f, 0 if (i == 0 and rng.random() < 0.5) else rng.randrange(0, 8),
                                         fr(), rng.randrange(-20, 21), rng.randrange(-20, 21))
                else:
                    struct.pack_into("<hh", ent, 0xA, rng.randrange(-20, 21), rng.randrange(-20, 21))
                    for f in range(8):
                        ent[0xE + f] = fr()
                pb += ent
                off += 0x4A
            e.write(A, PARTS, bytes(pb))
            struct.pack_into("<H", obj, 0, PARTS)
        for s in sp[-3:]:  # plain sprite modes the room data rarely uses: 2 (ping-pong), > 0Ah
            if s != main_s and rng.random() < 0.5 and e.read(s[0], s[1] + 0x12, 1)[0] == 0:
                e.write(s[0], s[1] + 0x12, bytes([rng.choice([2, 2, 2, 11, 0x40])]))
                e.write(s[0], s[1] + 2, bytes([e.read(s[0], s[1] + 2, 1)[0] | 1]))
                if e.read(s[0], s[1] + 0x14, 1)[0] == 0:
                    e.write(s[0], s[1] + 0x14, bytes([rng.randrange(1, 20)]))
        e.write(ds, 0x2D1C, bytes(4))
        e.write(A, 0, b"AN\0\0" + struct.pack("<HHI", OBJ, A, 0))
        e.write(A, OBJ, bytes(obj))
        e.write(A, CODE, code)
        e.write(ds, 0x1F30, struct.pack("<HH", 0, A))
        e.write(ds, 0x1F3E, bytes(4))
        e.write(ds, 0x02B0 + 0, struct.pack("<H", 1))
        an = e.read(main_s[0], main_s[1], 2)
        tries = 0
        for k in range(12):
            calls = []
            for _ in range(rng.randrange(2, 8)):
                op = rng.random()
                if op < 0.65:
                    calls.append(("13F7:02D0", [rng.choice([0, 1, 2, 5, 8, 15, 30, 80, 200])], 0))
                elif op < 0.85:
                    calls.append(("13F7:1CF9", [main_s[1], main_s[0], rng.randrange(nseq)], 0))
                elif op < 0.9 or (found and op < 0.93):
                    calls.append(("13F7:1DAE", [main_s[1], main_s[0], rng.randrange(nseq)], 0xFFFF))
                elif found and op < 0.95:
                    calls.append(("1F48:01A1", [main_s[1], main_s[0]], 0))
                elif op < 0.95:
                    calls.append(("16E3:01E1", [], 0))
                    calls.append(("2C3C:1FA4", [], 0))
                else:
                    calls.append(("13F7:0001", [main_s[1], main_s[0]], 0))
            if not returns(calls):
                skipped += 1
                break
            d.check_seq(calls, "Fall %d (Raum %d, %s) Schritt %d" % (case, r, "Teile" if composite else "einzeln", k))
    print("%d Folgen ohne Rückkehr im Original verworfen" % skipped)
    sys.exit(d.report())


if __name__ == "__main__":
    main()
