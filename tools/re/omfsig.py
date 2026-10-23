#!/usr/bin/env python3
"""Identify library code in a DOS executable using OMF .OBJ/.LIB files.

Every module of the given libraries is turned into a byte pattern of its code
segment(s); bytes covered by FIXUPP records are wildcards. Patterns are then
searched in the (unrelocated) load image. A module matches only at a unique
position, and its public symbols are reported at image-relative SEG:OFF
addresses (segment = paragraph of the match, as in Ghidra with base 0).

usage: omfsig.py EXE LIB_OR_OBJ [LIB_OR_OBJ ...] [--min N] [--ghidra-base SEG]

Output lines:  SEG:OFF  name  (module, pattern length, fixed bytes)
"""
import argparse
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from mz import MZ  # noqa: E402


def read_index(data, pos):
    b = data[pos]
    if b & 0x80:
        return ((b & 0x7F) << 8) | data[pos + 1], pos + 2
    return b, pos + 1


def parse_modules(blob):
    """Yield lists of (type, payload) records, one list per module."""
    pos = 0
    page = 16
    mod = []
    while pos + 3 <= len(blob):
        rtype = blob[pos]
        rlen = struct.unpack_from("<H", blob, pos + 1)[0]
        payload = blob[pos + 3:pos + 3 + rlen - 1]
        if rtype == 0xF0:  # library header
            page = rlen + 3
            pos += page
            continue
        if rtype == 0xF1:  # library end / dictionary
            break
        mod.append((rtype, payload))
        pos += 3 + rlen
        if rtype in (0x8A, 0x8B):  # MODEND
            yield mod
            mod = []
            if page > 16 or blob[0] == 0xF0:
                pos = (pos + page - 1) // page * page
    if mod:
        yield mod


class Module:
    def __init__(self, records):
        self.name = "?"
        lnames = [None]
        self.segs = [None]  # (name, class, length)
        self.data = {}  # seg index -> bytearray
        self.mask = {}  # seg index -> bytearray (1 = fixed)
        self.publics = []  # (seg index, offset, name)
        last = None  # (seg, offset) of last LEDATA
        for rtype, p in records:
            if rtype == 0x80:
                self.name = p[1:1 + p[0]].decode("latin1")
            elif rtype == 0x96:
                i = 0
                while i < len(p):
                    n = p[i]
                    lnames.append(p[i + 1:i + 1 + n].decode("latin1"))
                    i += 1 + n
            elif rtype in (0x98, 0x99):
                attr = p[0]
                i = 1
                if (attr >> 5) == 0:
                    i += 3
                if rtype == 0x98:
                    length = struct.unpack_from("<H", p, i)[0]
                    i += 2
                else:
                    length = struct.unpack_from("<I", p, i)[0]
                    i += 4
                if attr & 2:
                    length = 0x10000
                nidx, i = read_index(p, i)
                cidx, i = read_index(p, i)
                self.segs.append((lnames[nidx], lnames[cidx], length))
                si = len(self.segs) - 1
                self.data[si] = bytearray(length)
                self.mask[si] = bytearray(length)
            elif rtype in (0x90, 0x91):
                i = 0
                grp, i = read_index(p, i)
                seg, i = read_index(p, i)
                if seg == 0:
                    i += 2
                while i < len(p):
                    n = p[i]
                    name = p[i + 1:i + 1 + n].decode("latin1")
                    i += 1 + n
                    if rtype == 0x90:
                        off = struct.unpack_from("<H", p, i)[0]
                        i += 2
                    else:
                        off = struct.unpack_from("<I", p, i)[0]
                        i += 4
                    _, i = read_index(p, i)
                    self.publics.append((seg, off, name))
            elif rtype in (0xA0, 0xA1):
                seg, i = read_index(p, 0)
                if rtype == 0xA0:
                    off = struct.unpack_from("<H", p, i)[0]
                    i += 2
                else:
                    off = struct.unpack_from("<I", p, i)[0]
                    i += 4
                chunk = p[i:]
                self.data[seg][off:off + len(chunk)] = chunk
                self.mask[seg][off:off + len(chunk)] = b"\x01" * len(chunk)
                last = (seg, off)
            elif rtype in (0xA2, 0xA3):
                last = None  # iterated data: not used for code here
            elif rtype in (0x9C, 0x9D) and last is not None:
                i = 0
                while i < len(p):
                    b = p[i]
                    if b & 0x80:  # FIXUP subrecord
                        locat = (b << 8) | p[i + 1]
                        i += 2
                        loc = (locat >> 10) & 0x0F
                        dofs = locat & 0x3FF
                        fixdat = p[i]
                        i += 1
                        # frame datum only for explicit frame methods 0..2
                        if not (fixdat & 0x80) and ((fixdat >> 4) & 7) < 3:
                            _, i = read_index(p, i)
                        if not (fixdat & 0x08):
                            _, i = read_index(p, i)  # target datum
                        if not (fixdat & 0x04):
                            i += 2 if rtype == 0x9C else 4
                        size = {0: 1, 1: 2, 2: 2, 3: 4, 4: 1, 5: 2, 9: 4, 11: 6, 13: 4}.get(loc, 2)
                        seg, off = last
                        a = off + dofs
                        self.mask[seg][a:a + size] = b"\x00" * size
                    else:  # THREAD subrecord
                        # target threads always carry an index, frame threads
                        # only for methods 0..2
                        method = (b >> 2) & 7
                        i += 1
                        if not (b & 0x40) or method < 3:
                            _, i = read_index(p, i)

    def code_segments(self):
        for si in range(1, len(self.segs)):
            name, cls, length = self.segs[si]
            if cls.upper().endswith("CODE") and length:
                yield si


