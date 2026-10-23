#!/usr/bin/env python3
"""Adressbereich aus einem segdis-Listing ausgeben.
Aufruf: tools/re/lst.py PROG SEG START END   (hex, END exklusiv)"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
prog, seg, start, end = sys.argv[1], sys.argv[2].upper(), int(sys.argv[3], 16), int(sys.argv[4], 16)
cur = None
for line in open(os.path.join(ROOT, "re/private/asm/%s/%s.sd.asm" % (prog, seg))):
    m = re.match(r"^[0-9A-F]{4}:([0-9A-F]{4})", line)
    if m:
        cur = int(m.group(1), 16)
    elif re.match(r"^[ELS]_([0-9a-f]{4}):", line):
        cur = int(line[2:6], 16)
    if cur is not None and start <= cur < end:
        sys.stdout.write(line[:110].rstrip() + "\n")
