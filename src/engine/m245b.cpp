// Bi-Fi 2 source port – XP01 module 245B: room 15 "Technik" (docs/modules/rooms/room15.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 245B:000D/006E/00C0/00D1 – action handlers of room 15 (table 3446:0540)
std::uint16_t Xp01::room15_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x000D: // give 20h to 91h
        if (inv_has(0x16)) {
            dlg_say(ds.u8(0x2BBA) == 0 ? 8 : 9);
            sfx_play_id(0x0A);
            inv_remove(0x20);
        } else if (ds.u8(0x2BBA) == 0) {
            dlg_say(4);
            sfx_play_id(0x0A);
            ds.set8(0x2BBA, 1);
        } else {
            dlg_say(5);
        }
        return 10;
    case 0x006E: // talk to 91h, give 16h to 91h
        if (inv_has(0x20)) {
            room15_act(0x000D);
            return 10;
        }
        switch (ds.u8(0x2BB6)) { // table 245B:00B8
        case 0:
            ds.set8(0x2BB6, 1);
            dlg_say(1);
            break;
        case 2:
            ds.set8(0x2BB6, 3);
            dlg_say(1);
            break;
        case 1:
        case 3:
            dlg_say(2);
            break;
        default:
            break;
        }
        return 10;
    case 0x00C0: // use 20h/16h: becomes "give"
        ds.set16(0x2D48, 9);
        ds.set16(0x2D38, 9);
        return 6;
    case 0x00D1: // look at 40h
        if (ds.u8(0x2BB6) != 4)
            return 0;
        dlg_say(0x0A);
        ds.set8(0x2BB6, 5);
        return 10;
    default:
        throw std::logic_error("room15_act: unknown handler");
    }
}

// orig: XP01 245B:00F1 room15_main
void Xp01::room15_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    const std::uint8_t s = ds.u8(0x2BB6);
    if (s <= 3) { // table 245B:0192
        ds.set16(0x2EEC, s <= 1 ? 3 : 0);
        const FarPtr g = layer_group_show(0x91);
        ds.set_ptr(0x2EE8, g);
        sprite_play_seq(g, ds.u16(0x2EEC));
    } else if (s <= 5) {
        layer_group_hide(0x91);
    }
    room_show();
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 245B:019E room15_dialog_event(type, a, slot)
void Xp01::room15_dialog_event(std::uint16_t type, std::uint16_t a)
{
    auto seq = [&](std::uint16_t v) { sprite_play_seq(ds.ptr(0x2EE8), v); };
    switch (type) {
    case 0:
        ds.set16(0x2EE2, 0xFFFF);
        ds.set16(0x2EE6, a & 2);
        if (ds.u16(0x2EE6) != 0)
            seq(ds.u16(0x2EEC));
        break;
    case 4:
        if (a == 0x10) {
            inv_add(3);
        } else if (a == 0x11) {
            inv_add(5);
        } else if (a == 0x13) {
            inv_remove(0x16);
            ds.set8(0x2BB6, 2);
            ds.set16(0x2EEC, 0);
            ds.set16(0x2EE4, 2);
            ds.set16(0x2EE2, 2);
            seq(2);
        }
        break;
    case 5:
    case 6:
        if (ds.u16(0x2EE6) != 0)
            seq(ds.u16(0x2EEC));
        ds.set16(0x2EE6, 0);
        ds.set16(0x2EE4, 0xFFFF);
        ds.set16(0x2EE2, 0xFFFF);
        break;
    case 7:
        if (a == 0x0A) {
            ds.set16(0x200C, 1);
            ds.set16(0x200A, 7);
            ds.set8(0x2BB6, 4);
        }
        break;
    case 8:
        if (ds.u16(0x2EE6) != 0)
            ds.set16(0x2EE4, static_cast<std::uint16_t>(a + ds.u16(0x2EEC) + 1));
        break;
    case 9:
        if (ds.u16(0x2EE6) != 0 && ds.u16(0x2EE2) != ds.u16(0x2EE4)) {
            ds.set16(0x2EE2, ds.u16(0x2EE4));
            seq(ds.u16(0x2EE4));
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
