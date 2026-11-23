// Bi-Fi 2 source port – XP01 module 2485: room 16 "Requisite" (docs/modules/rooms/room16.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 2485:000B/0020/0056/00BF – action handlers of room 16 (table 3446:05B0)
std::uint16_t Xp01::room16_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x000B: // give 12h to 92h
        dlg_say(4);
        ds.set8(0x2BBB, 1);
        return 10;
    case 0x0020: // talk to 92h
        if (ds.u8(0x2BBD) == 0) {
            panel_lock();
            dlg_say(0);
            ds.set8(0x2BBD, 1);
        } else {
            dlg_say(static_cast<std::int16_t>(rnd_range(1, 2)));
        }
        return 10;
    case 0x0056: { // talk to 93h (table 2485:00B3)
        std::int16_t tree;
        switch (ds.u8(0x2BCE)) {
        case 0: return 0;
        case 1: tree = 7; break;
        case 2: tree = 8; break;
        case 3:
            tree = 9;
            ds.set8(0x2BCE, 4);
            break;
        case 4:
            if (inv_has(0x2B)) {
                ds.set8(0x2BCE, 5);
                tree = 0x0B;
            } else {
                tree = 0x0A;
            }
            break;
        case 5: tree = 0x0C; break;
        default: tree = 0x0D; break;
        }
        dlg_say(tree);
        return 10;
    }
    case 0x00BF: // use 12h: becomes "give"
        ds.set16(0x2D48, 9);
        ds.set16(0x2D38, 9);
        return 6;
    default:
        throw std::logic_error("room16_act: unknown handler");
    }
}

