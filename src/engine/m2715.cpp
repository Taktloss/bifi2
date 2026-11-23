// Bi-Fi 2 source port – XP01 module 2715: the lift, room 36 (docs/modules/rooms/lift.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 2715:0007 room36_act_v13_g9 – press a floor button
std::uint16_t Xp01::room36_act_0007()
{
    const std::uint16_t rs = core::ghidra_seg(0x3181);
    ds.set16(0x200A, ds.u16(0x2D3C));
    ds.set16(0x200C, ds.u16(0x200E));
    for (std::uint16_t si = 0; si < 0x10; ++si) {
        if (mem.u8(rs, static_cast<std::uint16_t>(0x0999 + si)) == ds.u16(0x200A)) {
            ds.set16(0x200C, mem.u8(rs, static_cast<std::uint16_t>(0x09A9 + si)));
            break;
        }
    }
    if (ds.u16(0x200C) == ds.u16(0x200E) ||
        mem.u16(rs, static_cast<std::uint16_t>(ds.u16(0x200C) * 0x44 + 7)) != 2) {
        ds.set16(0x200C, ds.u16(0x200E));
        ds.set16(0x200A, 0);
    }
    sfx_play_id(5);
    return 1;
}

// orig: XP01 19B6:1820 action_mark_skippable
void Xp01::action_mark_skippable() { ds.set16(0x2D46, ds.u16(0x2D46) | 8); }

// orig: XP01 2715:0095 room36_main
void Xp01::room36_main()
{
    auto floor_door = [&](std::uint16_t v) { return static_cast<std::int16_t>(v) >= 0x64 && static_cast<std::int16_t>(v) <= 0x6D; };
    if (floor_door(ds.u16(0x200A)))
        ds.set16(0x2F8E, static_cast<std::uint16_t>(ds.u16(0x200A) - 0x64));
    room_enter();
    room_setup(ds.u16(0x200C), 1);
    action_mark_skippable();
    ds.set16(0x200E, ds.u16(0x200C));
    ds.set16(0x200A, 0);
    layer_set_frame(0x64, 1);
    layer_set_frame(0xA5, static_cast<std::int16_t>(ds.u16(0x2F8E)));
    layer_group_show(0xA3);
    sprite_play_seq(room_find_layer_sprite(0xA4), ds.u16(0x2F8E));
    room_show();
    do {
        input_get_event();
        input_process();
        game_frame();
    } while (ds.u16(0x200A) == 0);
    layer_group_hide(0xA3);
    room_leave();
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    if (floor_door(ds.u16(0x200A)))
        ds.set16(0x2F8C, static_cast<std::uint16_t>(ds.u16(0x200A) - 0x64));
    room_unload();
}

} // namespace bifi::engine
