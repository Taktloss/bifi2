#!/usr/bin/env python3
"""Gemeinsamer Prüfstand: XP01-Funktionen im emulierten Original und im Port auf demselben
Speicherabbild ausführen und den gesamten Speicher vergleichen.

Original und Port laden XP01 wie DOSBox (PSP 0814h, Abbild ab 0824h). Verglichen wird der
ganze Speicher außer dem Emulator-Stapel (Segment 9000h–9FFFh, dort liegt auch der
Arbeitsbereich des Ports) und der Rücksprungmarke (0F00:0000).
DOS-Dateidienste: im Original über einen INT-21h-Nachbau (Dateien aus re/private/run/c), im
Port über BIFI.PAK (BIFI_DATA). Beide beginnen je Prüfung mit leerer Handle-Tabelle.

    d = Xp01Diff()
    d.check("10D7:0220", [off, seg, lo, hi])            # eine Funktion
    d.check_seq([("2FF3:0005", [...]), ("2FF3:0071", [h])])   # Folge in einem Lauf
Rückgabewerte werden mitverglichen: je Aufruf AX, mit drittem Tupelelement eine Maske
(z. B. 0xFFFFFFFF für DX:AX, 0 für void).
"""
import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
from emu import Emu  # noqa: E402
from unicorn import UC_HOOK_CODE, UC_HOOK_INSN, UC_HOOK_MEM_READ  # noqa: E402
from unicorn.x86_const import UC_X86_INS_IN, UC_X86_INS_OUT  # noqa: E402
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX,  # noqa: E402
                               UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_FLAGS, UC_X86_REG_SS,
                               UC_X86_REG_SP, UC_X86_REG_CS, UC_X86_REG_IP)

PROBE = os.environ.get("BIFI_PROBE") or os.path.join(ROOT, "build/bifi_probe")  # BIFI_PROBE: anderer Build
GAME = os.path.join(ROOT, "re/private/run/c")
DATA = os.path.join(ROOT, "Bi-Fi 2 - Action in Hollywood")
MEM = 0x110000
# Left out of the comparison (Prog.skip): emulator stack (9000h), port scratch segment D000h
# (core::kScratchSeg; the original keeps those temporaries on its stack); sprite module
# CS:00C2..00D3 = internal clip temporaries of the sprite drawer (not reproduced by the port,
# see src/engine/m2ea0.cpp).
OPL_PORTS = (0x388, 0x38A, 0x220, 0x222, 0x228)
PIT_MEASURE = 456  # PIT ticks of the MUS measuring loop (as in src/engine/psm_mus.cpp)


def _s16(v):
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v


class Dos:
    """INT 21h wie core/dos.cpp (gleiche Semantik, Dateien aus dem installierten Spiel)."""

    def __init__(self):
        self.reset()

    def reset(self):
        self.files = {}
        self.vfiles = {}  # files written during this sequence (port: user directory of the probe)
        self.dta = (0x0814, 0x80)
        self.err = 0

    def _path(self, emu, seg, off):
        s = b""
        while len(s) < 128:
            c = emu.read(seg, off + len(s), 1)
            if c == b"\0":
                break
            s += c
        k = s.decode("cp437").upper().replace("/", "\\")
        for pre in ("C:\\BIFI2\\",):
            if k.startswith(pre):
                k = k[len(pre):]
        if len(k) >= 2 and k[1] == ":":
            k = k[2:]
        k = k.lstrip("\\")
        return os.path.join(GAME, *k.split("\\"))

    def __call__(self, emu, intno):
        if intno == 0x33:
            return self._mouse(emu)
        if intno != 0x21:
            return False
        uc = emu.uc
        rd = uc.reg_read
        ax, bx, cx, dx = rd(UC_X86_REG_AX), rd(UC_X86_REG_BX), rd(UC_X86_REG_CX), rd(UC_X86_REG_DX)
        ds = rd(UC_X86_REG_DS)
        ah, al = ax >> 8, ax & 0xFF
        flags = rd(UC_X86_REG_FLAGS) & ~1
        out = {}
        if ah == 0x25:  # set interrupt vector DS:DX
            emu.write(0, al * 4, struct.pack("<HH", dx, ds))
            return True
        if ah == 0x35:  # get interrupt vector -> ES:BX
            off, seg = struct.unpack("<HH", emu.read(0, al * 4, 4))
            uc.reg_write(UC_X86_REG_BX, off)
            uc.reg_write(UC_X86_REG_ES, seg)
            return True

        def fail(code):
            nonlocal flags
            flags |= 1
            out[UC_X86_REG_AX] = code
            self.err = code

        if ah == 0x1A:
            self.dta = (ds, dx)
        elif ah == 0x2F:
            out[UC_X86_REG_ES], out[UC_X86_REG_BX] = self.dta
        elif ah in (0x3C, 0x3D):
            path = self._path(emu, ds, dx)
            free = [h for h in range(5, 20) if h not in self.files]
            if not free:
                fail(4)
            elif ah == 0x3D and path not in self.vfiles and not os.path.isfile(path):
                fail(2)
            else:
                if ah == 0x3C:
                    data = bytearray()
                elif path in self.vfiles:
                    data = bytearray(self.vfiles[path])
                else:
                    data = bytearray(open(path, "rb").read())
                self.files[free[0]] = [path, data, 0, ah == 0x3C]
                out[UC_X86_REG_AX] = free[0]
        elif ah == 0x3E:
            if bx not in self.files:
                fail(6)
            else:
                f = self.files.pop(bx)
                if f[3]:  # written: kept for later opens in this sequence
                    self.vfiles[f[0]] = bytes(f[1])
        elif ah == 0x3F:
            if bx not in self.files:
                fail(6)
            else:
                f = self.files[bx]
                chunk = bytes(f[1][f[2]:f[2] + cx])
                emu.uc.mem_write(ds * 16 + dx, chunk)
                f[2] += len(chunk)
                out[UC_X86_REG_AX] = len(chunk)
        elif ah == 0x40:  # write CX bytes from DS:DX (CX = 0: truncate), as core/dos.cpp
            if bx not in self.files:
                fail(6)
            else:
                f = self.files[bx]
                if cx == 0:
                    del f[1][f[2]:]
                else:
                    chunk = bytes(emu.uc.mem_read(ds * 16 + dx, cx))
                    if len(f[1]) < f[2] + cx:
                        f[1].extend(bytes(f[2] + cx - len(f[1])))
                    f[1][f[2]:f[2] + cx] = chunk
                    f[2] += cx
                f[3] = True
                out[UC_X86_REG_AX] = cx
        elif ah == 0x42:
            if bx not in self.files:
                fail(6)
            elif al > 2:
                fail(1)
            else:
                f = self.files[bx]
                off = struct.unpack("<i", struct.pack("<I", (cx << 16) | dx))[0]
                base = (0, f[2], len(f[1]))[al]
                f[2] = base + off
                out[UC_X86_REG_AX], out[UC_X86_REG_DX] = f[2] & 0xFFFF, f[2] >> 16
        elif ah == 0x4E:
            path = self._path(emu, ds, dx)
            if path not in self.vfiles and not os.path.isfile(path):
                fail(18)
            else:
                seg, off = self.dta
                ent = bytearray(43)
                ent[0x15] = 0x20
                size = len(self.vfiles[path]) if path in self.vfiles else os.path.getsize(path)
                struct.pack_into("<I", ent, 0x1A, size)
                name = os.path.basename(path).upper().encode()[:12]
                ent[0x1E:0x1E + len(name)] = name
                emu.uc.mem_write(seg * 16 + off, bytes(ent))
                out[UC_X86_REG_AX] = 0
        elif ah == 0x48:
            err, seg, blocks = DosMcb(emu).alloc(bx)
            if err:
                fail(err)
                out[UC_X86_REG_BX] = blocks
            else:
                out[UC_X86_REG_AX] = seg
        elif ah == 0x49:
            err = DosMcb(emu).free(rd(UC_X86_REG_ES))
            if err:
                fail(err)
        elif ah == 0x4A:
            es = rd(UC_X86_REG_ES)
            err, blocks = DosMcb(emu).resize(es, bx)
            if err:
                fail(err)
                if err != 7:
                    out[UC_X86_REG_BX] = blocks
            else:
                out[UC_X86_REG_AX] = es
        elif ah == 0x3A:  # remove directory: none, as core/dos.cpp
            fail(3)
        elif ah == 0x41:  # delete: files written in this sequence; game files are read-only
            path = self._path(emu, ds, dx)
            if path in self.vfiles:
                del self.vfiles[path]
            elif os.path.isfile(path):
                fail(5)
            else:
                fail(2)
        elif ah == 0x59:
            out[UC_X86_REG_AX], out[UC_X86_REG_BX], out[UC_X86_REG_CX] = self.err, 0, 0
        else:
            fail(1)
        for r, v in out.items():
            uc.reg_write(r, v & 0xFFFF)
        uc.reg_write(UC_X86_REG_FLAGS, flags)
        return True


