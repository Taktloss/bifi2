#!/usr/bin/env python3
"""Differenztest XP01 Dialoge: 180C (Dialogmaschine, Menü, Eingabe), 1D22 (Sprechblasen,
Auswahlmenü), 1E17 (Textfunktionen), 1104:0640 – mit echten Dialogbäumen (Raum-DLG und
DIALOG.DAT) nach game_init_resources und room_enter. Ganzer Speicher inkl. Rückpuffer.
Der Ereignisrückruf DS:1EAC bleibt leer (Raumcode wird getrennt geprüft).
Aufruf: test_dialog_vs_original.py [RÄUME…]"""
import random
import struct
import sys

import xp01diff
from xp01diff import Xp01Diff
from test_m1060_opts_vs_original import set_args
from test_anim_vs_original import sprites
from test_panel_vs_original import setup

HEAP_END = 0x7780  # test buffers (back buffer 64000 bytes) behind the room heap
xp01diff.NEAR |= {"180C:01B6", "180C:02A4", "180C:0666", "180C:069D", "180C:0932", "180C:0579", "1E17:000A"}


def trees(e, ds, ptr_off, choice=False):
    """Indices of real trees ("II") in the memory-group table at *DS:ptr_off (choice: only
    trees with a choice node)."""
    o, s = struct.unpack("<HH", e.read(ds, ptr_off, 4))
    out = []
    if s == 0 and o == 0:
        return out
    for i in range(400):
        to, ts = struct.unpack("<HH", e.read(s, o + 4 * i, 4))
        if to == 0 and ts == 0:
            break
        if e.read(ts, to, 2) != b"II":
            continue
        n = struct.unpack("<H", e.read(ts, to + 2, 2))[0]
        if not choice or any(struct.unpack("<H", e.read(ts, to + 4 + 8 * k, 2))[0] & 0xF == 0 for k in range(n)):
            out.append(i)
    return out


# At most 5 options × (84 + 1) bytes < DS:1EC4 = 500: longer option texts together overflow
# the slot buffer in the original (max wraps to FFFFh, see docs/modules/dialog.md).
SYN_TEXTS = [b"Ja.", b"Nein, danke.", b"Vielleicht\nspaeter", b"\x01\x01Farbig\r\x03\x05weiter", b"Lange " * 14,
             b"\x03\x04\x03\x04\x03\x04\x03\x04" + b"Langsam " * 9,
             b"\x03\x02fest", b"Name \x02\x00?", b"\x03\x01kurz\r\rPause"]


def synth_tree(rng):
    """Random tree: flags with speaker 0..3 (0 = choice), consumed/marker bits, the self-
    consuming values 1FF0h/9FF0h, events; follow lists point only forward (no endless
    text-less chains)."""
    n = rng.randrange(2, 12)
    nodes, tail = [], b""
    base = 4 + 8 * n
    for i in range(n):
        f = rng.choice([0, 1, 1, 2, 2, 3])
        r = rng.random()
        if r < 0.15:
            f |= 0x8000
        elif r < 0.3:
            f |= rng.choice([0x1000, 0x2000]) | rng.randrange(4) << 4
        elif r < 0.38:
            f = rng.choice([0x1FF0, 0x9FF0])
        ev = rng.choice([0, 0, 0, rng.randrange(1, 300)])
        txt = 0
        if f & 0xF or rng.random() < 0.8:
            txt = base + len(tail)
            tail += rng.choice(SYN_TEXTS) + b"\0"
        nxt = 0
        later = list(range(i + 1, n))
        if later and rng.random() < 0.85:
            nxt = base + len(tail)
            k = rng.randrange(1, min(5, len(later)) + 1) if rng.random() < 0.9 else 0
            tail += struct.pack("<H%dH" % k, k, *rng.sample(later, k))
        nodes.append(struct.pack("<HHHH", f, ev, txt, nxt))
    return b"II" + struct.pack("<H", n) + b"".join(nodes) + tail


