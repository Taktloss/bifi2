// Bi-Fi 2 source port – XP01 module 2746: the maze, cells 40–90 (docs/modules/rooms.md,
// section "Labyrinth"; docs/modules/rooms/maze.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
// 3446:0B48 + room: distance to the prison (during maze_init), afterwards exit 0–3 towards it
constexpr std::uint16_t kDist = 0x0B48;
// room table 3181:0007 + room·44h; +12h…+15h = target room of exits 0–3
constexpr std::uint16_t kExit = 0x0019;
} // namespace

std::uint8_t Xp01::maze_t(std::uint16_t room) { return mem.u8(core::ghidra_seg(0x3446), static_cast<std::uint16_t>(kDist + room)); }
void Xp01::maze_set_t(std::uint16_t room, std::uint8_t v) { mem.set8(core::ghidra_seg(0x3446), static_cast<std::uint16_t>(kDist + room), v); }
std::uint8_t Xp01::maze_exit(std::uint16_t room, std::uint16_t dir)
{
    return mem.u8(core::ghidra_seg(0x3181), static_cast<std::uint16_t>(room * 0x44 + dir + kExit));
}

// orig: XP01 2746:0006 rooms40_act_v1_o26 – verb 1 on 1Ah in every maze cell
std::uint16_t Xp01::maze_act_look()
{
    dlg_say(3);
    return 10;
}

// orig: XP01 2746:0016 maze_hint – verb 1 on 1Bh: the signpost says where the prison is
std::uint16_t Xp01::maze_hint()
{
    const std::uint16_t room = ds.u16(0x200E);
    const std::uint16_t dir = maze_t(room);
    const std::uint16_t target = mem.u8(core::ghidra_seg(0x3181), static_cast<std::uint16_t>(room * 0x44 + dir + 9));
    if (dir >= 4)
        return 0;
    dlg_say(ds.u8(static_cast<std::uint16_t>(0x18AC + dir)));
    if (target >= 0x6E && target <= 0x71)
        exit_walk_start(target);
    return 10;
}

// orig: XP01 2746:006E maze_enter_prison – verb 1 on 40h
std::uint16_t Xp01::maze_enter_prison()
{
    if (ds.u8(0x2BCF) != 0)
        return 0;
    dlg_say(0);
    panel_unlock();
    ds.set8(0x2BCF, 1);
    if (ds.u8(0x2BCE) < 3)
        ds.set8(0x2BCE, 3);
    ds.set16(0x2D46, ds.u16(0x2D46) & 0xFFFE);
    return 1;
}

// orig: XP01 2746:00A4 maze_relax_exit (near) – neighbour gets dist + 1 if that is shorter
std::uint16_t Xp01::maze_relax_exit(std::uint16_t room, std::uint16_t dir, std::uint16_t dist)
{
    const std::uint16_t n = mem.u8(core::ghidra_seg(0x3181), static_cast<std::uint16_t>(room * 0x44 + dir + kExit));
    if (n < 0x28 || n > 0x5A || static_cast<std::int16_t>(maze_t(n)) <= static_cast<std::int16_t>(dist + 1))
        return 0;
    maze_set_t(n, static_cast<std::uint8_t>(dist + 1));
    return n;
}

// orig: XP01 2746:00F6 maze_flood (near, recursive) – depth-first over exits 0–3
void Xp01::maze_flood(std::uint16_t room)
{
    for (std::uint16_t dir = 0; dir < 4; ++dir) {
        const std::uint16_t n = maze_relax_exit(room, dir, maze_t(room));
        ds.set16(0x2F9A, n);
        if (n != 0)
            maze_flood(n);
    }
}

// orig: XP01 2746:0188 maze_compute_dirs (near) – per cell the first exit one step closer
void Xp01::maze_compute_dirs()
{
    // bp-36h: 34h bytes, only 0…32h are written; byte 33h is stale stack memory (orig.), in
    // the port whatever the scratch area holds (UNVERIFIED value, lands in 3446:0BA3)
    const FarPtr buf{0x0F40, core::kScratchSeg};
    for (int si = 0x32; si >= 0; --si) {
        const int want = maze_t(static_cast<std::uint16_t>(0x28 + si)) - 1;
        std::uint16_t dx = 0;
        for (; dx < 4; ++dx) {
            const std::uint16_t n = maze_exit(static_cast<std::uint16_t>(0x28 + si), dx);
            if (n >= 0x28 && n <= 0x5A && maze_t(n) == want)
                break;
        }
        setb(buf, si, static_cast<std::uint8_t>(dx));
    }
    mem_copy(buf, {static_cast<std::uint16_t>(kDist + 0x28), core::ghidra_seg(0x3446)}, 0x34);
}

// orig: XP01 2746:01FE maze_init (near)
void Xp01::maze_init()
{
    mem_set({static_cast<std::uint16_t>(kDist + 0x28), core::ghidra_seg(0x3446)}, 0xFE, 0x33);
    maze_set_t(0x29, 1); // room 41: prison
    maze_flood(0x29);
    maze_compute_dirs();
}

// orig: XP01 2746:0226 maze_room_handler – main handler of the maze cells
void Xp01::maze_room_main()
{
    room_enter();
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A)));
    if (maze_t(0x28) == 0x58) // static initial value: signposts not computed yet
        maze_init();
    if (ds.u16(0x200C) == 0x4F && ds.u8(0x2BCF) == 0) {
        // first visit of cell 79: walk automatically to the prison door (object 40h, verb 1)
        panel_lock();
        ds.set16(0x2D48, 1);
        ds.set16(0x2D38, 1);
        ds.set16(0x2D3C, 0x40);
        ds.set16(0x2D44, 3);
        ds.set16(0x2D3A, 4);
        ds.set16(0x2D46, static_cast<std::uint16_t>((ds.u16(0x2D46) & 0x1F0) | 0x11));
        ds.set16(0x2D4A, 0x40);
        walk_start({0x176E, ds.seg()}, 0x40, 0);
    }
    room_show();
    ds.set16(0x200E, ds.u16(0x200C));
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 2746:02DE room79_dialog_event(type, a, slot)
void Xp01::room79_dialog_event(std::uint16_t type, std::uint16_t a)
{
    if (type == 4 && a == 0x12)
        inv_add(0x1A);
}

} // namespace bifi::engine
