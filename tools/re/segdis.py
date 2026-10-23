#!/usr/bin/env python3
"""Rekursiver Disassembler für ein einzelnes Codesegment (16 Bit, near-Flüsse).

Für Assembler-Module, deren Code nur über Zeigertabellen/Interruptvektoren erreicht wird
(Ghidra erkennt ihn dann nicht). Einstiege: --entry OFF (mehrfach), --table START:END
(jedes Wort darin ist ein near-Einstieg), --ghidra FUNCTIONS.txt (alle Funktionen des
Segments als Einstiege).

Aufruf:
  tools/re/segdis.py EXE SEG [--entry 02AC ...] [--table 0000:0086 ...] [--ghidra F.txt]
Ausgabe: Listing nach Offset; erkannter Code mit Sprungmarken (L_xxxx), Rest als db.
"""
import argparse
import os
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_16
from capstone.x86 import X86_OP_IMM

sys.path.insert(0, os.path.dirname(__file__))
from mz import MZ  # noqa: E402

ENDS = {"ret", "retf", "iret", "jmp", "ljmp"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("exe")
    ap.add_argument("seg", type=lambda x: int(x, 16))
    ap.add_argument("--entry", action="append", default=[], type=lambda x: int(x, 16))
    ap.add_argument("--table", action="append", default=[])
    ap.add_argument("--ghidra")
    ap.add_argument("--auto", action="store_true",
                    help="Ziele aus 'mov cs:[x], imm' und Sprungtabellen 'jmp cs:[reg+T]' sammeln")
    ap.add_argument("--sweep", action="store_true",
                    help="Bytes direkt nach RET/RETF/IRET/JMP als weitere Einstiege versuchen")
    ap.add_argument("--size", type=lambda x: int(x, 16), default=None,
                    help="Segmentgröße (hex); sonst aus --segments bzw. 64 KB")
    ap.add_argument("--segments", help="Segmentliste (re/symbols/*.segments.txt): Größe = Blockende + 1")
    ap.add_argument("--names", action="append", default=[],
                    help="Namensdatei(en) (re/symbols/*.names.txt) für Aufrufziel-Kommentare")
    ap.add_argument("--name-entries", action="store_true",
                    help="benannte Adressen des Segments aus --names als Einstiege nehmen "
                         "(ohne \"@\"-Labels); erfasst Handler, die nur über Tabellen erreicht werden")
    ap.add_argument("--raw", action="store_true",
                    help="Datei ist ein rohes 16-Bit-Codemodul (kein MZ); seg dann 1000")
    a = ap.parse_args()

    img = open(a.exe, "rb").read() if a.raw else MZ(a.exe).image
    base = (a.seg - 0x1000) * 16
    size = a.size
    if size is None and a.segments:
        for line in open(a.segments, encoding="utf-8"):
            parts = line.split()
            if len(parts) >= 3 and parts[0].startswith("CODE") and int(parts[1].split(":")[0], 16) == a.seg:
                size = int(parts[2].split(":")[1], 16) + 1
    size = size or min(0x10000, len(img) - base)
    code = bytes(img[base:base + size])

    entries = list(a.entry)
    for t in a.table:
        s, e = (int(x, 16) for x in t.split(":"))
        for o in range(s, e, 2):
            entries.append(code[o] | code[o + 1] << 8)
    if a.ghidra:
        for line in open(a.ghidra, encoding="utf-8"):
            if line.startswith("#") or not line.strip():
                continue
            parts = line.split()
            seg, off = (int(x, 16) for x in parts[0].split(":"))
            if parts[2].startswith(("caseD_", "switchD_")):
                continue  # von Ghidra fälschlich angelegte Sprungziel-"Funktionen"
            if seg == a.seg:
                entries.append(off)

    if a.name_entries:
        for nf in a.names:
            for line in open(nf, encoding="utf-8"):
                parts = line.split()
                if (len(parts) > 1 and ":" in parts[0] and not line.startswith("#")
                        and not parts[1].startswith("@")):
                    sg, of = (int(x, 16) for x in parts[0].split(":"))
                    if sg == a.seg:
                        entries.append(of)

    md = Cs(CS_ARCH_X86, CS_MODE_16)
    md.detail = True
    insns = {}
    labels = {e: "E" for e in entries}
    work = [e for e in entries if 0 <= e < size]
    data = set()  # als Tabelle erkannte Bytes (nie als Code dekodieren)
    for t in a.table:
        st, en = (int(x, 16) for x in t.split(":"))
        data.update(range(st, en))

    def auto_targets(ins):
        """Zusätzliche Einstiege aus CS-relativen Zeigern (nur mit --auto)."""
        found = []
        ops = ins.operands
        txt = ins.op_str
        if ins.mnemonic == "mov" and len(ops) == 2 and txt.startswith("word ptr cs:[") \
                and ops[1].type == X86_OP_IMM:
            found.append(ops[1].imm & 0xFFFF)
        if ins.mnemonic in ("jmp", "call") and txt.startswith("word ptr cs:[") and "+" in txt:
            t = ops[0].mem.disp & 0xFFFF
            for k in range(64):
                o = t + 2 * k
                if o + 1 >= size:
                    break
                v = code[o] | code[o + 1] << 8
                if not (0x10 <= v < size) or o in insns:
                    break
                found.append(v)
                data.update((o, o + 1))
        return [f for f in found if 0 <= f < size]

    def run(work):
        """Linear entlang dekodieren (ohne Sprungtabellen, die folgen danach in tables())."""
        while work:
            pc = work.pop()
            while 0 <= pc < size and pc not in insns and pc not in data:
                ins = next(md.disasm(code[pc:pc + 16], pc), None)
                if ins is None:
                    break
                insns[pc] = ins
                mn = ins.mnemonic
                if (mn.startswith("j") or mn in ("call", "loop", "loope", "loopne", "jcxz")) and \
                        ins.operands and ins.operands[0].type == X86_OP_IMM and mn not in ("ljmp", "lcall"):
                    t = ins.operands[0].imm & 0xFFFF
                    labels.setdefault(t, "L")
                    work.append(t)
                if mn in ENDS:
                    break
                pc += ins.size

    done_auto = set()

    def tables():
        """Sprungtabellen/CS-Zeiger erst auswerten, wenn der bekannte Code dekodiert ist –
        sonst wachsen Tabellen mit ungenauer Basis in noch nicht dekodierten Code hinein."""
        while a.auto:
            new = []
            for pc in sorted(insns):
                if pc in done_auto:
                    continue
                done_auto.add(pc)
                for t in auto_targets(insns[pc]):
                    if t not in labels:
                        labels[t] = "E"
                        new.append(t)
            if not new:
                break
            run(new)

    run(work)
    tables()

    while a.sweep:
        new = []
        for pc, ins in list(insns.items()):
            nxt = pc + ins.size
            if ins.mnemonic in ENDS and nxt < size and nxt not in insns:
                # Füllbytes (00/90) überspringen
                while nxt < size and (code[nxt] in (0x00, 0x90) or nxt in data) and nxt not in insns:
                    nxt += 1
                if nxt < size and nxt not in insns and nxt not in labels and nxt not in data:
                    labels[nxt] = "S"
                    new.append(nxt)
        if not new:
            break
        run(new)
        tables()

    names = {}
    for nf in a.names:
        for line in open(nf, encoding="utf-8"):
            if line.startswith("#") or not line.strip():
                continue
            parts = line.split()
            if ":" in parts[0] and len(parts) > 1:
                sg, of = (int(x, 16) for x in parts[0].split(":"))
                names[(sg, of)] = parts[1].lstrip("@")
    if a.ghidra:
        for line in open(a.ghidra, encoding="utf-8"):
            if line.startswith("#") or not line.strip():
                continue
            parts = line.split()
            sg, of = (int(x, 16) for x in parts[0].split(":"))
            names.setdefault((sg, of), parts[2])

    def annotate(ins):
        """Kommentar: Namen von Aufrufzielen, Ghidra-Segment bei Segmentkonstanten."""
        mn, ops = ins.mnemonic, ins.operands
        if mn == "lcall" and len(ops) == 2 and ops[0].type == X86_OP_IMM:
            g = ((ops[0].imm & 0xFFFF) + 0x1000, ops[1].imm & 0xFFFF)
            return "; %04X:%04X %s" % (g[0], g[1], names.get(g, ""))
        if mn == "call" and ops and ops[0].type == X86_OP_IMM:
            g = (a.seg, ops[0].imm & 0xFFFF)
            return "; %s" % names.get(g, "") if g in names else ""
        if mn == "mov" and len(ops) == 2 and ops[1].type == X86_OP_IMM and ins.op_str[:2] in ("ax", "bx", "cx", "dx"):
            v = ops[1].imm & 0xFFFF
            off = ins.address
            # Relokierte Segmentkonstante? (Fixup an Operandenposition)
            if (base + off + ins.size - 2) in relocs:
                return "; Segment %04X" % (v + 0x1000)
        if mn == "push" and ops and ops[0].type == X86_OP_IMM and (base + ins.address + ins.size - 2) in relocs:
            return "; Segment %04X" % ((ops[0].imm & 0xFFFF) + 0x1000)
        return ""

    relocs = set() if a.raw else set(sg * 16 + of for sg, of in MZ(a.exe).relocs)

    out = sys.stdout
    pc = 0
    while pc < size:
        if pc in labels:
            out.write("%s_%04x:\n" % (labels[pc], pc))
        if pc in insns:
            ins = insns[pc]
            note = annotate(ins)
            out.write("%04X:%04X  %-20s %s %s%s\n" % (a.seg, pc, ins.bytes.hex(), ins.mnemonic, ins.op_str,
                                                     ("    " + note) if note else ""))
            pc += ins.size
        else:
            start = pc
            buf = []
            while pc < size and pc not in insns and (pc == start or pc not in labels) and len(buf) < 16:
                buf.append(code[pc])
                pc += 1
            out.write("%04X:%04X  db %s\n" % (a.seg, start, " ".join("%02x" % b for b in buf)))


if __name__ == "__main__":
    main()
