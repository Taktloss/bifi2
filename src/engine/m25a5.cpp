// Bi-Fi 2 source port – XP01 module 25A5: room 23 "Kantine" (docs/modules/rooms/room23.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 25A5:0006/0055 – action handlers of room 23 (table 3446:0840)
std::uint16_t Xp01::room23_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x0006: // talk to 98h
        switch (ds.u8(0x2BA6)) {
        case 0:
            ds.set8(0x2BA6, 1);
            dlg_say(0);
            break;
        case 1:
            if (ds.u8(0x2BBE) >= 2) {
                ds.set8(0x2BA6, 2);
                dlg_say(5);
            } else {
                dlg_say(static_cast<std::int16_t>(rnd_range(1, 4)));
            }
            break;
        case 2:
            dlg_say(static_cast<std::int16_t>(rnd_range(6, 9)));
            break;
        default:
            break;
        }
        return 10;
    case 0x0055: // talk to F0h
        if (ds.u8(0x2BA1) == 0 && !inv_has(0x10) && !inv_has(0x22))
            dlg_say(0x0A);
        else
            dlg_say(static_cast<std::int16_t>(rnd_range(0x11, 0x12)));
        return 10;
    default:
        throw std::logic_error("room23_act: unknown handler");
    }
}

// orig: XP01 25A5:0093 room23_main
void Xp01::room23_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    ds.set16(0x2F24, 0);
    const FarPtr f0 = room_find_layer_sprite(0xF0);
    ds.set_ptr(0x2F44, f0);
    sprite_play_seq(f0, 0);
    ds.set_ptr(0x2F38, room_find_object(0x98));
    if (ds.u8(0x2BA6) >= 3) {
        layer_group_hide(0x98);
        ds.set_ptr(0x2F40, {0, 0});
    } else {
        const FarPtr g = layer_group_show(0x98);
        ds.set_ptr(0x2F40, g);
        sprite_play_seq(g, 0);
        if (ds.u8(0x2BC7) == 1) {
            panel_lock();
            actor_remove_from_graph({0x176E, ds.seg()});
            dlg_say(0x17);
            ds.set8(0x2BC7, 2);
            ds.set8(0x2BA6, 3);
        }
    }
    if (static_cast<std::int16_t>(rnd_range(0, 2)) > 0)
        layer_group_show(0xF1);
    else
        layer_group_hide(0xF1);
    if (static_cast<std::int16_t>(rnd_range(0, 3)) > 2)
        sprite_play_seq(layer_group_show(0xF2), 0);
    else
        layer_group_hide(0xF2);
    ds.set_ptr(0x2F3C, room_find_layer_sprite(0x9A));
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2F24) != 0) {
            const std::uint16_t node = w(ds.ptr(0x2F38), 0x28);
            if (node == 0xBB9) {
                sprite_play_seq(room_find_layer_sprite(0x6F), 1);
                walk_start(ds.ptr(0x2F38), 0xBBA, 1);
            } else if (node == 0xBBA) {
                ds.set16(0x200C, 0x18);
                ds.set16(0x200A, 0x9A);
            }
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 25A5:0254 room23_dialog_event(type, a, slot)
void Xp01::room23_dialog_event(std::uint16_t type, std::uint16_t a)
{
    auto seq = [&](std::uint16_t var, std::uint16_t s) { sprite_play_seq(ds.ptr(var), s); };
    switch (type) {
    case 0:
        ds.set16(0x2F36, a & 2);
        ds.set16(0x2F34, a & 4);
        ds.set16(0x2F32, a & 8);
        ds.set16(0x2F30, 0xFFFF);
        ds.set16(0x2F2E, 0xFFFF);
        ds.set16(0x2F2C, 0xFFFF);
        break;
    case 4:
        if (a == 0x1A)
            inv_add(0x21);
        else if (a == 0x1B)
            inv_add(0x10);
        else if (a == 0x1C)
            inv_add(0x22);
        break;
    case 5:
    case 6:
        if (ds.u16(0x2F36) != 0 && (ds.u16(0x2F40) != 0 || ds.u16(0x2F42) != 0))
            seq(0x2F40, 0);
        if (ds.u16(0x2F34) != 0)
            seq(0x2F44, 0);
        if (ds.u16(0x2F32) != 0)
            seq(0x2F3C, 0);
        break;
    case 7:
        if (a == 0x0A) {
            ds.set16(0x2F26, 4);
        } else if (a == 0x0B) {
            ds.set16(0x2F26, 5);
        } else if (a == 0x0C) {
            ds.set16(0x2F36, 0);
            ds.set16(0x2F24, 1);
            panel_lock();
            layer_group_hide(0x98);
            speaker_set_object2(1, 0, ds.ptr(0x2F38));
            actor_place_on_graph(ds.ptr(0x2F38), 1, 0xBB8, 1);
            walk_start(ds.ptr(0x2F38), 0xBB9, 1);
        }
        break;
    case 8:
        ds.set16(0x2F2A, 0);
        ds.set16(0x2F28, 1);
        ds.set16(0x2F26, 1);
        switch (a) { // table 25A5:0451, index a + 1
        case 0xFFFF:
            ds.set16(0x2F26, 0);
            ds.set16(0x2F28, 0);
            break;
        case 1: ds.set16(0x2F26, 3); break;
        case 2: ds.set16(0x2F28, 2); break;
        case 3:
            ds.set16(0x2F26, 2);
            ds.set16(0x2F2A, 1);
            break;
        default: break;
        }
        break;
    case 9:
        if (ds.u16(0x2F36) != 0 && ds.u16(0x2F26) != ds.u16(0x2F2E)) {
            ds.set16(0x2F2E, ds.u16(0x2F26));
            seq(0x2F40, ds.u16(0x2F26));
        }
        if (ds.u16(0x2F34) != 0 && ds.u16(0x2F28) != ds.u16(0x2F2C)) {
            ds.set16(0x2F2C, ds.u16(0x2F28));
            seq(0x2F44, ds.u16(0x2F28));
        }
        if (ds.u16(0x2F32) != 0 && ds.u16(0x2F2A) != ds.u16(0x2F30)) {
            ds.set16(0x2F30, ds.u16(0x2F2A));
            seq(0x2F3C, ds.u16(0x2F2A));
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
