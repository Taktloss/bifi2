// Bi-Fi 2 source port – XP01 modules 209A and 20A7: rooms 2 and 3, short transition scenes
// (docs/modules/rooms/room02.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 209A:0001 room02_main
void Xp01::room02_main()
{
    room_enter();
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A)));
    sprite_play_seq(layer_set_frame(0xF0, -1), ds.u16(0x200E) == 0x1A ? 1 : 0);
    if (ds.u8(0x2BCE) < 2)
        ds.set8(0x2BCE, 2);
    panel_lock();
    cursor_disable();
    room_show();
    ds.set16(0x200E, ds.u16(0x200C));
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 209A:0097 room02_ani_event(spr, value) – jump table 209A:00D2
void Xp01::room02_ani_event(std::uint16_t value)
{
    switch (value) {
    case 0x64:
        ds.set16(0x200C, 0x1A);
        ds.set16(0x200A, 0x7A);
        break;
    case 0x65:
        ds.set16(0x200C, 3);
        ds.set16(0x200A, 0x7F);
        break;
    case 0x66:
    case 0x67:
        sfx_play_id(0x2E);
        break;
    default:
        break;
    }
}

// orig: XP01 20A7:000A room03_main
void Xp01::room03_main()
{
    const FarPtr hero{0x176E, ds.seg()};
    room_enter();
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A)));
    const std::uint16_t from2 = ds.u16(0x200E) == 2 ? 1 : 0; // si
    const FarPtr door = layer_set_frame(0xF0, -1);
    auto hide_hero = [&] {
        ds.set8(0x1770, static_cast<std::uint8_t>(ds.u8(0x1770) | 2));
        sprite_mark_dirty(hero);
        sprite_play_seq(door, from2);
    };
    if (from2) {
        hide_hero();
    } else {
        ds.set16(0x2D4A, 0x7F);
        walk_start(hero, 0x7F, 0);
    }
    panel_lock();
    cursor_disable();
    room_show();
    ds.set16(0x200E, ds.u16(0x200C));
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (!from2 && ds.u16(0x1796) == ds.u16(0x2D4A)) {
            ds.set16(0x2D4A, 0);
            hide_hero();
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 20A7:0106 room03_ani_event(spr, value) – jump table 20A7:0156
void Xp01::room03_ani_event(std::uint16_t value)
{
    switch (value) {
    case 0x64:
        ds.set16(0x200C, 2);
        ds.set16(0x200A, 0x7F);
        break;
    case 0x65:
        layer_group_hide(0xF0);
        ds.set8(0x1770, static_cast<std::uint8_t>(ds.u8(0x1770) & 0xFD));
        sprite_mark_dirty({0x176E, ds.seg()});
        exit_walk_start(0x71);
        break;
    case 0x66:
    case 0x67:
        sfx_play_id(0x2E);
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
