// Bi-Fi 2 source port – XP01 module 1E40 (assembler): action tables (docs/modules/actions.md).
// State in the module's code segment: CS:0000 far global table, CS:0004 far room table,
// CS:0008 / CS:000A default entry (offset + 1, 0 = none) of each.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
constexpr std::uint16_t kEntry = 0x0E;
} // namespace

FarPtr Xp01::actions_state() const
{
    return {0, core::ghidra_seg(0x1E40)};
}

// orig: XP01 1E40:005A actions_link (near, DS:SI = table) – clears all link words (+0, also
// the terminator's), then links every entry to the next later one with the same object (+6);
// returns 1 + offset of the first entry with object 0FFFFh (default), 0 if there is none.
std::uint16_t Xp01::actions_link(FarPtr table)
{
    const std::uint16_t seg = table.seg, first = table.off;
    auto at = [&](std::uint16_t off) { return FarPtr{off, seg}; };
    std::uint16_t cx = 0xFFFF;
    std::uint16_t si = first;
    setw(at(si), 0, 0);
    if (w(at(si), 4) == 0)
        return static_cast<std::uint16_t>(cx + 1);
    do {
        si = static_cast<std::uint16_t>(si + kEntry);
        setw(at(si), 0, 0);
    } while (w(at(si), 4) != 0);
    for (;;) {
        si = static_cast<std::uint16_t>(si - kEntry);
        const std::uint16_t dx = si;
        const std::uint16_t obj = w(at(si), 6);
        if (obj == 0xFFFF)
            cx = si;
        if (si == first)
            break;
        do {
            si = static_cast<std::uint16_t>(si - kEntry);
            if (w(at(si), 6) == obj) {
                setw(at(si), 0, dx);
                break;
            }
        } while (si != first);
        si = dx;
    }
    return static_cast<std::uint16_t>(cx + 1);
}

// orig: XP01 1E40:000C actions_set_global(table)
void Xp01::actions_set_global(FarPtr table)
{
    FarPtr st = actions_state();
    setptr(st, 0, table);
    setw(st, 8, table.null() ? 0 : actions_link(table));
}

// orig: XP01 1E40:0031 actions_set_room(table)
void Xp01::actions_set_room(FarPtr table)
{
    FarPtr st = actions_state();
    setptr(st, 4, table);
    setw(st, 0x0A, table.null() ? 0 : actions_link(table));
}


// orig: XP01 1E40:0141 actions_match (near; ES:SI table position, BX object, CX verb, DX
// events). Linear search for the first entry with object 1 == BX, then along the links (+0)
// of entries with the same object. An entry fits if mask (+4) & DX, and – without event bit 1
// – its verb (+2) is CX or 0, and – with bits 30h and without 2000h – its object 2 (+8) is
// DS:2D40, ~DS:2D42, 0 or −1. Fitting with bits 3000h (query) or without handler: handled with
// AX = 0. Otherwise the handler (+0Ah) is called with DX; a result of 0 continues the search.
// Returns true (CF) when handled; ax = result.
bool Xp01::actions_match(std::uint16_t seg, std::uint16_t si, std::uint16_t bx, std::uint16_t cx, std::uint16_t dx,
                         std::uint16_t& ax)
{
    auto e = [&](std::uint16_t off) { return FarPtr{off, seg}; };
    for (;;) { // 0141
        ax = w(e(si), 4);
        if (ax == 0)
            return false;
        if (bx == w(e(si), 6))
            break;
        si = static_cast<std::uint16_t>(si + kEntry);
    }
    for (;;) { // 0154
        bool fits = false;
        if (ax & dx) {
            if (dx & 1) {
                fits = true;
            } else if (cx == w(e(si), 2) || w(e(si), 2) == 0) {
                if (!(dx & 0x30) || (dx & 0x2000)) {
                    fits = true;
                } else {
                    const std::uint16_t o2 = w(e(si), 8);
                    fits = o2 == ds.u16(0x2D40) || static_cast<std::uint16_t>(~o2) == ds.u16(0x2D42) || o2 == 0 ||
                           o2 == 0xFFFF;
                }
            }
        }
        if (fits) { // 019E
            if (dx & 0x3000) {
                ax = 0;
                return true;
            }
            const FarPtr h = ptr(e(si), 0x0A);
            if (!(h.off | h.seg)) {
                ax = 0;
                return true;
            }
            ax = static_cast<std::uint16_t>(far_call(h, {dx}));
            if (ax != 0)
                return true;
        }
        si = w(e(si), 0); // 0192
        ax = w(e(si), 4);
        if (si == 0)
            return false;
    }
}

// orig: XP01 1E40:009C actions_dispatch(events) – room table (object DS:2D3C, group ~DS:2D3E,
// 0), global table (object, group), then the default entries of the room and the global table.
// A handler result of FFFFh starts the search again (verb reloaded). Not found: −1.
std::int16_t Xp01::actions_dispatch(std::uint16_t events)
{
    const FarPtr st = actions_state();
    const std::uint16_t dx = events;
    for (;;) {
        const std::uint16_t cx = ds.u16(0x2D38);
        std::uint16_t ax = 0;
        bool found = false;
        const FarPtr room = ptr(st, 4);
        if (room.off | room.seg) {
            found = actions_match(room.seg, room.off, ds.u16(0x2D3C), cx, dx, ax);
            if (!found) {
                const std::uint16_t g = ds.u16(0x2D3E);
                if (g != 0)
                    found = actions_match(room.seg, w(st, 4), static_cast<std::uint16_t>(~g), cx, dx, ax);
            }
            if (!found)
                found = actions_match(room.seg, w(st, 4), 0, cx, dx, ax);
        }
        const FarPtr glob = ptr(st, 0);
        if (!found && (glob.off | glob.seg)) {
            found = actions_match(glob.seg, glob.off, ds.u16(0x2D3C), cx, dx, ax);
            if (!found) {
                const std::uint16_t g = ds.u16(0x2D3E);
                if (g != 0)
                    found = actions_match(glob.seg, w(st, 0), static_cast<std::uint16_t>(~g), cx, dx, ax);
            }
        }
        if (!found) { // 0104: room default (segment CS:0006, also when the room table is null)
            const std::uint16_t d = w(st, 0x0A);
            if (d != 0)
                found = actions_match(w(st, 6), static_cast<std::uint16_t>(d - 1), 0xFFFF, cx, dx, ax);
        }
        if (!found) { // 011B: global default
            const std::uint16_t d = w(st, 8);
            if (d == 0)
                return -1;
            found = actions_match(w(st, 2), static_cast<std::uint16_t>(d - 1), 0xFFFF, cx, dx, ax);
            if (!found)
                return -1;
        }
        if (ax != 0xFFFF) // 0132
            return static_cast<std::int16_t>(ax);
    }
}

} // namespace bifi::engine
