#!/usr/bin/env python3
"""Differenztest XP01 21B0 (Raum 7, docs/modules/rooms/room07.md): Aktionen, Dialogereignisse
über 186C, ANI-Ereignisse 64h/66h; Rahmen roomtest.py. Aufruf: test_room07_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x07, "21B0", ["000F", "0043", "007D", "00FA", "012A", "0152", "0172", "0192", "01A2",
                       "01BD", "01CD", "01DD", "01ED", "0208"],
        ptrs=[(0x2DBA, "object", 0xF2), (0x2DC2, "show", 0xF3), (0x2DC6, "show", 0x98),
              (0x2DCA, "show", 0x94), (0x2DBE, "show", 0xF1)],
        bytevars={0x2BA6: [0, 3, 4, 5, 6]},
        words={0x2DD2: list(range(0, 15)), 0x2DB4: [0, 1, 3], 0x2DB6: [0xFFFF, 0, 4, 5],
               0x2DB8: [0xFFFF, 0, 4], 0x2DCE: [0, 0x10, 0x1F], 0x2D3C: [0x2C, 0x14]},
        items=[0x14, 0x1A, 0x1B, 0x29, 0x2A, 0x2C, 0x2D, 0x2E, 0x17, 0x18],
        dlg_values=[0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x1E, 0x1F, 0, 1, 2, 3, 4, 5],
        ani_values=[0x64, 0x66, 0x65, 1])


if __name__ == "__main__":
    main()
