// Bi-Fi 2 source port – XP01 modules 2776 and 27A9: maze cells 41 (prison) and 46
// (docs/modules/rooms/room41.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 2776:0002 / 0012 – verb 1 on 1Ah / 1Bh
std::uint16_t Xp01::room41_act(std::uint16_t addr)
{
    if (addr == 0x0002)
        dlg_say(3);
    else if (addr == 0x0012)
        dlg_say(9);
    else
        throw std::logic_error("room41_act: unknown handler");
    return 10;
}

// orig: XP01 2776:0022 room41_main
void Xp01::room41_main()
{
    room_enter();
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A)));
    action_mark_skippable();
    ds.set16(0x2F9C, 0);
    if (ds.u8(0x2BD0) == 0) {
        ds.set_ptr(0x2FA2, layer_group_show(0xF4));
        speaker_set_object(1, 0, ds.ptr(0x2FA2));
        panel_lock();
        sprite_play_seq(ds.ptr(0x2FA2), 0);
        layer_group_hide(0xF8);
        verb_set_target(0xFA0, 0, 2);
        ds.set8(0x2BD0, 1);
    } else {
        layer_group_hide(0xF4);
        layer_group_show(0xF8);
    }
    const FarPtr door = layer_set_frame(0x72, 1);
    sprite_sync_zone(door);
    mem.set8(door.seg, door.off, 4);
    room_show();
    ds.set16(0x200E, ds.u16(0x200C));
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2F9C) == 3) { // the guard leaves through the door
            const FarPtr g = ds.ptr(0x2F9E);
            switch (mem.u16(g.seg, static_cast<std::uint16_t>(g.off + 0x28))) {
            case 0xBB9:
                walk_start(g, 0xBBA, 1);
                walk_stop({0x176E, ds.seg()}, 1);
                sprite_play_seq(door, 1);
                break;
            case 0xBBA:
                sprite_play_seq(door, 0);
                walk_start(g, 0xBBB, 1);
                break;
            case 0xBBB:
                actor_remove_from_graph(g);
                ds.set16(0x2F9C, 0);
                panel_unlock();
                break;
            default:
                break;
            }
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    mem.set8(door.seg, door.off, 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 2776:01C0 room41_dialog_event(type, a, slot) – jump table 2776:0325
void Xp01::room41_dialog_event(std::uint16_t type, std::uint16_t a)
{
    const FarPtr hero{0x176E, ds.seg()};
    auto talk = [&](std::uint16_t seq) { sprite_play_seq(ds.ptr(0x2FA2), seq); };
    switch (type) {
    case 0:
        if (a & 2) {
            ds.set16(0x2F9C, 1);
            talk(0);
        } else {
            ds.set16(0x2F9C, 0);
        }
        break;
    case 1:
    case 3:
        if (ds.u16(0x2F9C) == 2)
            talk(1);
        break;
    case 2:
        if (ds.u16(0x2F9C) == 2)
            talk(0);
        break;
    case 7:
        switch (a) { // jump table 2776:031B
        case 0x0A:
            ds.set16(0x2D4A, 0xF8);
            walk_start(hero, 0xF8, 0);
            break;
        case 0x0B:
            panel_unlock();
            walk_to_node(0);
            talk(1);
            break;
        case 0x0C:
            walk_stop(hero, 0);
            talk(0);
            break;
        case 0x0D:
            ds.set16(0x2F9C, 2);
            ds.set16(0x2D4A, 0xFA0);
            walk_start(hero, 0xFA0, 3);
            layer_group_hide(0xF4);
            layer_group_show(0xF8);
            ds.set_ptr(0x2FA2, layer_group_show(0xF6));
            speaker_set_object(1, 0, ds.ptr(0x2FA2));
            talk(1);
            break;
        case 0x0E:
            ds.set16(0x2F9C, 3);
            panel_lock();
            walk_stop(hero, 0);
            layer_group_hide(0xF6);
            ds.set_ptr(0x2F9E, room_find_object(0xFE));
            speaker_set_object2(1, 0, ds.ptr(0x2F9E));
            actor_place_on_graph(ds.ptr(0x2F9E), 1, 0xBB8, 1);
            walk_start(ds.ptr(0x2F9E), 0xBB9, 1);
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}

// orig: XP01 27A9:0005 / 004A – action handlers of room 46
std::uint16_t Xp01::room46_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x0005: // verb 6 on 73h (the opened passage)
        if (ds.u8(0x2BD6) == 1) {
            sprite_play_seq(room_find_layer_sprite(0x73), 1);
            ds.set16(0x1F3A, 0x73);
            ds.set16(0x2D6C, 2);
            return 0x0C;
        }
        ds.set16(0x2D3E, 0);
        ds.set_ptr(0x2D66, {});
        return 0;
    case 0x004A: // verb 4 on F9h
        if (!inv_has(0x1B)) {
            dlg_say(0x0A);
        } else if (ds.u8(0x2BD6) == 0) {
            ds.set8(0x2BD6, 1);
            sprite_play_seq(room_find_layer_sprite(0xF9), 1);
            dlg_say(0x0B);
        } else {
            dlg_say(0x0C);
        }
        return 10;
    default:
        throw std::logic_error("room46_act: unknown handler");
    }
}

// orig: XP01 27A9:008F room46_main
void Xp01::room46_main()
{
    room_enter();
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A)));
    action_mark_skippable();
    sprite_play_seq(room_find_layer_sprite(0xF9), ds.u8(0x2BD6) == 1 ? 1 : 0);
    const FarPtr pass = layer_set_frame(0x73, 1);
    sprite_sync_zone(pass);
    mem.set8(pass.seg, pass.off, 4);
    if (ds.u16(0x200A) == 0x73) {
        layer_set_frame(0x73, -1);
        ds.set16(0x1F3A, 0x73);
    }
    ds.set16(0x2FA6, 0);
    room_show();
    ds.set16(0x200E, ds.u16(0x200C));
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2FA6) != 0 && ds.u16(0x1CF6) > 0x32) {
            ds.set16(0x2FA6, static_cast<std::uint16_t>(ds.u16(0x2FA6) - 1));
            ds.set16(0x1CF6, rnd_range(0, 0x1E));
            sfx_play_id(rnd_range(5, 7));
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    mem.set8(pass.seg, pass.off, 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 27A9:0192 room46_dialog_event(type, a, slot)
void Xp01::room46_dialog_event(std::uint16_t type, std::uint16_t a)
{
    if (type != 7)
        return;
    if (a == 0x1E) {
        ds.set16(0x2FA6, 0x0A);
        sfx_play_id(5);
        ds.set16(0x1CF6, rnd_range(0, 0x1E));
    } else if (a == 0x1F) {
        sfx_play_id(0x19);
    }
}

} // namespace bifi::engine
