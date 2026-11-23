// Bi-Fi 2 source port – XP01 module 25EB: room 24 (docs/modules/rooms/room24.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 25EB:000F/0064/008A – action handlers of room 24 (table 3446:0870)
std::uint16_t Xp01::room24_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x000F: // talk to / use 9Ah
        if (ds.u8(0x2BA6) == 2) {
            panel_lock();
            dlg_say(1);
            ds.set8(0x2BC7, 1);
            sprite_play_seq(ds.ptr(0x2F54), 1);
        } else if (ds.u8(0x2BA6) < 2) {
            dlg_say(static_cast<std::int16_t>(rnd_range(7, 0x0A)));
        } else {
            dlg_say(static_cast<std::int16_t>(rnd_range(0x0B, 0x0E)));
        }
        return 10;
    case 0x0064: // look at 9Bh
        if (ds.u8(0x2BC8) == 0) {
            dlg_say(3);
            ds.set8(0x2BC8, 1);
        } else {
            dlg_say(4);
        }
        return 10;
    case 0x008A: // look at 9Dh
        if (ds.u8(0x2B9E) == 0) {
            dlg_say(5);
            inv_add(0x28);
            ds.set8(0x2B9E, 1);
        } else {
            dlg_say(6);
        }
        return 10;
    default:
        throw std::logic_error("room24_act: unknown handler");
    }
}

// orig: XP01 25EB:00B8 room24_main
void Xp01::room24_main()
{
    const FarPtr hero{0x176E, ds.seg()};
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    ds.set16(0x2F48, 0);
    ds.set_ptr(0x2F54, room_find_layer_sprite(0xF2));
    if (ds.u8(0x2BA6) == 2 && ds.u8(0x2BC6) == 0) {
        panel_lock();
        ds.set_ptr(0x2F58, layer_group_show(0xF0));
        ds.set_ptr(0x2F50, room_find_object(0xF0));
        verb_set_target(0xFA0, 3, 0);
        ds.set8(0x2BC6, 1);
        ds.set8(0x2BBF, 0);
    } else {
        layer_group_hide(0xF0);
        if (ds.u8(0x2BC7) == 2) {
            panel_lock();
            dlg_say(2);
            sprite_play_seq(ds.ptr(0x2F54), 1);
            walk_stop(hero, 2);
        }
    }
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2F48) != 0) {
            const std::uint16_t node = w(ds.ptr(0x2F50), 0x28);
            if (node == 0xBB9) {
                sprite_play_seq(room_find_layer_sprite(0x6E), 1);
                walk_start(ds.ptr(0x2F50), 0xBBA, 1);
                walk_stop(hero, 1);
            } else if (node == 0xBBA) {
                sprite_play_seq(room_find_layer_sprite(0x6E), 2);
                panel_unlock();
                ds.set16(0x2F48, 0);
            }
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 25EB:0226 room24_ani_event(spr, value)
void Xp01::room24_ani_event(std::uint16_t value)
{
    if (value == 100) {
        sfx_play_id(0x0E);
        sfx_play_id(0x0E);
    }
}

// orig: XP01 25EB:0243 room24_dialog_event(type, a, slot)
void Xp01::room24_dialog_event(std::uint16_t type, std::uint16_t a)
{
    switch (type) {
    case 0:
        ds.set16(0x2F4E, a & 2);
        ds.set16(0x2F4C, 0xFFFF);
        break;
    case 4:
        if (a == 0x1F) {
            ds.set16(0x200C, 0x17);
            ds.set16(0x200A, 0xFA0);
        } else if (a == 0x21) {
            inv_add(0x25);
        }
        break;
    case 5:
    case 6:
        if (ds.u8(0x2BC7) == 2) {
            ds.set8(0x2BC7, 3);
            panel_unlock();
        }
        sprite_play_seq(ds.ptr(0x2F54), 0);
        break;
    case 7:
        if (a == 0x0A) {
            ds.set16(0x2F4A, 1);
        } else if (a == 0x0B) {
            ds.set16(0x2F4E, 0);
            ds.set16(0x2F48, 1);
            layer_group_hide(0xF0);
            actor_place_on_graph(ds.ptr(0x2F50), 1, 0xBB8, 1);
            walk_start(ds.ptr(0x2F50), 0xBB9, 1);
            speaker_set_object2(1, 0, ds.ptr(0x2F50));
            walk_stop({0x176E, ds.seg()}, 0);
            panel_lock();
        }
        break;
    case 8:
        if (a == 0xFFFF || a == 0)
            ds.set16(0x2F4A, 0);
        else if (a == 1)
            ds.set16(0x2F4A, 2);
        break;
    case 9:
        if (ds.u16(0x2F4E) != 0 && ds.u16(0x2F4A) != ds.u16(0x2F4C)) {
            ds.set16(0x2F4C, ds.u16(0x2F4A));
            sprite_play_seq(ds.ptr(0x2F58), ds.u16(0x2F4A));
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
