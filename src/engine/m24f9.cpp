// Bi-Fi 2 source port – XP01 module 24F9: corridors, rooms 18, 19, 30…35
// (docs/modules/rooms/corridor.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 24F9:0003/0035/007A/0095/00A5/00B5/00D0 – actions of room 18
std::uint16_t Xp01::room18_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x0003:
        if (inv_has(3))
            return 0;
        ds.set_ptr(0x2D66, {});
        ds.set16(0x2D6E, 1);
        dlg_say(0x13);
        return 10;
    case 0x0035:
        if (layer_is_open(0x78))
            return 1;
        ds.set_ptr(0x2D66, {});
        sprite_play_seq(room_find_layer_sprite(0x78), 1);
        ds.set16(0x1F3A, 0x78);
        ds.set16(0x2D6C, 2);
        return 0x0C;
    case 0x007A: dlg_say(static_cast<std::int16_t>(rnd_range(0x14, 0x15))); return 10;
    case 0x0095: dlg_say(0x16); return 10;
    case 0x00A5: dlg_say(0x17); return 10;
    case 0x00B5: dlg_say(ds.u8(0x2BBF) == 0 ? 0x18 : 0x19); return 10;
    case 0x00D0:
        dlg_say(static_cast<std::int16_t>(rnd_range(static_cast<std::uint16_t>(-0x25), static_cast<std::uint16_t>(-0x23))));
        return 10;
    default: throw std::logic_error("room18_act: unknown handler");
    }
}

// orig: XP01 24F9:00EB rooms18_main
void Xp01::rooms18_main()
{
    room_enter();
    if (ds.u16(0x200E) == 0x24) { // out of the lift
        room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A) + 0xBB8));
        ds.set16(0x2F0E, 3);
        panel_lock();
    } else {
        ds.set16(0x2F0E, 0);
        const std::uint8_t door = mem.u8(core::ghidra_seg(0x3181), static_cast<std::uint16_t>(ds.u16(0x200C) * 0x44 + 0x0A));
        const auto floor = static_cast<std::uint16_t>(door - 0x64);
        ds.set16(0x2F8C, floor);
        ds.set16(0x2F8E, floor);
        room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A)));
    }
    layer_set_frame(0xA5, static_cast<std::int16_t>(ds.u16(0x2F8C)));
    sprite_play_seq(room_find_layer_sprite(0xA4), ds.u16(0x2F8E));
    room_show();
    ds.set16(0x200A, 0);
    ds.set16(0x200E, ds.u16(0x200C));
    room_main_loop();
}

// orig: XP01 24F9:01B4 rooms18_door_cb – walk callback DS:2D66: the lift door closes
std::uint16_t Xp01::rooms18_door_cb(std::uint16_t arg)
{
    if (arg != 0)
        return 0;
    sprite_play_seq(room_find_layer_sprite(static_cast<std::uint16_t>(ds.u16(0x2F8E) + 0x64)), 0);
    ds.set16(0x2F0E, static_cast<std::uint16_t>(ds.u16(0x2F0E) - 1));
    panel_unlock();
    return 1;
}

// orig: XP01 24F9:01E8 rooms18_ani_event(spr, value) – lift arrival
void Xp01::rooms18_ani_event(FarPtr spr, std::uint16_t value)
{
    const std::uint16_t state = ds.u16(0x2F0E);
    if (state == 2) {
        if (value != 2)
            return;
        const auto door = static_cast<std::uint16_t>(ds.u16(0x2F8C) + 0x64);
        ds.set16(0x2D4A, door);
        walk_start({0x176E, ds.seg()}, door, -1);
        ds.set_ptr(0x2D66, {0x01B4, core::ghidra_seg(0x24F9)});
        ds.set16(0x2D3A, 7);
        ds.set16(0x2D46, static_cast<std::uint16_t>((ds.u16(0x2D46) & 0xFE0F) | 0x80));
        ds.set16(0x2F0E, static_cast<std::uint16_t>(state - 1));
    } else if (state == 3) {
        if (b(spr, 0x13) != 0xA4)
            return;
        const auto target = static_cast<std::int16_t>(ds.u16(0x2F8C));
        const auto shown = static_cast<std::int16_t>(ds.u16(0x2F8E));
        if (target < shown || target > shown) {
            ds.set16(0x2F8E, static_cast<std::uint16_t>(target < shown ? shown - 1 : shown + 1));
            sprite_play_seq(room_find_layer_sprite(0xA4), ds.u16(0x2F8E));
            sfx_play_id(0x16);
        } else {
            ds.set16(0x2F0E, static_cast<std::uint16_t>(state - 1));
            sprite_play_seq(room_find_layer_sprite(static_cast<std::uint16_t>(ds.u16(0x2F8E) + 0x64)), 1);
        }
    }
}

} // namespace bifi::engine