SCRATCH = 0xD000
MOUSE_HW = 0x0F00  # SCRATCH:0F00 {present, mickeys x, mickeys y, buttons} (see tests/probe.cpp)
KEY_WORD = 0x0F10  # SCRATCH:0F10 BIOS key word for the INT 9 stub
CLICK_COUNT = 0x0F18  # SCRATCH:0F18 click countdown of the watchdog stub (see tests/probe.cpp)
EVENT_INDEX = 0x0F1A  # SCRATCH:0F1A current entry of the event script
EVENT_SCRIPT = 0x0F20  # SCRATCH:0F20 up to 16 × {delay, x, y, bits}: mickeys x/y or, with bit 8000h,
#   absolute pointer position DS:0486/0488 (and DS:0396 |= 3, "moved"); with bit 4000h the mouse
#   buttons (INT 33h/05h) become bits & 3, otherwise bits & 1FFFh are ORed into DS:0474; bit 2000h:
#   afterwards input_timer_slot(1) (2819:0D10) runs, as from the timer interrupt (mouse poll,
#   zone test, button events)
TRAMPOLINE = 0x0FA0  # SCRATCH:0FA0 (bit 1000h: key via the IVT) code for that call
BIOS_INT9 = (0xF000, 0x0100)


def _mouse_int(self, emu):
    uc = emu.uc
    ax = uc.reg_read(UC_X86_REG_AX)
    present, mx, my, btn = struct.unpack("<HhhH", emu.read(SCRATCH, MOUSE_HW, 8))
    if ax == 0:
        uc.reg_write(UC_X86_REG_AX, 0xFFFF if present else 0)
        uc.reg_write(UC_X86_REG_BX, 2)
    elif ax == 0x0B:
        uc.reg_write(UC_X86_REG_CX, mx & 0xFFFF)
        uc.reg_write(UC_X86_REG_DX, my & 0xFFFF)
        emu.write(SCRATCH, MOUSE_HW + 2, struct.pack("<hh", 0, 0))
    elif ax == 0x05:
        uc.reg_write(UC_X86_REG_AX, btn)
        for r in (UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX):
            uc.reg_write(r, 0)
    elif ax != 2:
        raise RuntimeError("INT 33h AX=%04X" % ax)
    return True


Dos._mouse = _mouse_int


def bios_int9(emu, scancode, word):
    """Same minimal BIOS INT 9 as Xp01::bios_int9 (src/engine/m2819.cpp)."""
    sh = emu.read(0x40, 0x17, 1)[0]
    up = scancode & 0x80
    bits = {0x36: 1, 0x2A: 2, 0x1D: 4, 0x38: 8}.get(scancode & 0x7F)
    if bits:
        sh = sh & ~bits if up else sh | bits
    elif not up and word:
        tail, = struct.unpack("<H", emu.read(0x40, 0x1C, 2))
        lo, hi = struct.unpack("<HH", emu.read(0x40, 0x80, 4))
        head, = struct.unpack("<H", emu.read(0x40, 0x1A, 2))
        nxt = tail + 2
        if not nxt < hi:
            nxt = lo
        if nxt != head:
            emu.write(0x40, tail, struct.pack("<H", word))
            emu.write(0x40, 0x1C, struct.pack("<H", nxt))
    emu.write(0x40, 0x17, bytes([sh & 0xFF]))
