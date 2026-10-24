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
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX,  # noqa: E402
                               UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_FLAGS)

PROBE = os.path.join(ROOT, "build/bifi_probe")
GAME = os.path.join(ROOT, "re/private/run/c")
DATA = os.path.join(ROOT, "Bi-Fi 2 - Action in Hollywood")
MEM = 0x110000
SKIP = [(0x90000, 0xA0000), (0xF000, 0xF010)]


class Dos:
    """INT 21h wie core/dos.cpp (gleiche Semantik, Dateien aus dem installierten Spiel)."""

    def __init__(self):
        self.reset()

    def reset(self):
        self.files = {}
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
        if intno != 0x21:
            return False
        uc = emu.uc
        rd = uc.reg_read
        ax, bx, cx, dx = rd(UC_X86_REG_AX), rd(UC_X86_REG_BX), rd(UC_X86_REG_CX), rd(UC_X86_REG_DX)
        ds = rd(UC_X86_REG_DS)
        ah, al = ax >> 8, ax & 0xFF
        flags = rd(UC_X86_REG_FLAGS) & ~1
        out = {}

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
            elif ah == 0x3D and not os.path.isfile(path):
                fail(2)
            else:
                data = bytearray(open(path, "rb").read()) if ah == 0x3D else bytearray()
                self.files[free[0]] = [path, data, 0]
                out[UC_X86_REG_AX] = free[0]
        elif ah == 0x3E:
            if bx not in self.files:
                fail(6)
            else:
                del self.files[bx]
        elif ah == 0x3F:
            if bx not in self.files:
                fail(6)
            else:
                f = self.files[bx]
                chunk = bytes(f[1][f[2]:f[2] + cx])
                emu.uc.mem_write(ds * 16 + dx, chunk)
                f[2] += len(chunk)
                out[UC_X86_REG_AX] = len(chunk)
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
            if not os.path.isfile(path):
                fail(18)
            else:
                seg, off = self.dta
                ent = bytearray(43)
                ent[0x15] = 0x20
                struct.pack_into("<I", ent, 0x1A, os.path.getsize(path))
                name = os.path.basename(path).upper().encode()[:12]
                ent[0x1E:0x1E + len(name)] = name
                emu.uc.mem_write(seg * 16 + off, bytes(ent))
                out[UC_X86_REG_AX] = 0
        elif ah == 0x59:
            out[UC_X86_REG_AX], out[UC_X86_REG_BX], out[UC_X86_REG_CX] = self.err, 0, 0
        else:
            fail(1)
        for r, v in out.items():
            uc.reg_write(r, v & 0xFFFF)
        uc.reg_write(UC_X86_REG_FLAGS, flags)
        return True


class Xp01Diff:
    def __init__(self):
        self.dos = Dos()
        self.emu = Emu(os.path.join(ROOT, "re/private/unpacked/xp01.unp.exe"),
                       dgroup=0x350A - 0x1000 + 0x0824, load_seg=0x0824, int_handler=self.dos)
        self.tmp = tempfile.mkdtemp()
        self.failures = 0
        self.cases = 0

    def check(self, addr, args, label="", mask=0xFFFF):
        r = self.check_seq([(addr, args, mask)], label)
        return (r[0], r[1][0], r[2][0]) if r else False

    def check_seq(self, calls, label=""):
        before = self.emu.snapshot(MEM)
        src = os.path.join(self.tmp, "in.bin")
        dst = os.path.join(self.tmp, "out.bin")
        open(src, "wb").write(before)
        self.dos.reset()
        r_orig = []
        cmd = [PROBE, "call", src, dst]
        masks = [c[2] if len(c) > 2 else 0xFFFF for c in calls]
        for i, c in enumerate(calls):
            addr, args = c[0], c[1]
            seg, off = (int(x, 16) for x in addr.split(":"))
            ax, dx = self.emu.call_far(self.emu.seg(seg), off, args)
            r_orig.append((dx << 16) | ax)
            cmd += ([] if i == 0 else ["--"]) + [addr] + [str(a & 0xFFFF) for a in args]
        after = self.emu.snapshot(MEM)
        env = dict(os.environ, BIFI_DATA=DATA)
        out = subprocess.run(cmd, capture_output=True, text=True, env=env)
        self.cases += 1
        if out.returncode != 0:
            self.failures += 1
            print("%s %s: Probe-Fehler %s" % (calls[0][0], label, out.stderr.strip()))
            return False
        mine = open(dst, "rb").read()
        r_port = [int(x, 16) for x in out.stdout.split()]
        diff = []
        for a in range(0, MEM, 4096):
            if any(lo <= a < hi for lo, hi in SKIP):
                continue
            if after[a:a + 4096] != mine[a:a + 4096]:
                diff += [i for i in range(a, a + 4096) if after[i] != mine[i]]
        bad_ret = [i for i in range(len(calls)) if (r_orig[i] ^ r_port[i]) & masks[i]]
        ok = not diff and not bad_ret
        if diff:
            print("%s %s: %d Speicherabweichungen, erste bei %05X (Original %02X, Port %02X)" % (
                calls[0][0], label, len(diff), diff[0], after[diff[0]], mine[diff[0]]))
        for i in bad_ret:
            print("%s %s: Rückgabe Original %08X, Port %08X" % (calls[i][0], label, r_orig[i], r_port[i]))
        if not ok:
            self.failures += 1
        return ok, r_orig, r_port

    def report(self):
        print("%d Fälle, %d Abweichungen" % (self.cases, self.failures))
        return 1 if self.failures else 0
