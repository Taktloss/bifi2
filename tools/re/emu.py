#!/usr/bin/env python3
"""Einzelne Originalfunktionen in Unicorn ausführen (Differenztests für den Port).

Das entpackte Programm wird mit angewendeten Relokationen bei Segment 1000h geladen, damit
Ghidra-Adressen (Basis 1000) den Laufzeitadressen entsprechen. Aufrufkonvention: Turbo C
cdecl far (Argumente als Wörter auf den Stack, Rücksprung über RETF zu einer Sentinel-Adresse).
Interrupts lösen einen Fehler aus (die getesteten Routinen dürfen keine DOS/BIOS-Dienste nutzen),
außer ein Handler wird übergeben.

Beispiel:
    emu = Emu("re/private/unpacked/xp01.unp.exe", dgroup=0x350A)
    buf = emu.alloc(4096)          # Segment eines freien Blocks
    emu.write(buf, 0, b"...")
    ax, dx = emu.call_far(0x2E84, 0x0000, [0, buf, lo, hi, ...])
"""
import os
import struct
import sys

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16, UC_HOOK_INTR, UcError
from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX,
                               UC_X86_REG_SI, UC_X86_REG_DI, UC_X86_REG_BP, UC_X86_REG_SP,
                               UC_X86_REG_CS, UC_X86_REG_DS, UC_X86_REG_ES, UC_X86_REG_SS,
                               UC_X86_REG_IP, UC_X86_REG_FLAGS)

sys.path.insert(0, os.path.dirname(__file__))
from mz import MZ  # noqa: E402

LOAD_SEG = 0x1000
STACK_SEG = 0x9000
STACK_TOP = 0xEFF0  # linear 9EFF0
# RETF target with a HLT. Must lie outside the program image (0F00:0000 = linear F000h was
# inside XP01 15DC:1000 and overwrote a code byte); D000:0FF0 is in the port's scratch segment,
# which the comparison skips.
SENTINEL = (0xD000, 0x0FF0)


class Emu:
    def __init__(self, exe, dgroup, int_handler=None, load_seg=LOAD_SEG):
        """load_seg: Ladesegment (Standard 1000h = Ghidra-Adressen; 0824h = wie DOSBox/Port).
        dgroup und alle Segmentangaben beziehen sich dann auf dieses Ladesegment."""
        self.load_seg = load_seg
        self.mz = MZ(exe)
        self.uc = Uc(UC_ARCH_X86, UC_MODE_16)
        self.uc.mem_map(0, 0x110000)
        img = bytearray(self.mz.image)
        for seg, off in self.mz.relocs:
            lin = seg * 16 + off
            v = struct.unpack_from("<H", img, lin)[0]
            struct.pack_into("<H", img, lin, (v + load_seg) & 0xFFFF)
        self.uc.mem_write(load_seg * 16, bytes(img))
        self.uc.mem_write(SENTINEL[0] * 16 + SENTINEL[1], b"\xF4")  # hlt
        self.dgroup = dgroup
        self.next_free = ((load_seg * 16 + len(img) + 0x10000) >> 4) + 0x100  # Platz für BSS
        self.int_handler = int_handler
        self.uc.hook_add(UC_HOOK_INTR, self._intr)

    def _intr(self, uc, intno, user):
        if self.int_handler and self.int_handler(self, intno):
            return
        ip = uc.reg_read(UC_X86_REG_IP)
        cs = uc.reg_read(UC_X86_REG_CS)
        raise RuntimeError("Interrupt %02Xh bei %04X:%04X" % (intno, cs, ip))

    def alloc(self, size):
        seg = self.next_free
        self.next_free += (size + 15) // 16 + 1
        if self.next_free >= STACK_SEG:
            raise MemoryError("Emulationsspeicher erschöpft")
        return seg

    def seg(self, ghidra_seg):
        """Ghidra-Segment (Basis 1000h) -> Segment bei diesem Ladesegment."""
        return ghidra_seg - LOAD_SEG + self.load_seg

    def snapshot(self, size=0x110000):
        """Ganzer Speicher (für den Abgleich mit dem Port)."""
        return bytes(self.uc.mem_read(0, size))

    def restore(self, data):
        self.uc.mem_write(0, bytes(data))
        # Host writes do not invalidate translated code: self-modifying code of the original
        # (e.g. XP01 307D:077C patches 0756) would otherwise run in its old translation.
        self.uc.ctl_flush_tb()

    def write(self, seg, off, data):
        self.uc.mem_write(seg * 16 + off, bytes(data))

    def read(self, seg, off, n):
        return bytes(self.uc.mem_read(seg * 16 + off, n))

    def call_far(self, seg, off, args, regs=None, max_insns=200_000_000, near=False):
        """near=True: near function (ret); the return address is seg:FFFEh, where the
        emulation stops (code never runs there)."""
        uc = self.uc
        sp = STACK_TOP
        words = [w & 0xFFFF for w in args]
        stack = b"".join(struct.pack("<H", w) for w in words)
        sp -= len(stack)
        uc.mem_write(STACK_SEG * 16 + sp, stack)
        if near:
            sp -= 2
            uc.mem_write(STACK_SEG * 16 + sp, struct.pack("<H", 0xFFFE))
        else:
            sp -= 4
            uc.mem_write(STACK_SEG * 16 + sp, struct.pack("<HH", SENTINEL[1], SENTINEL[0]))
        for r, v in ((UC_X86_REG_SS, STACK_SEG), (UC_X86_REG_SP, sp), (UC_X86_REG_DS, self.dgroup),
                     (UC_X86_REG_ES, self.dgroup), (UC_X86_REG_CS, seg), (UC_X86_REG_IP, off),
                     (UC_X86_REG_FLAGS, 0x0202), (UC_X86_REG_BP, 0), (UC_X86_REG_SI, 0),
                     (UC_X86_REG_DI, 0)):
            uc.reg_write(r, v)
        for r, v in (regs or {}).items():
            uc.reg_write(r, v)
        stop = seg * 16 + 0xFFFE if near else SENTINEL[0] * 16 + SENTINEL[1]
        try:
            uc.emu_start(seg * 16 + off, stop, count=max_insns)
        except UcError as e:
            cs, ip = uc.reg_read(UC_X86_REG_CS), uc.reg_read(UC_X86_REG_IP)
            raise RuntimeError("Unicorn-Fehler %s bei %04X:%04X" % (e, cs, ip))
        return uc.reg_read(UC_X86_REG_AX), uc.reg_read(UC_X86_REG_DX)