# near functions (called with a near return address)
NEAR = {"1060:06C7", "1060:05BA", "1060:067C", "1060:02CF", "16E3:0005",
        "2746:00A4", "2746:00F6", "2746:0188", "2746:01FE",
        "1076:1029", "1076:107E", "105C:00E4"}  # XP00
FATAL_MASK = -1  # compare 'ended with fatal_exit' exactly
PSP = 0x0814
FIRST_MCB = 0x07C9   # as core::DosMcb::kFirstMcb
ARENA = 0x3232       # DS:007D after the Turbo C start-up (stack end), as in DOSBox-X
TEST_BUFFERS = 0x6800


class DosMcb:
    """DOS 48h/49h/4Ah wie core/dosmcb.cpp (DOSBox-X-Semantik, MCB-Kette ab 07C9h)."""

    def __init__(self, emu):
        self.e = emu

    def _w(self, m, o):
        return struct.unpack("<H", self.e.read(m, o, 2))[0]

    def _sw(self, m, o, v):
        self.e.write(m, o, struct.pack("<H", v & 0xFFFF))

    def typ(self, m): return self.e.read(m, 0, 1)
    def own(self, m): return self._w(m, 1)
    def size(self, m): return self._w(m, 3)
    def set_typ(self, m, t): self.e.write(m, 0, t)
    def set_own(self, m, v): self._sw(m, 1, v)
    def set_size(self, m, v): self._sw(m, 3, v)
    def valid(self, m): return self.typ(m) in (b"M", b"Z")
    def last(self, m): return self.typ(m) == b"Z"

    def reset(self, program_paras, top):
        prog = PSP - 1
        for m, size in ((FIRST_MCB, prog - FIRST_MCB - 1), (prog, program_paras)):
            self.set_typ(m, b"M"); self.set_own(m, PSP); self.set_size(m, size)
            self.e.write(m, 8, b"XP01\0\0\0\0")
        rest = PSP + program_paras
        self.set_typ(rest, b"Z"); self.set_own(rest, 0); self.set_size(rest, top - rest - 1)

    def _name(self, m):
        name = self.e.read(PSP - 1, 8, 8).split(b"\0")[0]
        self.e.write(m, 8, name.ljust(8, b"\0"))

    def compress(self, first=0):
        m = FIRST_MCB
        while not self.last(m):
            nxt = (m + self.size(m) + 1) & 0xFFFF
            if not self.valid(nxt):
                raise RuntimeError("DOS: MCB-Kette zerstört bei %04X" % m)
            if m >= first and self.own(m) == 0 and self.own(nxt) == 0:
                self.set_size(m, self.size(m) + self.size(nxt) + 1)
                self.set_typ(m, self.typ(nxt))
            else:
                m = nxt

    def alloc(self, blocks):
        self.compress()
        big, m = 0, FIRST_MCB
        while True:
            if self.own(m) == 0:
                bs = self.size(m)
                if bs < blocks:
                    big = max(big, bs)
                elif bs == blocks:
                    self.set_own(m, PSP)
                    return 0, m + 1, blocks
                else:
                    nxt = m + blocks + 1
                    self.set_own(nxt, 0); self.set_typ(nxt, self.typ(m)); self.set_size(nxt, bs - blocks - 1)
                    self.set_size(m, blocks); self.set_typ(m, b"M"); self.set_own(m, PSP); self._name(m)
                    return 0, m + 1, blocks
            if self.last(m):
                return 8, 0, big
            m = (m + self.size(m) + 1) & 0xFFFF

    def free(self, seg):
        m = (seg - 1) & 0xFFFF
        if not self.valid(m):
            return 9
        self.set_own(m, 0)
        return 0

    def resize(self, seg, blocks):
        m = (seg - 1) & 0xFFFF
        if not self.valid(m):
            return 7, blocks
        self.compress(m)
        total = self.size(m)
        nxt = (seg + total) & 0xFFFF
        if blocks <= total:
            if blocks == total:
                if self.own(m) == 0:
                    self.set_own(m, PSP)
                return 0, blocks
            nn = seg + blocks
            self.set_size(m, blocks)
            self.set_typ(nn, self.typ(m))
            if self.last(m):
                self.set_typ(m, b"M")
            self.set_size(nn, total - blocks - 1); self.set_own(nn, 0); self.set_own(m, PSP)
            self.compress()
            return 0, blocks
        if not self.last(m) and self.own(nxt) == 0:
            total += self.size(nxt) + 1
        if blocks < total:
            if not self.last(m):
                self.set_typ(m, self.typ(nxt))
            self.set_size(m, blocks)
            rest = seg + blocks
            self.set_size(rest, total - blocks - 1); self.set_typ(rest, self.typ(m)); self.set_own(rest, 0)
            self.set_typ(m, b"M"); self.set_own(m, PSP)
            return 0, blocks
        if self.own(nxt) == 0 and not self.last(m):
            self.set_typ(m, self.typ(nxt))
        self.set_size(m, total)
        if blocks == total:
            self.set_own(m, PSP)
            return 0, blocks
        return 8, total