def build_regex(data, mask):
    parts = []
    for b, m in zip(data, mask):
        parts.append(re.escape(bytes([b])) if m else b".")
    return re.compile(b"".join(parts), re.DOTALL)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("exe")
    ap.add_argument("libs", nargs="+")
    ap.add_argument("--min", type=int, default=12, help="minimum fixed bytes per pattern")
    ap.add_argument("--ghidra-base", type=lambda s: int(s, 16), default=0)
    ap.add_argument("--prefix", type=int, default=0,
                    help="also match each public symbol on its first N bytes "
                         "(for library versions that differ slightly)")
    a = ap.parse_args()
    img = bytes(MZ(a.exe).image)
    results = []
    for lib in a.libs:
        blob = open(lib, "rb").read()
        for recs in parse_modules(blob):
            m = Module(recs)
            for si in m.code_segments():
                data, mask = m.data[si], m.mask[si]
                pubs = sorted((off, n) for (s, off, n) in m.publics if s == si) or [(0, m.name)]
                fixed = sum(mask)
                hits = []
                if fixed >= a.min:
                    hits = [h.start() for h in build_regex(data, mask).finditer(img)]
                if len(hits) == 1:
                    for off, name in pubs:
                        results.append((hits[0] + off, name, os.path.basename(lib), m.name,
                                        len(data), fixed, "module"))
                    continue
                if not a.prefix:
                    continue
                ends = [o for o, _ in pubs[1:]] + [len(data)]
                for (off, name), end in zip(pubs, ends):
                    end = min(end, off + a.prefix)
                    fx = sum(mask[off:end])
                    if fx < a.min:
                        continue
                    ph = [h.start() for h in build_regex(data[off:end], mask[off:end]).finditer(img)]
                    if len(ph) == 1:
                        results.append((ph[0], name, os.path.basename(lib), m.name,
                                        end - off, fx, "prefix"))
    seen = set()
    for lin, name, lib, mod, ln, fx, how in sorted(results):
        if (lin, name) in seen:
            continue
        seen.add((lin, name))
        seg = lin >> 4
        print("lin %05X  %04X:%04X  %-22s %s:%s len=%d fixed=%d %s" % (
            lin, seg + a.ghidra_base, lin & 0xF, name, lib, mod, ln, fx, how))


if __name__ == "__main__":
    main()
