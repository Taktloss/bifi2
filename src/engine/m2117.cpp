// Bi-Fi 2 source port – XP01 module 2117: room 5 (docs/modules/rooms/room05.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
constexpr std::uint16_t kEnd = 0xFFFF;
} // namespace

// orig: XP01 2117:0001/0029/…/028B – action handlers of room 5 (table 3446:00B0)
std::uint16_t Xp01::room05_act(std::uint16_t addr)
{
    const FarPtr dev = ds.ptr(0x2D98);
    auto give_cup = [&] {
        dlg_say(0x1A);
        inv_remove(0x0E);
        inv_add(0x0F);
        inv_add(0x0B);
    };
    switch (addr) {
    case 0x0001: // use 0Eh with 86h
        give_cup();
        return 10;
    case 0x0029: // use 86h with object 2
        if (ds.u16(0x2D40) == 0x0E)
            give_cup();
        else if (ds.u16(0x2D40) == 0x0F)
            dlg_say(0x1B);
        else
            dlg_say(ds.u16(0x2D42) == 6 ? 0x18 : 0x19);
        return 10;
    case 0x007B: // talk to C
        dlg_say_next({0x2BA0, ds.seg()}, {8, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, kEnd});
        return 10;
    case 0x009D: // eat 10h
        ds.set16(0x2DA8, 1);
        dlg_say(0x0F);
        return 10;
    case 0x00B3: // use 83h (query)
        if (ds.u8(0x2B9D) == 0) {
            ds.set16(0x2D38, 8);
            return 5;
        }
        return 1;
    case 0x00CD: // switch on 83h
        dlg_say(0x11);
        ds.set8(0x2B9D, 1);
        layer_group_show(0x83);
        sprite_play_seq(ds.ptr(0x2D98), 2);
        return 10;
    case 0x00FD: // use 83h
        if (ds.u8(0x2B9D) == 1)
            dlg_say(ds.u8(0x2B9E) == 0 ? 0x12 : 0x13);
        else
            dlg_say(ds.u8(0x2B9D) > 2 ? 0x17 : 0x14);
        return 10;
    case 0x0131: // use 1 with 83h
        speaker_set_object(1, 0, dev);
        if (ds.u8(0x2B9D) < 2) {
            dlg_say(0x15);
        } else if (ds.u8(0x2B9D) > 2) {
            dlg_say(0x17);
        } else {
            dlg_say(0x16);
            ds.set8(0x2B9D, 3);
            ds.set8(0x2BA2, 1);
        }
        return 10;
    case 0x017B: // look at 82h
        if (ds.u8(0x2B9C) != 0)
            return 0;
        dlg_say(0);
        inv_add(0x0D);
        ds.set8(0x2B9C, 1);
        return 10;
    case 0x01A5: // open 84h
        layer_set_frame(0x84, -1);
        sfx_play_id(0x17);
        ds.set8(0x2B9F, ds.u8(0x2B9F) | 1);
        return 1;
    case 0x01C7: // close 84h
        layer_set_frame(0x84, 0);
        sfx_play_id(0x18);
        ds.set8(0x2B9F, ds.u8(0x2B9F) & 0xFE);
        return 1;
    case 0x01E9: // look at 84h
        if (!(ds.u8(0x2B9F) & 1))
            dlg_say(5);
        else
            dlg_say((ds.u8(0x2B9F) & 2) ? 7 : 6);
        return 10;
    case 0x0212: { // look at 83h
        const std::uint8_t s = ds.u8(0x2B9D);
        if (s <= 3)
            dlg_say(static_cast<std::int16_t>(s + 1));
        return 10;
    }
    case 0x024B: dlg_say(0x1E); return 10;
    case 0x025B: dlg_say(0x1D); return 10;
    case 0x026B: dlg_say(0x1C); return 10;
    case 0x027B: dlg_say(0x1D); return 10;
    case 0x028B: // use 1 with anything: global trees 22h–24h
        dlg_say(static_cast<std::int16_t>(rnd_range(static_cast<std::uint16_t>(-0x25),
                                                     static_cast<std::uint16_t>(-0x23))));
        return 10;
    default:
        throw std::logic_error("room05_act: unknown handler");
    }
}

