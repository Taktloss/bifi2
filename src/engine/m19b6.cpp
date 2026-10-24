// Bi-Fi 2 source port – XP01 module 19B6: room entry/exit, the game frame and verb logic.
// Doc: docs/modules/frameloop.md, docs/modules/verbs.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 19B6:0004 room_enter – player sprites (slot 1, kept if loaded), room DS:200C,
// DS:1ED8 = room has dialogs (DS:2D10), DS:1ED6 = 1, ANIS binding with the saved state
// DS:2018 + 20h·room.
void Xp01::room_enter()
{
    player_load(1, -2);
    room_load();
    ds.set16(0x1ED8, ds.ptr(0x2D10).null() ? 0 : 1);
    ds.set16(0x1ED6, 1);
    ani_room_bind({static_cast<std::uint16_t>((ds.u16(0x200C) << 5) + 0x2018), ds.seg()});
}

} // namespace bifi::engine