class Prog:
    """Was der Prüfstand je Programm wissen muss (XP01, XP00)."""

    def __init__(self, name, dgroup, heap, arena, fatal, probe, psm, timer, ticks, sprite, surf=None,
                 inp=(0x2819, 0, 0, 0, 0), p2l=(0x1E5C, 0), fx=(0x1B7E, 0), img=(0x1DE4, 0)):
        self.name = name            # Datei re/private/unpacked/<name>.unp.exe
        self.dgroup = dgroup        # Ghidra-Segment DGROUP
        self.heap = heap            # Speicherverwaltung: (Ghidra-Segment, DS:psp, DS:arena, DS:arena_end)
        self.arena = arena          # Arenastart nach dem Turbo-C-Start (Stapelende)
        self.fatal = fatal          # fatal_exit (Ghidra-Adresse)
        self.probe = probe          # Befehl von bifi_probe
        self.psm = psm              # PSM-Anbindung (Ghidra-Segment, XP01 2975 = XP00 1AB4)
        self.timer = timer          # Timerkern (XP01 29C8 = XP00 1B07, gleiche Offsets)
        self.ticks = ticks          # DS: 1/100-s-Zähler des Zählerblocks (+0Eh)
        self.sprite = sprite        # Sprites/Schrift: (Ghidra-Segment, Verschiebung gegen XP01 2EA0)
        self.surf = surf            # Zeichenfläche: (Ghidra-Segment, {XP01-Offset: eigener}) oder None
        # Eingabemodul: (Ghidra-Segment, Abzug DGROUP 0394…04A0, DGROUP 1980…19BC, CS < 09A1,
        # CS ab 09E0) gegen XP01 2819 (docs/modules/xp00.md)
        self.inp = inp
        self.p2l = p2l              # P2L: (Ghidra-Segment, Abzug gegen XP01 1E5C)
        self.fx = fx                # gemeinsame Effekt-Hilfen: (Ghidra-Segment, Abzug gegen XP01 1B7E)
        self.img = img              # Bildhilfen 004E/00A0: (Ghidra-Segment, Abzug gegen XP01 1DE4)
        spr = (sprite[0] - 0x1000 + 0x0824) * 16 + sprite[1]
        # Clip-Hilfsvariablen CS:00C2…00D3 des Sprite-Moduls (im Port nicht nachgebildet)
        self.skip = [(0x90000, 0xA0000), (0xD0000, 0xD1000), (spr + 0xC2, spr + 0xD4)]

    def addr(self, a):
        """XP01-Adresse eines gemeinsamen Moduls (2975, 29C8) für dieses Programm umsetzen."""
        seg, off = a.split(":")
        if seg == "2B72" and self.surf:
            return "%04X:%04X" % (self.surf[0], self.surf[1][int(off, 16)])  # KeyError: fehlt hier
        if seg == "2819":
            return "%04X:%04X" % (self.inp[0], self.in_cs(int(off, 16)))
        if seg == "1E5C":
            return "%04X:%04X" % (self.p2l[0], int(off, 16) - self.p2l[1])
        if seg == "1DE4" and self.img[1]:  # nur 004E/00A0 gemeinsam
            return "%04X:%04X" % (self.img[0], int(off, 16) - self.img[1])
        if seg == "1B7E" and self.fx[1]:  # nur 04E2…059C gemeinsam
            return "%04X:%04X" % (self.fx[0], int(off, 16) - self.fx[1])
        if seg == "2EA0":
            return "%04X:%04X" % (self.sprite[0], (int(off, 16) + self.sprite[1]) & 0xFFFF)
        return {"2975": "%04X" % self.psm, "29C8": "%04X" % self.timer}.get(seg, seg) + ":" + off

    def in_ds(self, o):
        """XP01-DGROUP-Offset des Eingabemoduls für dieses Programm."""
        return o - (self.inp[2] if o >= 0x1900 else self.inp[1])

    def in_cs(self, o):
        """XP01-CS-Offset des Eingabemoduls für dieses Programm."""
        return o - (self.inp[3] if o < 0x09A1 else self.inp[4])


XP01 = Prog("xp01", 0x350A, (0x307D, 0x6F, 0x7D, 0x81), ARENA, "1104:084E", "call", 0x2975, 0x29C8, 0x1CF6,
            (0x2EA0, 0))


class Heap:
    """Startzustand für die Originalverwaltung 307D/1D4F (läuft im Emulator, Port: core/heap.cpp)."""

    def __init__(self, emu, dgroup_seg, prog=XP01):
        self.e = emu
        self.ds = dgroup_seg
        self.prog = prog

    def init(self, end=TEST_BUFFERS, setup=True, dos_block=True):
        """DOS-Kette wie nach dem Turbo-C-Start (Programm bis 3232h, frei bis `end`).
        setup: heap_setup (307D:0036) wie im Original (Arena-Kopf 3232h, Programmblock bis 3233h);
        dos_block: danach der 40h-Paragraphen-Block von 2FB8:0270 (wie in sys_init), der das
        Wachsen der Arena verhindert."""
        e = self.e
        code, ds_psp, ds_arena, ds_end = self.prog.heap
        arena = self.prog.arena
        cs = e.seg(code)
        img = e.mz.image
        base = (code - 0x1000) * 16
        e.write(cs, 0, bytes(img[base:base + 0x36]))       # code-segment variables
        e.write(cs, 0x756, bytes(img[base + 0x756:base + 0x758]))  # mem_alloc: setup pending
        e.uc.ctl_flush_tb()  # the patched code may be translated already
        mcb = DosMcb(e)
        mcb.reset(arena - PSP, end)
        w = lambda o, v: e.write(self.ds, o, struct.pack("<H", v & 0xFFFF))
        w(ds_psp, PSP); w(ds_arena, arena); w(ds_end, arena)
        if not setup:
            return
        w(ds_end, arena + 1)
        e.write(cs, 0x32, struct.pack("<H", self.ds))
        mcb.resize(PSP, arena + 1 - PSP)
        e.write(arena, 0, struct.pack("<8H", 0, 0, 0, 0xFFFF, 0, 0x5A, 0, 0))
        if dos_block:
            mcb.alloc(0x40)