// orig: XP01 2117:02A6 room05_main
void Xp01::room05_main()
{
    const FarPtr hero{0x176E, ds.seg()};
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    ds.set_ptr(0x2DA0, room_find_layer_sprite(0x85));
    ds.set_ptr(0x2D9C, room_find_object(0x85));
    ds.set16(0x2DA4, 0);
    ds.set16(0x2DA6, 0);
    ds.set_ptr(0x2D98, room_find_layer_sprite(0x83));
    if (ds.u8(0x2BA1) == 0) {
        sprite_play_seq(ds.ptr(0x2DA0), 0);
        nod_block(hero, 0x3E8);
        nod_block(hero, 0x3E9);
        nod_block(hero, 0x3EA);
    } else {
        layer_group_hide(0x85);
    }
    switch (ds.u8(0x2B9D)) {
    case 1:
        layer_group_show(0x83);
        sprite_play_seq(ds.ptr(0x2D98), 1);
        break;
    case 2:
    case 3:
        layer_group_show(0x83);
        sprite_play_seq(ds.ptr(0x2D98), 3);
        break;
    default:
        break;
    }
    room_show();
    ds.set16(0x200A, 0);
    if (ds.u8(0x2BA0) == 0)
        dlg_say_next_obj(0x85, -1, {0x2BA0, ds.seg()}, {8, 0x0A, kEnd});
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2DA6) != 0) {
            const std::uint16_t node = w(ds.ptr(0x2D9C), 0x28);
            if (node == 0xBB9) {
                sprite_play_seq(room_find_layer_sprite(0x6F), 1);
                walk_start(ds.ptr(0x2D9C), 0xBBA, 1);
                walk_stop(hero, 1);
                dlg_set_1ec2(0);
            } else if (node == 0xBBA) {
                sprite_play_seq(room_find_layer_sprite(0x6F), 0);
                ds.set16(0x2DA6, 0);
            }
        }
        if (ds.u16(0x2DA4) != 0 && ds.u16(0x1CF6) > 10) {
            ds.set16(0x2DA4, static_cast<std::uint16_t>(ds.u16(0x2DA4) - 1));
            ds.set16(0x1CF6, rnd_range(0, 5));
            sfx_play_id(rnd_range(5, 7));
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 2117:048F room05_ani_event(spr, value)
void Xp01::room05_ani_event(std::uint16_t value)
{
    if (value == 0xFFFF) {
        const FarPtr hero{0x176E, ds.seg()};
        layer_group_hide(0x85);
        speaker_set_object2(1, 0, ds.ptr(0x2D9C));
        actor_place_on_graph(ds.ptr(0x2D9C), 1, 0xBB8, 1);
        walk_start(ds.ptr(0x2D9C), 0xBB9, 1);
        walk_stop(hero, 0);
        ds.set16(0x2DA6, 1);
    } else if (value == 100) {
        sfx_play_id(0x0B);
    }
}

// orig: XP01 2117:050A room05_dialog_event(type, a, slot)
void Xp01::room05_dialog_event(std::uint16_t type, std::uint16_t a)
{
    const FarPtr hero{0x176E, ds.seg()};
    auto seq_c = [&](std::uint16_t seq) { sprite_play_seq(ds.ptr(0x2DA0), seq); };
    switch (type) {
    case 0:
        ds.set16(0x2D96, a & 2);
        ds.set16(0x2D94, 0);
        break;
    case 1:
    case 3:
        if (ds.u16(0x2D96) != 0 && ds.u16(0x2D94) == 0)
            seq_c(ds.u16(0x2DA8) != 0 ? 5 : 2);
        ds.set16(0x2D94, 0);
        break;
    case 2:
        if (ds.u16(0x2D96) != 0 && ds.u16(0x2D94) == 0)
            seq_c(ds.u16(0x2DA8) != 0 ? 4 : 1); // no reset of 2D94 on this path
        else
            ds.set16(0x2D94, 0);
        break;
    case 4:
        switch (a) {
        case 7:
            inv_add(6);
            ds.set8(0x2B9F, ds.u8(0x2B9F) | 2);
            break;
        case 8:
            inv_remove(0x10);
            ds.set8(0x2BA1, 1);
            seq_c(8);
            ds.set16(0x2D94, 1);
            ds.set16(0x2D96, 0);
            nod_unblock(hero, 0x3E8);
            nod_unblock(hero, 0x3E9);
            nod_unblock(hero, 0x3EA);
            break;
        case 9:
            ds.set8(0x2B9D, 2);
            sprite_play_seq(ds.ptr(0x2D98), 3);
            break;
        default:
            break;
        }
        break;
    case 5:
    case 6:
        if (ds.u16(0x2D96) != 0) {
            ds.set16(0x2D94, 0);
            if (ds.u8(0x2BA1) == 0)
                seq_c(0);
        }
        ds.set16(0x2D96, 0);
        break;
    case 7: // control codes, value table 2117:06DD
        switch (a) {
        case 5: seq_c(6); ds.set16(0x2D94, 1); break;
        case 6: seq_c(9); ds.set16(0x2D94, 1); break;
        case 7:
            seq_c(0x0A);
            ds.set16(0x2D96, 0);
            ds.set16(0x2D94, 1);
            break;
        case 8: walk_start(hero, 0x85, 3); break;
        case 9: seq_c(0x0B); break;
        case 0x1F:
            ds.set16(0x2DA4, 6);
            sfx_play_id(5);
            ds.set16(0x1CF6, rnd_range(0, 5));
            break;
        default: break;
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
