// Bi-Fi 2 source port – XP01 module 2624: room 25 "VIP-Lounge" (docs/modules/rooms/room25.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 2624:0007…013C – action handlers of room 25 (table 3446:08C0)
std::uint16_t Xp01::room25_act(std::uint16_t addr)
{
    const FarPtr hero{0x176E, ds.seg()};
    const bool done = ds.u8(0x2BC9) != 0;
    switch (addr) {
    case 0x0007: // open 79h
        if (done)
            return 0;
        walk_stop(hero, 2);
        dlg_say_next({0x2BCA, ds.seg()}, {0, 1, 2, 3, 0xFFFF});
        ds.set_ptr(0x2D66, {});
        return 10;
    case 0x004C: // talk to 79h
        if (done)
            return 0;
        dlg_say(static_cast<std::int16_t>(rnd_range(7, 0x0A)));
        return 10;
    case 0x0072: // use 4 with 79h
        if (!done) {
            dlg_say(4);
            ds.set8(0x2BC9, 1);
        } else {
            dlg_say(5);
        }
        return 10;
    case 0x0098: // use -4 with 79h
        if (!done)
            dlg_say_next({0x2BD8, ds.seg()}, {0x0B, 0x0C, 0x0D, 0x0E, 0xFFFF});
        else
            dlg_say(5);
        return 10;
    case 0x00C7: // use -5 with 79h
        if (!done) {
            dlg_say(static_cast<std::int16_t>(rnd_range(0x0F, 0x11)));
        } else {
            walk_stop(hero, 0);
            dlg_say(5);
        }
        return 10;
    case 0x00FB: // use Dh with 79h
        dlg_say(!done ? static_cast<std::int16_t>(rnd_range(0x12, 0x14)) : 5);
        return 10;
    case 0x0121: // talk to 9Eh
        dlg_say(static_cast<std::int16_t>(rnd_range(0x15, 0x18)));
        return 10;
    case 0x013C: // use Dh/-4/-5 with anything: global trees 22h–24h
        dlg_say(static_cast<std::int16_t>(rnd_range(static_cast<std::uint16_t>(-0x25),
                                                     static_cast<std::uint16_t>(-0x23))));
        return 10;
    default:
        throw std::logic_error("room25_act: unknown handler");
    }
}

// orig: XP01 2624:0157 room25_main
void Xp01::room25_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    ds.set16(0x2F62, 0);
    if (ds.u8(0x2BC9) == 0 && ds.u8(0x2BD7) == 0) {
        verb_set_target(0x79, -1, 6);
        ds.set8(0x2BD7, 1);
        ds.set8(0x2BA8, 1);
        layer_group_hide(0x1C);
    } else if (ds.u8(0x2BC9) == 1 && !inv_has(0x1C)) {
        sprite_play_seq(layer_group_show(0x1C), 0);
    } else {
        layer_group_hide(0x1C);
    }
    sprite_play_seq(room_find_layer_sprite(0x40), 0);
    ds.set_ptr(0x2F68, room_find_layer_sprite(0x9E));
    sprite_play_seq(ds.ptr(0x2F68), 0);
    if (ds.u16(0x1F3A) == 0x79)
        ds.set16(0x1F3A, 0);
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2F62) != 0 && ds.u16(0x1CF6) > 0x3C) {
            if (ds.u16(0x2F62) == 0x1F) {
                sfx_play_id(0x0E);
                sfx_play_id(0x14);
            } else if (ds.u16(0x2F62) == 0x20) {
                sfx_play_id(0x0A);
            }
            ds.set16(0x2F62, 0);
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 2624:0281 room25_ani_event(spr, value)
void Xp01::room25_ani_event(std::uint16_t value)
{
    switch (value) {
    case 0xFFFF:
        sfx_play_id(0x2C);
        sfx_play_id(0x2C);
        sfx_play_id(0x0A);
        sprite_play_seq(layer_group_show(0x1C), 1);
        break;
    case 0xFFFE:
        sfx_play_id(0x0E);
        sfx_play_id(0x0E);
        sfx_play_id(0x0A);
        walk_stop({0x176E, ds.seg()}, 2);
        break;
    case 0xFFFD:
        sprite_play_seq(ds.ptr(0x2F68), 0);
        sprite_play_seq(room_find_layer_sprite(0x40), 1);
        sfx_play_id(0x2C);
        sfx_play_id(0x2C);
        layer_group_hide(0xF1);
        break;
    default:
        break;
    }
}

// orig: XP01 2624:032D room25_dialog_event(type, a, slot)
void Xp01::room25_dialog_event(std::uint16_t type, std::uint16_t a)
{
    const std::uint16_t mode = ds.u16(0x2F60);
    switch (type) {
    case 0:
        if (a & 2) {
            ds.set16(0x2F60, 2);
            ds.set16(0x2F5E, 0xFFFF);
            ds.set16(0x2F5C, 0xFFFF);
        } else if (a & 4) {
            ds.set16(0x2F60, 1);
            ds.set16(0x2F5E, 0xFFFF);
        } else {
            ds.set16(0x2F60, 0);
        }
        break;
    case 5:
    case 6:
        if (mode == 1)
            sprite_play_seq(ds.ptr(0x2F68), 0);
        break;
    case 7:
        switch (a) { // values 2624:0543
        case 0x0A:
            ds.set_ptr(0x2F64, layer_group_show(0xF1));
            walk_start({0x176E, ds.seg()}, 0xFA0, 1);
            ds.set16(0x2F5C, 3);
            sprite_play_seq(room_find_layer_sprite(0x79), 1);
            ds.set16(0x2F60, 3);
            break;
        case 0x0B: ds.set16(0x2F5C, 2); break;
        case 0x0C:
            ds.set16(0x2F60, 4);
            sprite_play_seq(ds.ptr(0x2F64), 4);
            sprite_play_seq(ds.ptr(0x2F68), 2);
            break;
        case 0x0D:
            ds.set16(0x2F60, 5);
            sfx_play_id(0x2D);
            sprite_play_seq(ds.ptr(0x2F64), 5);
            break;
        case 0x1E:
            sfx_play_id(0x2A);
            sfx_play_id(0x2A);
            break;
        case 0x1F:
            sfx_play_id(0x0E);
            sfx_play_id(0x0E);
            sfx_play_id(0x14);
            sfx_play_id(0x14);
            ds.set16(0x1CF6, 0);
            ds.set16(0x2F62, a);
            break;
        case 0x20:
            sfx_play_id(0x0E);
            sfx_play_id(0x0E);
            ds.set16(0x1CF6, 0x1E);
            ds.set16(0x2F62, a);
            break;
        default:
            break;
        }
        break;
    case 8:
        if (mode == 1)
            ds.set16(0x2F5C, a == 2 ? 1 : 0);
        else if (mode == 3)
            ds.set16(0x2F5C, a == 1 ? 1 : 0);
        break;
    case 9:
        if ((mode == 1 || mode == 3) && ds.u16(0x2F5C) != ds.u16(0x2F5E)) {
            ds.set16(0x2F5E, ds.u16(0x2F5C));
            sprite_play_seq(ds.ptr(mode == 1 ? 0x2F68 : 0x2F64), ds.u16(0x2F5C));
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
