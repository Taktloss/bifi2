// Bi-Fi 2 source port – XP01 module 23CD: room 12 (docs/modules/rooms/room12.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 23CD:0009 room12_main
void Xp01::room12_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    ds.set16(0x2EBC, 0);
    if (ds.u8(0x2BA8) == 1) {
        panel_lock();
        ds.set_ptr(0x2EB8, layer_group_show(0x8D));
        sprite_play_seq(ds.ptr(0x2EB8), 0);
        verb_set_target(0xFA0, 2, 4);
        ds.set8(0x2BA8, 2);
    } else {
        layer_group_hide(0x8D);
    }
    if (ds.u8(0x2BD0) == 1) {
        panel_lock();
        ds.set_ptr(0x2EB4, layer_group_show(0xF0));
        ds.set_ptr(0x2EB0, layer_group_show(0x8E));
        dlg_say(5);
    }
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2EBC) != 0 && ds.u16(0x2EBC) == ds.u16(0x1796)) {
            dlg_slot_resume(0);
            ds.set16(0x2EBC, 0);
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 23CD:00FF room12_ani_event(spr, value)
void Xp01::room12_ani_event(std::uint16_t value)
{
    if (value == 0x64) {
        sfx_play_id(0x0E);
        switch (rnd_range(0, 5)) { // jump table 23CD:0166
        case 0: case 1: sfx_play_id(0x13); break;
        case 2: case 3: sfx_play_id(0x14); break;
        case 4: sfx_play_id(0x13); sfx_play_id(0x13); break;
        case 5: sfx_play_id(0x14); sfx_play_id(0x14); break;
        default: break;
        }
    } else if (value == 0x65) {
        sfx_play_id(0x0A);
        layer_group_show(0x12);
    }
}

// orig: XP01 23CD:0172 room12_dialog_event(type, a, slot)
void Xp01::room12_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot)
{
    switch (type) { // jump table 23CD:02C4
    case 0:
        ds.set16(0x2EAA, 0xFFFF);
        ds.set16(0x2EAC, 0xFFFF);
        ds.set16(0x2EAE, (a & 2) ? 0xFFFF : (a & 4) ? 0 : 0xFFFE);
        break;
    case 5:
    case 6:
        if (ds.u16(0x2EAE) == 0xFFFE)
            break;
        ds.set16(0x200A, ds.u16(0x2EAE) == 0xFFFF ? 5 : 6);
        ds.set16(0x200C, 1);
        break;
    case 8:
        if (static_cast<std::int16_t>(ds.u16(0x2EAE)) > -1)
            ds.set16(0x2EAA, static_cast<std::int16_t>(a) < 0 ? 0 : a);
        break;
    case 9:
        if (ds.u16(0x2EAA) == ds.u16(0x2EAC))
            break;
        ds.set16(0x2EAC, ds.u16(0x2EAA));
        sprite_play_seq(ds.ptr(0x2EB0), ds.u16(0x2EAC));
        sprite_play_seq(ds.ptr(0x2EB4), static_cast<std::uint16_t>(ds.u16(0x2EAE) + ds.u16(0x2EAC)));
        break;
    case 7:
        switch (a) { // jump table 23CD:02BA
        case 0x0A: sprite_play_seq(ds.ptr(0x2EB8), 1); break;
        case 0x0B:
        case 0x0C: {
            const std::uint16_t node = a == 0x0B ? 0xFA0 : 0xFA1;
            if (ds.u16(0x1796) != node) {
                ds.set16(0x2EBC, node);
                dlg_slot_pause(slot);
            }
            break;
        }
        case 0x0D:
            ds.set16(0x2EAE, 4);
            ds.set16(0x2EAA, 4);
            sfx_play_id(0x0C);
            sfx_play_id(0x0A);
            inv_remove(0x27);
            break;
        case 0x0E:
            walk_start({0x176E, ds.seg()}, 0xFA1, 0);
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