// orig: XP01 2485:00D0 room16_main
void Xp01::room16_main()
{
    const FarPtr hero{0x176E, ds.seg()};
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    ds.set16(0x2F04, 0);
    if (ds.u8(0x2BBB) == 1) {
        if (inv_has(0x1B))
            ds.set8(0x2BCE, 6);
        layer_group_hide(0x92);
        const FarPtr l = layer_set_frame(0x93, 1);
        ds.set_ptr(0x2EFA, l);
        switch (ds.u8(0x2BCE)) {
        case 0:
            ds.set8(0x2BCE, 1);
            sprite_play_seq(ds.ptr(0x2EFA), 0);
            dlg_say(6);
            break;
        case 6:
            sprite_play_seq(ds.ptr(0x2EFA), 4);
            break;
        default:
            sprite_play_seq(ds.ptr(0x2EFA), 0);
            break;
        }
    } else {
        const FarPtr g = layer_group_show(0x92);
        ds.set_ptr(0x2EFE, g);
        sprite_play_seq(g, 0);
        layer_set_frame(0x93, 1);
    }
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2F04) != 0) {
            const std::uint16_t node = w(ds.ptr(0x2EF6), 0x28);
            if (node == 0xBB9) {
                walk_stop(hero, 1);
                walk_start(ds.ptr(0x2EF6), 0xBBA, 1);
                sprite_play_seq(room_find_layer_sprite(0x6F), 1);
            } else if (node == 0xBBA) {
                walk_start(ds.ptr(0x2EF6), 0xBBB, 1);
                sprite_play_seq(room_find_layer_sprite(0x6F), 0);
            } else if (node == 0xBBB) {
                ds.set16(0x200C, 1);
                ds.set16(0x200A, 8);
            }
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 2485:0255 room16_ani_event(spr, value)
void Xp01::room16_ani_event(std::uint16_t value)
{
    if (value == 100) {
        static constexpr std::uint16_t kSfx[6] = {0x1C, 2, 0x0A, 0x0B, 0x0C, 0x0D}; // 2485:02BC
        const std::uint16_t r = rnd_range(0, 5);
        if (r <= 5)
            sfx_play_id(kSfx[r]);
    } else if (value != 101) {
        return;
    }
    if (static_cast<std::int16_t>(ds.u16(0x2F02)) < 0) {
        dlg_slot_resume(0);
        ds.set16(0x2F02, 0);
    } else {
        ds.set16(0x2F02, 1);
    }
}

// orig: XP01 2485:02C8 room16_dialog_event(type, a, slot)
void Xp01::room16_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot)
{
    const FarPtr hero{0x176E, ds.seg()};
    auto seq92 = [&](std::uint16_t s) { sprite_play_seq(ds.ptr(0x2EFE), s); };
    auto seq93 = [&](std::uint16_t s) { sprite_play_seq(ds.ptr(0x2EFA), s); };
    auto pause = [&] {
        if (static_cast<std::int16_t>(ds.u16(0x2F02)) > 0) {
            ds.set16(0x2F02, 0);
        } else {
            dlg_slot_pause(slot);
            ds.set16(0x2F02, 0xFFFF);
        }
    };
    switch (type) {
    case 0:
        ds.set16(0x2EF0, a & 2);
        if (ds.u16(0x2EF0) != 0)
            seq92(0);
        ds.set16(0x2EEE, a & 4);
        if (ds.u16(0x2EEE) != 0) {
            if (ds.u8(0x2BCE) != 0 && ds.u8(0x2BCE) != 6)
                seq93(0);
            else
                ds.set16(0x2EEE, 0);
        }
        ds.set16(0x2EF2, 0xFFFF);
        ds.set16(0x2EF4, 0xFFFF);
        break;
    case 4:
        switch (a) { // values 2485:056C
        case 0x14:
            inv_add(0x13);
            sfx_play_id(0x26);
            break;
        case 0x31: inv_add(0x29); break;
        case 0x32: inv_remove(0x12); break;
        case 0x33: inv_remove(0x2B); break;
        default: break;
        }
        break;
    case 5:
    case 6:
        if (ds.u16(0x2EF0) != 0) {
            seq92(0);
            ds.set16(0x2EF0, 0);
        } else if (ds.u16(0x2EEE) != 0) {
            seq93(0);
            ds.set16(0x2EEE, 0);
        }
        break;
    case 7:
        switch (a) { // values 2485:053C
        case 0x0A: panel_unlock(); break;
        case 0x0B: {
            panel_lock();
            ds.set16(0x2F04, 1);
            ds.set_ptr(0x2EF6, room_find_object(0x92));
            ds.set16(0x2EF0, 0);
            layer_group_hide(0x92);
            actor_place_on_graph(ds.ptr(0x2EF6), 1, 0xBB8, 1);
            walk_start(ds.ptr(0x2EF6), 0xBB9, 1);
            walk_stop(hero, 2);
            break;
        }
        case 0x0C:
        case 0x15: ds.set16(0x2EF2, 3); break;
        case 0x0D:
            ds.set16(0x2EF2, 4);
            sfx_play_id(0x1C);
            ds.set16(0x2F02, 0);
            break;
        case 0x0F:
            ds.set16(0x2EF2, 5);
            ds.set16(0x2F02, 0);
            break;
        case 0x0E:
        case 0x10: pause(); break;
        case 0x14: walk_start(hero, 0x93, 0); break;
        case 0x16: walk_stop(hero, 3); break;
        case 0x17: walk_stop(hero, 0); break;
        case 0x50: ds.set16(0x2EF2, 0); break;
        default: break;
        }
        break;
    case 8:
        if (ds.u16(0x2EF0) != 0 && ds.u16(0x2EF4) == 4)
            break;
        if (static_cast<std::int16_t>(a) <= 0)
            ds.set16(0x2EF2, static_cast<std::uint16_t>(a + 1));
        else
            ds.set16(0x2EF2, 2);
        break;
    case 9: {
        const std::uint16_t s = ds.u16(0x2EF2);
        if (s == ds.u16(0x2EF4))
            break;
        ds.set16(0x2EF4, s);
        if (ds.u16(0x2EF0) != 0)
            seq92(s);
        else if (ds.u16(0x2EEE) != 0)
            seq93(s);
        break;
    }
    default:
        break;
    }
}

} // namespace bifi::engine
