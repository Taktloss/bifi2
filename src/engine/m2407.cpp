// Bi-Fi 2 source port – XP01 module 2407: room 14 "Dino Zoo" (docs/modules/rooms/room14.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 2407:0067 room14_cb – walk callback DS:2D66 after the throw
std::uint16_t Xp01::room14_cb(std::uint16_t arg)
{
    if (arg != 0)
        return 0;
    ds.set16(0x2D46, static_cast<std::uint16_t>((ds.u16(0x2D46) & 0xFE0F) | 0x10));
    if (dlg_active_speakers() != 0)
        dlg_slot_end(1);
    dlg_say(9);
    panel_lock();
    ds.set_ptr(0x2D66, {});
    ds.set8(0x2BB5, 4);
    return 0;
}

// orig: XP01 2407:000F/002D/005B/00AE/00D7 – action handlers of room 14 (table 3446:04E0)
std::uint16_t Xp01::room14_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x000F: // talk to 8Fh
        dlg_say(ds.u8(0x2BB5) > 3 ? 5 : 4);
        return 10;
    case 0x002D: // talk to 90h
        if (ds.u8(0x2BD9) == 0)
            dlg_say(8);
        else
            dlg_say(inv_has(0x1F) ? 7 : 6);
        return 10;
    case 0x005B: // take 15h
        ds.set8(0x2BB5, 5);
        return 0;
    case 0x00AE: // throw 1Eh
        ds.set16(0x2D4A, 0xFA0);
        walk_start({0x176E, ds.seg()}, 0xFA0, 0);
        ds.set_ptr(0x2D66, {0x0067, core::ghidra_seg(0x2407)});
        return 9;
    case 0x00D7: // use 1Eh (query): becomes "throw"
        ds.set16(0x2D38, 0x0B);
        return 5;
    default:
        throw std::logic_error("room14_act: unknown handler");
    }
}

// orig: XP01 2407:00E5 room14_main
void Xp01::room14_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    ds.set_ptr(0x2EDE, layer_group_hide(0x15));
    ds.set_ptr(0x2EDA, layer_group_hide(0xF0));
    ds.set_ptr(0x2ED6, layer_group_hide(0x1E));
    ds.set_ptr(0x2ED2, room_find_layer_sprite(0x90));
    sprite_play_seq(ds.ptr(0x2ED2), 0);
    ds.set_ptr(0x2ECE, room_find_layer_sprite(0x8F));
    sprite_play_seq(ds.ptr(0x2ECE), 0);
    switch (ds.u8(0x2BB5)) { // table 2407:01FB
    case 0:
        dlg_say(0);
        ds.set8(0x2BB5, static_cast<std::uint8_t>(ds.u8(0x2BB5) + 1));
        break;
    case 1:
    case 2: {
        const std::uint8_t n = ds.u8(0x2BB5);
        ds.set8(0x2BB5, static_cast<std::uint8_t>(n + 1));
        dlg_say_slot1(n, 0);
        break;
    }
    case 3:
        dlg_say_slot1(3, 0);
        break;
    case 4:
        sprite_play_seq(ds.ptr(0x2EDE), 0);
        layer_group_show(0x42);
        break;
    default:
        layer_group_show(0x42);
        break;
    }
    room_show();
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 2407:0205 room14_ani_event(spr, value)
void Xp01::room14_ani_event(std::uint16_t value)
{
    switch (value) { // table 2407:02B8
    case 100:
        panel_unlock();
        sfx_play_id(0x0A);
        sfx_play_id(0x0C);
        break;
    case 101:
        layer_group_show(0x42);
        layer_group_show(0x15);
        sfx_play_id(0x1C);
        sfx_play_id(0x0E);
        sfx_play_id(0x0B);
        sprite_play_seq(ds.ptr(0x2EDE), 1);
        break;
    case 102:
        layer_group_hide(0x1E);
        break;
    case 103:
        layer_group_show(0x1E);
        sprite_play_seq(ds.ptr(0x2ED6), 0);
        layer_group_hide(0xF0);
        sfx_play_id(0x0A);
        ds.set8(0x1770, ds.u8(0x1770) | 1);
        sprite_mark_dirty({0x176E, ds.seg()});
        break;
    default:
        break;
    }
}

