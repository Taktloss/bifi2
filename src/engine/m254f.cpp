// Bi-Fi 2 source port – XP01 module 254F: room 21 "SFX" (docs/modules/rooms/room21.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 254F:0005/0059 – action handlers of room 21 (table 3446:0730)
std::uint16_t Xp01::room21_act(std::uint16_t addr)
{
    const FarPtr hero{0x176E, ds.seg()};
    const FarPtr cnt{0x2BC2, ds.seg()};
    switch (addr) {
    case 0x0005: // arrival
        if (inv_has(8)) {
            verb_set_target(0x97, 3, 4);
            ds.set8(0x2BC3, 1);
            nod_unblock(hero, 0x3E8);
        } else {
            dlg_say_next_obj(0x97, 3, cnt, {0, 1, 2, 3, 0xFFFF});
        }
        return 10;
    case 0x0059: // talk to 97h
        if (inv_has(8)) {
            if (ds.u8(0x2BC3) == 0) {
                dlg_say(5);
                ds.set8(0x2BC3, 1);
                nod_unblock(hero, 0x3E8);
            } else {
                dlg_say(static_cast<std::int16_t>(rnd_range(6, 9)));
            }
        } else {
            dlg_say_next(cnt, {0x0A, 0x0B, 0x0C, 0x0D, 0xFFFF});
        }
        return 10;
    default:
        throw std::logic_error("room21_act: unknown handler");
    }
}

// orig: XP01 254F:00BD room21_main
void Xp01::room21_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    if (ds.u8(0x2BC3) == 0)
        nod_block({0x176E, ds.seg()}, 0x3E8);
    const FarPtr s = room_find_layer_sprite(0x97);
    ds.set_ptr(0x2F1C, s);
    sprite_play_seq(s, 0);
    room_show();
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 254F:0146 room21_dialog_event(type, a, slot)
void Xp01::room21_dialog_event(std::uint16_t type, std::uint16_t a)
{
    switch (type) {
    case 0:
        ds.set16(0x2F1A, a & 2);
        break;
    case 4:
        if (a == 0x18)
            exit_walk_start(0x70);
        break;
    case 5:
    case 6:
        if (ds.u16(0x2F1A) != 0)
            sprite_play_seq(ds.ptr(0x2F1C), 0);
        ds.set16(0x2F1A, 0);
        break;
    case 9:
        if (ds.u16(0x2F1A) != 0)
            sprite_play_seq(ds.ptr(0x2F1C), static_cast<std::uint16_t>(a + 1));
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
