// Bi-Fi 2 source port – XP01 module 26A0: room 27 "Öliens" (docs/modules/rooms/room27.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 26A0:000C…00C9 – action handlers of room 27 (table 3446:0A00)
std::uint16_t Xp01::room27_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x000C: // talk to A1h
        dlg_say(static_cast<std::int16_t>(rnd_range(5, 8)));
        return 10;
    case 0x0027: // talk to F2h
        dlg_say(static_cast<std::int16_t>(rnd_range(0x0A, 0x0C)));
        return 10;
    case 0x0042: // press F0h
        if (layer_is_open(0x7B)) {
            sprite_play_seq(room_find_layer_sprite(0x7B), 2);
        } else if (ds.u8(0x2BD3) == 0) {
            ds.set8(0x2BD3, 1);
            dlg_say(0x12);
        } else {
            sprite_play_seq(room_find_layer_sprite(0x7B), 1);
        }
        return 10;
    case 0x0084: // use F0h (query): becomes "press"
        ds.set16(0x2D38, 0x0D);
        return 5;
    case 0x0092: // open 7Bh
        if (layer_is_open(0x7B))
            return 0;
        dlg_say(ds.u8(0x2BD3) == 1 ? 0x13 : -2);
        ds.set_ptr(0x2D66, {});
        return 10;
    case 0x00C9: // close 7Bh
        if (!layer_is_open(0x7B))
            return 0;
        dlg_say(0x13);
        return 10;
    default:
        throw std::logic_error("room27_act: unknown handler");
    }
}

// orig: XP01 26A0:00E9 room27_main
void Xp01::room27_main()
{
    const FarPtr hero{0x176E, ds.seg()};
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    if (ds.u16(0x200A) != 0x7B)
        layer_set_frame(0x7B, 1);
    if (ds.u16(0x1F3A) == 0x7B)
        ds.set16(0x1F3A, 0);
    switch (ds.u8(0x2BCC)) { // table 26A0:0254
    case 0:
        ds.set8(0x2BB8, 1);
        ds.set8(0x2BCC, 1);
        layer_group_hide(0xF1);
        layer_group_hide(0xF2);
        ds.set_ptr(0x2F78, layer_group_show(0xA1));
        verb_set_target(0xA1, 3, 0);
        break;
    case 1:
        ds.set_ptr(0x2F78, layer_group_show(0xA1));
        dlg_say_slot1(static_cast<std::int16_t>(rnd_range(1, 4)), 0);
        break;
    case 2:
        ds.set8(0x2BCC, 3);
        layer_group_hide(0xA1);
        layer_group_show(0xF1);
        ds.set_ptr(0x2F78, layer_group_show(0xF2));
        speaker_set_object(1, 0, ds.ptr(0x2F78));
        nod_block(hero, 0x3E8);
        nod_block(hero, 0x3E9);
        verb_set_target(0xF2, 3, 9);
        break;
    case 3:
        ds.set8(0x2BCC, 4);
        layer_group_hide(0xF2);
        ds.set_ptr(0x2F78, {});
        break;
    default:
        break;
    }
    room_show();
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 26A0:025C room27_ani_event(spr, value)
void Xp01::room27_ani_event(std::uint16_t value)
{
    if (value == 100)
        sfx_play_id(0x24);
}

// orig: XP01 26A0:0271 room27_dialog_event(type, a, slot)
void Xp01::room27_dialog_event(std::uint16_t type, std::uint16_t a)
{
    auto set_both = [&](std::uint16_t v) {
        ds.set16(0x2F74, v);
        ds.set16(0x2F72, v);
        sprite_play_seq(ds.ptr(0x2F78), v);
    };
    switch (type) {
    case 0:
        ds.set16(0x2F76, a & 2);
        if (ds.u16(0x2F76) != 0) {
            ds.set16(0x2F74, 1);
            ds.set16(0x2F72, 0xFFFF);
        } else if (ds.u16(0x2F78) != 0 || ds.u16(0x2F7A) != 0) {
            sprite_play_seq(ds.ptr(0x2F78), 0);
        }
        break;
    case 4:
        if (a == 0x25) {
            ds.set16(0x2F72, 0xFFFF);
            inv_add(0x26);
        }
        break;
    case 5:
    case 6:
        if (ds.u16(0x2F76) != 0)
            sprite_play_seq(ds.ptr(0x2F78), 0);
        break;
    case 7:
        if (a == 0x0A) {
            set_both(3);
        } else if (a == 0x0B) {
            sprite_play_seq(room_find_layer_sprite(0x7B), 1);
            walk_stop({0x176E, ds.seg()}, 3);
        } else if (a == 0x0C) {
            set_both(4);
        }
        break;
    case 8:
        ds.set16(0x2F74, a == 1 ? 2 : 1);
        break;
    case 9:
        if (ds.u16(0x2F76) != 0 && ds.u16(0x2F74) != ds.u16(0x2F72) && ds.u16(0x2F72) != 4) {
            ds.set16(0x2F72, ds.u16(0x2F74));
            sprite_play_seq(ds.ptr(0x2F78), ds.u16(0x2F74));
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