class Xp01Diff:
    def __init__(self, prog=XP01):
        self.prog = prog
        self.dos = Dos()
        self.emu = Emu(os.path.join(ROOT, "re/private/unpacked/%s.unp.exe" % prog.name),
                       dgroup=prog.dgroup - 0x1000 + 0x0824, load_seg=0x0824, int_handler=self.dos)
        self.tmp = tempfile.mkdtemp()
        self.failures = 0
        self.cases = 0
        self.unfinished = 0
        # Test buffers (emu.alloc) live above DOS memory (TEST_BUFFERS). The original's memory
        # manager 307D runs in the emulator (DOS 48h/49h/4Ah: DosMcb), the port's is core/heap.cpp.
        self.heap = Heap(self.emu, self.emu.dgroup, prog)
        self.heap.init(TEST_BUFFERS)
        self.emu.next_free = TEST_BUFFERS
        # fatal_exit (XP01 1104:084E, XP00 1076:080C) ends the program: stop there (the port
        # throws FatalExit).
        self.fatal = None
        fs, fo = (int(x, 16) for x in prog.fatal.split(":"))
        fe = self.emu.seg(fs) * 16 + fo
        self.emu.uc.hook_add(UC_HOOK_CODE, self._fatal_hook, begin=fe, end=fe)
        # VGA ports: DAC (3C7/3C8/3C9) is compared like memory; 3DAh toggles bit 3 on every
        # read, so each retrace wait (2B72:0130) ends after two reads.
        self.dac = bytearray(768)
        self.dac_w = self.dac_r = 0
        self.retrace = 0
        # Device log (compared with the probe's, appended after memory and DAC): 8-byte entries
        # <kind, a, b, c>; kind 1 = OPL write (index port, register, value), 2/3 = timer driver
        # API calls (tests stub 29C8:11BE/10EE and append them via devlog_add).
        self.devlog = bytearray()
        self.opl_index = {}
        self.pit2_reads = 0
        self.hw = None  # enable_pchw()
        self.skip_extra = []  # further linear ranges [lo, hi) left out of the comparison (per test)
        self.max_insns = 200_000_000  # instruction limit of one original call (long sequences: more)
        self.emu.uc.hook_add(UC_HOOK_INSN, self._in, None, 1, 0, UC_X86_INS_IN)
        self.emu.uc.hook_add(UC_HOOK_INSN, self._out, None, 1, 0, UC_X86_INS_OUT)
        # Stubs for hardware waits, identical in the probe (tests/probe.cpp): the timer
        # watchdog (29C8:1965) inside busy-wait loops lets 1/100 s pass (DS:1CF6 += 1).
        self.stubs = {}
        if prog is not XP01:  # XP00: watchdog as for XP01 (ticks, click countdown, event script)
            self.stub(prog.addr("29C8:1965"), self._watchdog)
            self.stub("11E8:02A7", lambda: 0)  # video_enable/video_disable as below
            self.stub("11E8:02B7", lambda: 0)
        if prog is XP01:
            self.stub("29C8:1965", self._watchdog)
            # video_enable/video_disable (INT 10h/12h, BL=36h): screen on/off, no memory effect
            self.stub("10D7:02AB", lambda: 0)
            self.stub("10D7:02BB", lambda: 0)
        # BIOS keyboard handler at F000:0100 (the old INT 9 the game chains to).
        self.scancode = 0
        lin = BIOS_INT9[0] * 16 + BIOS_INT9[1]
        self.emu.uc.mem_write(lin, b"\xCF")  # iret (after the hook)
        self.emu.uc.hook_add(UC_HOOK_CODE, self._bios9, begin=lin, end=lin)
        self.emu.write(0, 0x24, struct.pack("<HH", BIOS_INT9[1], BIOS_INT9[0]))

    def _bios9(self, uc, address, size, user):
        word, = struct.unpack("<H", self.emu.read(SCRATCH, KEY_WORD, 2))
        bios_int9(self.emu, self.scancode, word)

    def irq(self, vector):
        """Hardware interrupt: call the handler from the vector table with an IRET frame."""
        from emu import SENTINEL, STACK_SEG, STACK_TOP
        uc = self.emu.uc
        off, seg = struct.unpack("<HH", self.emu.read(0, vector * 4, 4))
        sp = STACK_TOP - 6
        uc.mem_write(STACK_SEG * 16 + sp, struct.pack("<HHH", SENTINEL[1], SENTINEL[0], 0x0202))
        for r, v in ((UC_X86_REG_SS, STACK_SEG), (UC_X86_REG_SP, sp), (UC_X86_REG_DS, 0x40),
                     (UC_X86_REG_ES, 0), (UC_X86_REG_CS, seg), (UC_X86_REG_IP, off),
                     (UC_X86_REG_FLAGS, 0x0002)):
            uc.reg_write(r, v)
        uc.emu_start(seg * 16 + off, SENTINEL[0] * 16 + SENTINEL[1], count=10_000_000)

    def stub(self, addr, fn):
        addr = self.prog.addr(addr)
        sg, of = (int(x, 16) for x in addr.split(":"))
        lin = self.emu.seg(sg) * 16 + of
        self.stubs[lin] = fn
        self.emu.uc.hook_add(UC_HOOK_CODE, self._stub_hook, begin=lin, end=lin)

    def _stub_hook(self, uc, address, size, user):
        ax = self.stubs[address]() or 0
        if isinstance(ax, tuple):  # ("jump", seg, off): continue there, return address stays
            uc.reg_write(UC_X86_REG_CS, ax[1])
            uc.reg_write(UC_X86_REG_IP, ax[2])
            return
        ss, sp = uc.reg_read(UC_X86_REG_SS), uc.reg_read(UC_X86_REG_SP)
        ret_ip, ret_cs = struct.unpack("<HH", bytes(uc.mem_read(ss * 16 + sp, 4)))
        uc.reg_write(UC_X86_REG_AX, ax)
        uc.reg_write(UC_X86_REG_SP, sp + 4)
        uc.reg_write(UC_X86_REG_CS, ret_cs)
        uc.reg_write(UC_X86_REG_IP, ret_ip)

    def _watchdog_ticks(self):
        ds = self.emu.dgroup
        t = self.prog.ticks
        v = struct.unpack("<H", bytes(self.emu.uc.mem_read(ds * 16 + t, 2)))[0]
        self.emu.write(ds, t, struct.pack("<H", (v + 1) & 0xFFFF))

    def _watchdog(self):
        ds = self.emu.dgroup
        self._watchdog_ticks()
        n = struct.unpack("<H", self.emu.read(SCRATCH, CLICK_COUNT, 2))[0]
        if n:  # click countdown: reaching 0 sets the left-press bit DS:0474 |= 10h
            self.emu.write(SCRATCH, CLICK_COUNT, struct.pack("<H", n - 1))
            if n == 1:
                m = struct.unpack("<H", self.emu.read(ds, self.prog.in_ds(0x0474), 2))[0]
                self.emu.write(ds, self.prog.in_ds(0x0474), struct.pack("<H", m | 0x10))
        i = struct.unpack("<H", self.emu.read(SCRATCH, EVENT_INDEX, 2))[0]
        if i < 16:  # event script: the current entry counts down, then moves/clicks and advances
            e = EVENT_SCRIPT + 8 * i
            delay, dx, dy, bits = struct.unpack("<HhhH", self.emu.read(SCRATCH, e, 8))
            if delay:
                self.emu.write(SCRATCH, e, struct.pack("<H", delay - 1))
                if delay == 1:
                    if bits & 0x8000:
                        self.emu.write(ds, self.prog.in_ds(0x0486), struct.pack("<hh", dx, dy))
                        mv = struct.unpack("<H", self.emu.read(ds, self.prog.in_ds(0x0396), 2))[0]
                        self.emu.write(ds, self.prog.in_ds(0x0396), struct.pack("<H", mv | 3))  # moved: zone test
                    elif not bits & 0x1000:
                        p, mx, my, btn = struct.unpack("<HhhH", self.emu.read(SCRATCH, MOUSE_HW, 8))
                        mx = (mx + dx + 0x8000) % 0x10000 - 0x8000
                        my = (my + dy + 0x8000) % 0x10000 - 0x8000
                        self.emu.write(SCRATCH, MOUSE_HW, struct.pack("<HhhH", p, mx, my, btn))
                    if bits & 0x1000:  # key: x = scancode, y = BIOS word (keyboard IRQ)
                        self.scancode = dx & 0xFF
                        self.emu.write(SCRATCH, KEY_WORD, struct.pack("<H", dy & 0xFFFF))
                    elif bits & 0x4000:
                        self.emu.write(SCRATCH, MOUSE_HW + 6, struct.pack("<H", bits & 3))
                    else:
                        m = struct.unpack("<H", self.emu.read(ds, self.prog.in_ds(0x0474), 2))[0]
                        self.emu.write(ds, self.prog.in_ds(0x0474), struct.pack("<H", m | (bits & 0x1FFF)))
                    self.emu.write(SCRATCH, EVENT_INDEX, struct.pack("<H", i + 1))
                    code = b""
                    if bits & 0x1000:  # push ds; push 0; pop ds; pushf; call far [0024h]; pop ds
                        code += b"\x1E\x6A\x00\x1F\x9C\xFF\x1E\x24\x00\x1F"
                    if bits & 0x2000:  # timer slot 0 of the input module, as the timer interrupt would
                        seg = self.emu.seg(self.prog.inp[0])
                        code += (b"\x1E\xB8" + struct.pack("<H", ds) + b"\x8E\xD8\x6A\x01\x9A" +
                                 struct.pack("<HH", self.prog.in_cs(0x0D10), seg) + b"\x83\xC4\x02\x1F")
                    if code:
                        self.emu.write(SCRATCH, TRAMPOLINE, code + b"\xCB")
                        lin = SCRATCH * 16 + TRAMPOLINE  # Unicorn keeps translated code cached
                        self.emu.uc.ctl_remove_cache(lin, lin + 0x40)
                        return ("jump", SCRATCH, TRAMPOLINE)
        return 0

    def enable_pchw(self, legacy_pit_cs=()):
        """Emulated sound hardware (pchw.py, same model as src/core/pchw.h) for the PIC, DMA,
        PIT channel 2/port 61h and the SB16 ports. Hardware interrupts are taken by the
        emulated CPU between instructions while IF is set (global code hook – slow, opt-in).
        legacy_pit_cs: code segments (e.g. the MUS module) whose PIT-2/61h accesses keep the
        fixed measurement (PIT_MEASURE) – the port replaces the MUS measuring loop by the
        DOSBox-X value and does not touch these ports there."""
        from pchw import PcHw
        self.legacy_pit_cs = set(legacy_pit_cs)
        self.hw = PcHw(lambda lin, n: bytes(self.emu.uc.mem_read(lin, n)))
        self.emu.uc.hook_add(UC_HOOK_CODE, self._irq_hook)
        # BIOS tick 0040:006C: without a timer interrupt, every 16th read of it is one tick
        # later (wait loops of the drivers end; the port lets virtual time pass instead).
        self.bios_reads = 0
        self.emu.uc.hook_add(UC_HOOK_MEM_READ, self._bios_tick_hook, begin=0x46C, end=0x46D)

    def _deliver_irqs(self):
        """Pending interrupts of the emulated PIC at the top level (IF set between calls)."""
        pic = self.hw.pic
        while True:
            vec = pic.pending_vector()
            if vec is None:
                return
            pic.acknowledge(vec)
            self.devlog_add(6, vec, 0, 0)
            self.irq(vec)

    def _bios_tick_hook(self, uc, access, address, size, value, user):
        if address != 0x46C:
            return
        self.bios_reads += 1
        if self.bios_reads % 16 == 0:
            t = struct.unpack("<I", bytes(uc.mem_read(0x46C, 4)))[0]
            uc.mem_write(0x46C, struct.pack("<I", (t + 1) & 0xFFFFFFFF))

    def _irq_hook(self, uc, address, size, user):
        pic = self.hw.pic
        if not (pic.irr[0] or pic.irr[1]):
            return
        flags = uc.reg_read(UC_X86_REG_FLAGS)
        if not flags & 0x200:
            return
        vec = pic.pending_vector()
        if vec is None:
            return
        pic.acknowledge(vec)
        self.devlog_add(6, vec, 0, 0)
        ss, sp = uc.reg_read(UC_X86_REG_SS), (uc.reg_read(UC_X86_REG_SP) - 6) & 0xFFFF
        cs, ip = uc.reg_read(UC_X86_REG_CS), uc.reg_read(UC_X86_REG_IP)
        uc.mem_write(ss * 16 + sp, struct.pack("<HHH", ip, cs, flags & 0xFFFF))
        off, seg = struct.unpack("<HH", self.emu.read(0, vec * 4, 4))
        uc.reg_write(UC_X86_REG_SP, sp)
        uc.reg_write(UC_X86_REG_FLAGS, flags & ~0x300)  # INT clears IF and TF
        uc.reg_write(UC_X86_REG_CS, seg)
        uc.reg_write(UC_X86_REG_IP, off)

    def devlog_add(self, kind, a, b, c):
        self.devlog += struct.pack("<4H", kind, a & 0xFFFF, b & 0xFFFF, c & 0xFFFF)

    def _hw_port(self, uc, port):
        if self.hw is None or not self.hw.owns(port):
            return False
        return not (port in (0x42, 0x43, 0x61) and uc.reg_read(UC_X86_REG_CS) in self.legacy_pit_cs)

    def _in(self, uc, port, size, user):
        if self._hw_port(uc, port):
            v = self.hw.inp(port)
            self.devlog_add(5, port, v, 0)
            return v
        if port == 0x60:
            return self.scancode
        if port in OPL_PORTS or port == 0x61:  # OPL status (wait loops), speaker control
            return 0
        if port == 0x42:  # PIT channel 2 after the MUS measuring loop: PIT_MEASURE ticks
            v = (0x10000 - PIT_MEASURE) & 0xFFFF
            self.pit2_reads += 1
            return v & 0xFF if self.pit2_reads % 2 else v >> 8
        if port == 0x3DA:
            self.retrace ^= 8
            return self.retrace
        if port == 0x3C9:
            v = self.dac[self.dac_r % 768]
            self.dac_r = (self.dac_r + 1) % 768
            return v
        raise RuntimeError("IN %04Xh" % port)

    def _out(self, uc, port, size, value, user):
        if self._hw_port(uc, port):
            self.devlog_add(4, port, value & 0xFF, 0)
            return self.hw.out(port, value & 0xFF)
        if port == 0x3C8:
            self.dac_w = (value & 0xFF) * 3
        elif port == 0x3C7:
            self.dac_r = (value & 0xFF) * 3
        elif port == 0x3C9:
            self.dac[self.dac_w % 768] = value & 0x3F
            self.dac_w = (self.dac_w + 1) % 768
        elif port == 0x20 and value == 0x20:  # EOI
            pass
        elif port in OPL_PORTS:
            self.opl_index[port] = value & 0xFF
        elif port - 1 in OPL_PORTS:
            self.devlog_add(1, port - 1, self.opl_index.get(port - 1, 0), value & 0xFF)
        elif port in (0x61, 0x42, 0x43):  # PIT channel 2 / speaker gate (MUS measuring loop)
            pass
        else:
            raise RuntimeError("OUT %04Xh, %02X" % (port, value))

    def _fatal_hook(self, uc, address, size, user):
        ss, sp = uc.reg_read(UC_X86_REG_SS), uc.reg_read(UC_X86_REG_SP)
        self.fatal = struct.unpack("<H", bytes(uc.mem_read(ss * 16 + sp + 4, 2)))[0]
        uc.emu_stop()

    def check(self, addr, args, label="", mask=0xFFFF):
        r = self.check_seq([(addr, args, mask)], label)
        return (r[0], r[1][0], r[2][0]) if r and r[1] else False

    def check_seq(self, calls, label=""):
        before = self.emu.snapshot(MEM)
        dac_before = bytes(self.dac)
        src = os.path.join(self.tmp, "in.bin")
        dst = os.path.join(self.tmp, "out.bin")
        open(src, "wb").write(before + bytes(self.dac))
        self.dos.reset()
        self.devlog = bytearray()
        if self.hw is not None:  # fresh hardware per call sequence (the probe starts anew too)
            from pchw import PcHw
            self.hw = PcHw(lambda lin, n: bytes(self.emu.uc.mem_read(lin, n)))
            self.bios_reads = 0
        r_orig = []
        cmd = [PROBE, self.prog.probe, src, dst]
        masks = [c[2] if len(c) > 2 else 0xFFFF for c in calls]
        # shared modules are named by their XP01 address (2975, 29C8); other programs translate
        calls = [(self.prog.addr(c[0]),) + tuple(c[1:]) if c[0][0] in "0123456789" else c for c in calls]
        for i, c in enumerate(calls):
            addr, args = c[0], c[1]
            seg, off = (int(x, 16) for x in addr.split(":")) if addr[0] in "0123456789" else (0, 0)
            self.fatal = None
            if addr == "POKE:0000":  # test helper: word write (args: runtime seg, off, value)
                self.emu.write(args[0], args[1], struct.pack("<H", args[2] & 0xFFFF))
                ax, dx = 0, 0
            elif addr == "MOUSE:0000":  # mickeys x, y (added), buttons
                p, mx, my, _ = struct.unpack("<HhhH", self.emu.read(SCRATCH, MOUSE_HW, 8))
                mx = (mx + _s16(args[0]) + 0x8000) % 0x10000 - 0x8000
                my = (my + _s16(args[1]) + 0x8000) % 0x10000 - 0x8000
                self.emu.write(SCRATCH, MOUSE_HW, struct.pack("<HhhH", p, mx, my, args[2] & 0xFFFF))
                ax, dx = 0, 0
            elif addr == "SERVICE:0000":  # PSM service chain 2975:0006, args AX BX CX DX ES DI
                from unicorn.x86_const import UC_X86_REG_DI
                regs = dict(zip((UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX,
                                 UC_X86_REG_ES, UC_X86_REG_DI), [a & 0xFFFF for a in args]))
                ax, _ = self.emu.call_far(self.emu.seg(self.prog.psm), 0x0006, [], regs=regs)
                dx = self.emu.uc.reg_read(UC_X86_REG_CX)  # result: CX:AX
            elif addr == "HWTIME:0000":  # device time += ticks (lo, hi); IRQs at the block ends
                sb = self.hw.sb
                target = sb.now + (args[0] | args[1] << 16)
                while sb.next_event() <= target:
                    sb.run_until(sb.next_event())
                    self._deliver_irqs()
                sb.run_until(target)
                ax, dx = 0, 0
            elif addr == "MUSTICK:0000":  # MUS timer routine (CS = module segment from stub 021C)
                mseg = struct.unpack("<H", self.emu.read(self.emu.seg(self.prog.psm), 0x021F, 2))[0]
                ax, dx = self.emu.call_far(mseg, 0x0A71, [])
            elif addr == "KEY:0000":  # keyboard IRQ: scancode, BIOS word
                self.scancode = args[0] & 0xFF
                self.emu.write(SCRATCH, KEY_WORD, struct.pack("<H", args[1] & 0xFFFF))
                self.irq(9)
                ax, dx = 0, 0
            else:
                ax, dx = self.emu.call_far(self.emu.seg(seg), off, args, near=addr in NEAR,
                                           max_insns=self.max_insns)
                if self.fatal is None and not self._returned(self.emu.seg(seg), addr in NEAR):
                    # instruction limit reached (endless or extremely long loop in the original):
                    # the step is skipped, memory back to the state before it
                    cs, ip = self.emu.uc.reg_read(UC_X86_REG_CS), self.emu.uc.reg_read(UC_X86_REG_IP)
                    print("%s %s: Original kehrt nicht zurück (Befehlsgrenze, steht bei %04X:%04X = Ghidra %04X:%04X)"
                          % (addr, label, cs, ip, cs - 0x0824 + 0x1000, ip))
                    self.emu.uc.mem_write(0, before)
                    self.dac[:] = dac_before
                    self.unfinished += 1
                    return False, [], []
            cmd += ([] if i == 0 else ["--"]) + [addr] + [str(a & 0xFFFF) for a in args]
            if self.fatal is not None:
                print("%s %s: Original endet mit fatal_exit DS:%04X" % (addr, label, self.fatal))
                r_orig.append(-1)
                masks[i] = FATAL_MASK
                break
            r_orig.append((dx << 16) | ax)
        after = self.emu.snapshot(MEM) + bytes(self.dac) + bytes(self.devlog)
        env = dict(os.environ, BIFI_DATA=DATA)
        out = subprocess.run(cmd, capture_output=True, text=True, errors="replace", env=env)
        self.cases += 1
        if out.returncode != 0:
            self.failures += 1
            print("%s %s: Probe-Fehler (rc %d) %s" % (calls[0][0], label, out.returncode, out.stderr.strip()))
            if os.environ.get("XP01DIFF_KEEP"):
                import shutil
                shutil.copy(src, os.environ["XP01DIFF_KEEP"])
                open(os.environ["XP01DIFF_KEEP"] + ".cmd", "w").write(" ".join(cmd))
            return False
        mine = open(dst, "rb").read()
        if "fatal" in out.stdout:
            print("%s %s: Port endet mit fatal_exit: %s" % (calls[0][0], label, out.stderr.strip()))
        r_port = [int(x, 16) if x != "fatal" else -1 for x in out.stdout.split()]
        r_port += [-1] * (len(r_orig) - len(r_port))
        r_port = r_port[:len(r_orig)]
        masks = [m if r_orig[i] != -1 else FATAL_MASK for i, m in enumerate(masks[:len(r_orig)])]
        diff = []
        skip = self.prog.skip + list(self.skip_extra)
        for a in range(0, MEM, 4096):
            if any(lo <= a and a + 4096 <= hi for lo, hi in skip):
                continue
            if after[a:a + 4096] != mine[a:a + 4096]:
                diff += [i for i in range(a, a + 4096)
                         if after[i] != mine[i] and not any(lo <= i < hi for lo, hi in skip)]
        mine_dac = mine[MEM:MEM + 768].ljust(768, b"\0")
        log_bad = False
        if after[MEM + 768:] != mine[MEM + 768:]:
            a, m = after[MEM + 768:], mine[MEM + 768:]
            i = next((k for k in range(0, min(len(a), len(m)), 8) if a[k:k + 8] != m[k:k + 8]), min(len(a), len(m)))
            print("%s %s: Gerätelog weicht ab ab Eintrag %d (Original %d, Port %d Einträge): %s / %s" % (
                calls[0][0], label, i // 8, len(a) // 8, len(m) // 8,
                struct.unpack("<4H", a[i:i + 8]) if i < len(a) else "-",
                struct.unpack("<4H", m[i:i + 8]) if i < len(m) else "-"))
            log_bad = True
        if after[MEM:MEM + 768] != mine_dac:
            bad = [i for i in range(768) if after[MEM + i] != mine_dac[i]]
            print("%s %s: DAC weicht ab ab Eintrag %d" % (calls[0][0], label, bad[0] // 3))
            diff.append(MEM + bad[0])
        bad_ret = [i for i in range(len(r_orig))
                   if (r_orig[i] ^ r_port[i]) & masks[i] or (r_orig[i] == -1) != (r_port[i] == -1)]
        ok = not diff and not bad_ret and not log_bad
        if diff:
            print("%s %s: %d Speicherabweichungen, erste bei %05X (Original %02X, Port %02X)" % (
                calls[0][0], label, len(diff), diff[0], after[diff[0]], mine[diff[0]]))
        for i in bad_ret:
            print("%s %s: Rückgabe Original %08X, Port %08X" % (calls[i][0], label, r_orig[i], r_port[i]))
        if diff and os.environ.get("XP01DIFF_VERBOSE"):  # runs of differing bytes and the calls
            runs = []
            for i in diff:
                if runs and i - runs[-1][1] <= 4:
                    runs[-1][1] = i
                else:
                    runs.append([i, i])
            for lo, hi in runs[:24]:
                print("   %05X..%05X orig %s port %s" % (lo, hi, after[lo:hi + 1][:16].hex(), mine[lo:hi + 1][:16].hex()))
            print("   Aufrufe:", [(c[0], [a & 0xFFFF for a in c[1]]) for c in calls], "Rückgaben", [hex(x) for x in r_orig])
        if not ok:
            self.failures += 1
        return ok, r_orig, r_port

    def _returned(self, seg, near):
        from emu import SENTINEL
        cs, ip = self.emu.uc.reg_read(UC_X86_REG_CS), self.emu.uc.reg_read(UC_X86_REG_IP)
        return (cs, ip) == ((seg, 0xFFFE) if near else SENTINEL)

    def report(self):
        if self.unfinished:
            print("%d Schritte übersprungen (Original kehrt nicht zurück)" % self.unfinished)
        print("%d Fälle, %d Abweichungen" % (self.cases, self.failures))
        return 1 if self.failures else 0
