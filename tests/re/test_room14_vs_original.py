#!/usr/bin/env python3
"""Differenztest XP01 2407 (Raum 14, docs/modules/rooms/room14.md): Aktionen, Rückruf 0067,
Dialogereignisse über 186C (inkl. übergangenem Slot 2EC0), ANI-Ereignisse 100–103 über 1A75;
Rahmen roomtest.py. Aufruf: test_room14_vs_original.py [SEED] [ANZAHL]"""
from roomtest import run


def main():
    run(0x0E, "2407", ["000F", "002D", "005B", "0067", "00AE", "00D7"],
        ptrs=[(0x2EDE, "show", 0x15), (0x2EDA, "show", 0xF0), (0x2ED6, "show", 0x1E),
              (0x2ED2, "sprite", 0x90), (0x2ECE, "sprite", 0x8F)],
        bytevars={0x2BB5: [0, 1, 2, 3, 4, 5], 0x2BD9: [0, 1]},
        words={0x2EC0: [0xFFFF, 0, 1], 0x2EC2: [0xFFFF, 0, 1, 2], 0x2EC4: [0xFFFF, 0, 1, 3],
               0x2EC6: [0, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E], 0x2EC8: [0xFFFF, 0, 1, 4], 0x2ECA: [0xFFFF, 0, 3, 4],
               0x2ECC: [0, 0x0E, 0x0F, 0x10]},
        items=[0x1E, 0x1F, 0x15],
        dlg_values=[0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x28, 0x29, 0x50, 1, 2],
        ani_values=[100, 101, 102, 103, 1])


if __name__ == "__main__":
    main()
