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

} // namespace bifi::engine
