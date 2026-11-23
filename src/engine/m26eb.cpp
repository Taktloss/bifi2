// Bi-Fi 2 source port – XP01 module 26EB: room 29 "08-15" (docs/modules/rooms/room29.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 26EB:000D/0028/003D – action handlers of room 29 (table 3446:0AE0)
std::uint16_t Xp01::room29_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x000D: // look at / use A2h
        dlg_say(ds.u8(0x2BDA) == 0 ? 4 : 5);
        return 10;
    case 0x0028: // use 26h with A2h
        ds.set8(0x2BDA, 1);
        dlg_say(6);
        return 10;
    case 0x003D: // use 26h with anything: global trees 22h–24h
        dlg_say(static_cast<std::int16_t>(rnd_range(static_cast<std::uint16_t>(-0x25),
                                                     static_cast<std::uint16_t>(-0x23))));
        return 10;
    default:
        throw std::logic_error("room29_act: unknown handler");
    }
}

// orig: XP01 26EB:0058 room29_main
void Xp01::room29_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    ds.set_ptr(0x2F80, layer_group_show(0xF2));
    ds.set_ptr(0x2F84, layer_group_show(0xF1));
    ds.set_ptr(0x2F88, layer_group_show(0xF0));
    dlg_say_slot1_random(0, 1, 1);
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (static_cast<std::int16_t>(ds.u16(0x2F7E)) > 0 && ds.u16(0x1796) == ds.u16(0x2F7E)) {
            dlg_slot_resume(0);
            ds.set16(0x2F7E, 0);
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 26EB:010B room29_ani_event(spr, value)
void Xp01::room29_ani_event(std::uint16_t value)
{
    if (value == 100) {
        if (static_cast<std::int16_t>(ds.u16(0x2F7E)) < -1)
            dlg_slot_resume(0);
        ds.set16(0x2F7E, 0);
    } else if (value == 101) {
        ds.set16(0x2D4A, 0xFA0);
        walk_start({0x176E, ds.seg()}, 0xFA0, 0);
    }
}

// orig: XP01 26EB:014B room29_dialog_event(type, a, slot)
void Xp01::room29_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot)
{
    switch (type) {
    case 0:
        if (slot != 0)
            ds.set16(0x2F7C, 0xFFFF);
        break;
    case 4:
        if (a == 0x27)
            inv_add(0x0E);
        break;
    case 7:
        switch (a) { // table 26EB:028D
        case 0x0A:
            ds.set16(0x2F7E, 0xFFFF);
            sprite_play_seq(layer_set_frame(0xA2, -1), 0);
            sfx_play_id(0x1C);
            break;
        case 0x0B:
            if (static_cast<std::int16_t>(ds.u16(0x2F7E)) < 0) {
                dlg_slot_pause(0);
                ds.set16(0x2F7E, 0xFFFE);
            } else {
                ds.set16(0x2F7E, 0);
            }
            sfx_play_id(0x2B);
            sfx_play_id(0x2B);
            inv_remove(0x26);
            break;
        case 0x0C:
            sprite_play_seq(room_find_layer_sprite(0xA2), 1);
            sfx_play_id(0x2C);
            break;
        case 0x0D:
            sprite_play_seq(room_find_layer_sprite(0xA2), 2);
            sfx_play_id(0x1C);
            ds.set16(0x2F7E, 0xFA0);
            dlg_slot_pause(0);
            break;
        default:
            break;
        }
        break;
    case 8:
        if (slot != 0 && a != ds.u16(0x2F7C)) {
            for (int i = 2; i >= 0; --i) // loop "di = 3; while (di--)": groups F0h, F1h, F2h
                sprite_play_seq(ds.ptr(static_cast<std::uint16_t>(0x2F80 + 4 * i)), i + 1 == a ? 1 : 0);
            ds.set16(0x2F7C, a);
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