def main():
    rng = random.Random(3)
    d = Xp01Diff()
    e = d.emu
    e.next_free = HEAP_END
    ds = e.seg(0x350A)
    area = e.alloc(0x400)
    set_args(e, ds, area, [])
    e.write(ds, 0x02AC, struct.pack("<H", 1))
    e.write(ds, 0x02B0, struct.pack("<H", 1))
    strs = e.alloc(0x800)
    texts = [b"Hallo!", b"Zeile eins\nZeile zwei\nund drei", b"Erst das\rdann das\r\rnach Pause",
             b"\x01\x01Farbe \x01\x02wechselt\x03\x05 und Geste", b"Name: \x02\x00!", b"\x03\x03schneller\x03\x03\x03",
             b"\x03\x04\x03\x04\x03\x04\x03\x04\x03\x04\x03\x04\x03\x04\x03\x04langsam", b"\x03\x01warten",
             b"\x03\x02fest", b"X" * 180, b"Ein sehr langer Satz, der umbrochen werden muss, damit er in die Blase passt.\nNoch was",
             b"", b"\r", b"a\n\nb", b"\x05abc", b"Erst\rdann\r\rPause\r\r\rEnde", b"Code \x07 mitten\x1f drin",
             b"\x01\x01A\nB\x01\x02C\nD", b"kurz\r"]
    toff, off = [], 0
    for t in texts:
        e.write(strs, off, t + b"\0")
        toff.append(off)
        off += len(t) + 1
    syn = e.alloc(0x2400)  # synthetic tree table (10 far pointers + 0) and trees at 0x40 + 0x380·i
    snap = e.snapshot()
    free = e.next_free
    rooms = [int(a) for a in sys.argv[1:]] or [1, 4, 5, 7, 8, 9, 14, 15, 16, 17, 20, 23, 24, 27, 30, 30, 30]
    for ri, r in enumerate(rooms):
        e.restore(snap)
        e.next_free = free
        d.heap.init(0x3060, HEAP_END)
        setup(d, rng)  # font from the (new) heap, back buffer, sprite target
        e.write(e.seg(0x303D), 2, struct.pack("<I", rng.getrandbits(32)))
        d.check_seq([("2819:0C80", [], 0xFFFF), ("1060:02CF", [], 0), ("173C:0007", [], 0), ("1751:000D", [], 0),
                     ("POKE:0000", [ds, 0x200E, 0], 0), ("POKE:0000", [ds, 0x200C, r], 0), ("19B6:0004", [], 0),
                     ("16E3:01E1", [], 0), ("1751:0067", [], 0), ("180C:0EAB", [rng.choice([0, 1])], 0),
                     # event callback: a ported function without side effects (room_kind)
                     ("180C:1A5B", [0x082B, e.seg(0x1F48)], 0)],
                    "Raum %d laden" % r)
        if r == 30:  # synthetic trees replace the room table
            for i in range(10):
                t = synth_tree(rng)
                assert len(t) <= 0x380
                e.write(syn, 0x40 + 0x380 * i, t)
                e.write(syn, 4 * i, struct.pack("<HH", 0x40 + 0x380 * i, syn))
            e.write(syn, 40, bytes(4))
            e.write(ds, 0x2D00, struct.pack("<HH", 0, syn))
            e.write(ds, 0x2BEA, bytes(rng.choice([0, 1]) for _ in range(4)))
        room_t = trees(e, ds, 0x2D00)
        glob1 = trees(e, ds, 0x1F46)
        glob0 = trees(e, ds, 0x1F42)
        pool = [t for t in room_t] + [~t for t in glob1] + [~(0x4000 + t) for t in glob0]
        if not pool:
            continue
        pool_c = trees(e, ds, 0x2D00, True) + [~t for t in trees(e, ds, 0x1F46, True)]
        pick = lambda: (rng.choice(pool_c) if pool_c and rng.random() < 0.6 else rng.choice(pool)) & 0xFFFF
        sp = [s for s in sprites(e, ds) if e.read(s[0], s[1] + 2, 1)[0] & 1]
        zseg = e.seg(0x332F)
        for k in range(100):
            calls = []
            for _ in range(rng.randrange(2, 9)):
                op = rng.random()
                if op < 0.06:  # speakers
                    n = rng.randrange(1, 11)
                    vert = rng.choice([0, 0x10, 0x20, 0x30])
                    kind = rng.random()
                    if kind < 0.4 and sp:
                        s = rng.choice(sp)
                        fn = rng.choice(["180C:1972", "180C:19B4"])
                        calls.append((fn, [n, vert, s[1], s[0]], 0))
                        if rng.random() < 0.5:  # anchor and scaling of the speaker sprite
                            calls.append(("POKE:0000", [s[0], s[1] + 2, (e.read(s[0], s[1] + 2, 2)[0]) | (rng.randrange(4) << 8)]))
                            calls.append(("POKE:0000", [s[0], s[1] + 0xE, rng.choice([0, 0x100, 0x80, 0xC0, 0x140])]))
                            calls.append(("POKE:0000", [s[0], s[1] + 0x10, rng.choice([0, 0x100, 0x80, 0xC0, 0x140])]))
                    elif kind < 0.5:
                        # kind + 3 = 3 (mouse); low bits set would give kind > 3, for which the original
                        # uses the caller's SI/DI/stack (no real caller does that)
                        calls.append((rng.choice(["180C:1972", "180C:19B4"]), [n, vert, 0, 0], 0))
                    elif kind < 0.7:
                        calls.append(("180C:19F8", [n, vert, rng.randrange(-20, 340) & 0xFFFF, rng.randrange(-20, 220) & 0xFFFF], 0))
                    else:
                        calls.append(("180C:1A24", [n, vert], 0))
                elif op < 0.14:
                    calls.append(("180C:164C", [pick()], 0xFFFF))
                elif op < 0.18:
                    for _ in range(rng.choice([1, 1, 1, 20])):
                        calls.append(("180C:169E", [pick()], 0xFFFF))
                elif op < 0.22:
                    calls.append(("180C:185C", [pick(), rng.choice([0, 1, 1, 3])], 0xFFFF))
                elif op < 0.24:
                    lo = rng.choice(room_t or [0])
                    calls.append(("180C:18B5", [lo, lo + rng.randrange(0, 4), rng.choice([0, 1])], 0xFFFF))
                elif op < 0.28:
                    m = rng.choice([0, 1, 2, 3])
                    s = rng.choice(sp) if sp else (0, 0, 0)
                    calls.append(("180C:172D", [toff[rng.randrange(len(texts))], strs, m, s[1], s[0],
                                                rng.randrange(0, 320), rng.randrange(0, 200)], 0xFFFF))
                elif op < 0.31:
                    calls.append(("180C:17D9", [toff[rng.randrange(len(texts))], strs], 0xFFFF))
                elif op < 0.55:
                    calls.append(("180C:1109", [rng.choice([0, 1, 2, 5, 10, 30, 60, 200, 1000])], 0xFFFF))
                elif op < 0.63:
                    calls.append(("180C:15F2", [], 0xFFFF))
                    if rng.random() < 0.5:
                        calls.append(("2C3C:1FA4", [], 0))
                elif op < 0.75:  # input
                    ev = rng.choice([0xFFFF, 0xFFFF, 5, 6, 7, 0, 3, 8])
                    code = rng.choice([0x20, 0x101, 0x105, 0x106, 0x105, 0x106, 0x403, 0x41, 0x1B])
                    if rng.random() < 0.5:
                        calls.append(("POKE:0000", [ds, 0x19B8, 0x2A]))
                        calls.append(("POKE:0000", [ds, 0x19BA, zseg]))
                        calls.append(("POKE:0000", [ds, 0x19B6, rng.randrange(-5, 80) & 0xFFFF]))
                    else:
                        calls.append(("POKE:0000", [ds, 0x19BA, 0]))
                        calls.append(("POKE:0000", [ds, 0x19B8, 0]))
                    calls.append(("POKE:0000", [ds, 0x1F38, rng.choice([0, 2])]))
                    calls.append(("POKE:0000", [ds, 0x19A6, ev]))
                    calls.append(("POKE:0000", [ds, 0x19AA, code]))
                    calls.append(("180C:0F22", [], 0xFFFF))
                elif op < 0.78:
                    calls.append(("180C:191F", [rng.choice([0, 1])], 0xFFFF))
                elif op < 0.81:
                    calls.append((rng.choice(["180C:193F", "180C:1950"]), [rng.choice([0, 1])], 0))
                elif op < 0.83:
                    calls.append(("180C:1A86", [rng.choice([0, 1])], 0))
                elif op < 0.85:
                    calls.append(("180C:1A39", [], 0xFFFF))
                elif op < 0.87:
                    calls.append(("180C:1A6D", [rng.choice([0, 1, 1])], 0))
                elif op < 0.89:
                    calls.append(("POKE:0000", [ds, 0x19AC, rng.randrange(0, 320)]))
                    calls.append(("POKE:0000", [ds, 0x19AE, rng.randrange(0, 200)]))
                elif op < 0.92:  # text helpers directly
                    t = toff[rng.randrange(len(texts))]
                    fn = rng.choice(["1E17:01A0", "1E17:00B5", "1E17:0100", "1E17:014F", "1E17:002D", "1E17:01FB", "1D22:0558"])
                    if fn == "1E17:01A0":
                        calls.append((fn, [t, strs, rng.choice([0, 1, 2, 3, 5, 10, 0xFFFF]), rng.choice([0, 1, 0xFFFF, 2])], 0xFFFFFFFF))
                    elif fn == "1E17:002D":
                        calls.append((fn, [0x1768, ds, t, strs, 0x700, strs, rng.choice([0, 1, 2, 5, 7, 8, 11, 12, 20, 200])], 0xFFFFFFFF))
                    elif fn == "1E17:01FB":
                        calls.append((fn, [t, strs], 0))
                    elif fn == "1D22:0558":
                        calls.append((fn, [t, strs, rng.choice([0, 10, 60, 120, 200, 400])], 0xFFFF))
                    else:
                        calls.append((fn, [t, strs, 0x700, strs, rng.choice([0, 1, 2, 5, 20, 200])], 0xFFFFFFFF))
                else:
                    calls.append(("180C:1A6D", [1], 0))
            d.check_seq(calls, "Raum %d.%d Schritt %d" % (r, ri, k))
    sys.exit(d.report())


if __name__ == "__main__":
    main()