// orig: XP01 2407:02C0 room14_dialog_event(type, a, slot)
void Xp01::room14_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot)
{
    auto skip_slot = [&] {
        if (ds.u16(0x2EC0) == slot) {
            ds.set16(0x2EC0, 0xFFFF);
            return true;
        }
        return false;
    };
    switch (type) {
    case 0:
        skip_slot();
        ds.set16(0x2EC2, 0xFFFF);
        ds.set16(0x2EC4, 0xFFFF);
        ds.set16(0x2EC6, (a & 2) ? 0x0A : 0);
        ds.set16(0x2EC8, 0xFFFF);
        ds.set16(0x2ECA, 0xFFFF);
        if (a & 4) {
            ds.set16(0x2ECC, 0x0E);
            ds.set16(0x2EC8, 0xFFFF);
        } else {
            ds.set16(0x2ECC, 0);
        }
        break;
    case 4:
        if (a == 0x0F)
            inv_add(0x1F);
        else if (a == 0x28)
            ds.set8(0x2BD9, 1);
        else if (a == 0x29)
            inv_remove(0x1F);
        break;
    case 5:
    case 6:
        skip_slot();
        if (ds.u16(0x2ECC) != 0)
            sprite_play_seq(ds.ptr(0x2ED2), 0);
        if (ds.u16(0x2EC6) != 0)
            sprite_play_seq(ds.ptr(0x2ECE), 0);
        break;
    case 7:
        switch (a) { // values 2407:0505
        case 0x0A: case 0x0B: case 0x0C: case 0x0D:
            ds.set16(0x2EC6, a);
            break;
        case 0x0F:
            ds.set16(0x2ECA, 3);
            [[fallthrough]];
        case 0x0E:
        case 0x10:
            ds.set16(0x2ECC, a);
            break;
        case 0x11:
            sprite_mark_dirty({0x176E, ds.seg()});
            ds.set8(0x1770, ds.u8(0x1770) & 0xFE);
            inv_remove(0x1E);
            layer_group_show(0xF0);
            sprite_play_seq(ds.ptr(0x2EDA), 0);
            break;
        case 0x50:
            ds.set16(0x2EC0, slot);
            break;
        default:
            break;
        }
        break;
    case 9: {
        std::uint16_t s = a;
        if (skip_slot())
            s = 0;
        const auto mood = static_cast<std::uint16_t>(ds.u16(0x2EC6) - 0x0A);
        if (mood <= 3) {
            if (s == 1) { // table 2407:0531
                switch (mood) {
                case 0: ds.set16(0x2EC4, 1); break;
                case 1: ds.set16(0x2EC4, 4); break;
                case 2:
                    ds.set16(0x2EC2, 0xFFFF);
                    ds.set16(0x2EC4, 3);
                    break;
                default: ds.set16(0x2EC4, 2); break;
                }
            } else {
                ds.set16(0x2EC4, 0);
            }
        }
        if (ds.u16(0x2EC4) != ds.u16(0x2EC2)) {
            ds.set16(0x2EC2, ds.u16(0x2EC4));
            sprite_play_seq(ds.ptr(0x2ECE), ds.u16(0x2EC4));
        }
        const bool talk = s == 2;
        switch (ds.u16(0x2ECC)) {
        case 0x0E: ds.set16(0x2ECA, talk ? 1 : 0); break;
        case 0x0F:
            if (ds.u16(0x2EC8) == ds.u16(0x2ECA))
                ds.set16(0x2ECA, talk ? 5 : 4);
            break;
        case 0x10: ds.set16(0x2ECA, 2); break;
        default: break;
        }
        if (ds.u16(0x2ECA) != ds.u16(0x2EC8)) {
            ds.set16(0x2EC8, ds.u16(0x2ECA));
            sprite_play_seq(ds.ptr(0x2ED2), ds.u16(0x2ECA));
        }
        break;
    }
    default:
        break;
    }
}

} // namespace bifi::engine
