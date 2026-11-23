// Bi-Fi 2 source port – XP01 module 2523: room 20 "Tontechnik" (docs/modules/rooms/room20.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 2523:0009 room20_cb – walk callback DS:2D66 after talking to 96h
std::uint16_t Xp01::room20_cb(std::uint16_t arg)
{
    if (arg != 0)
        return 0;
    if (ds.u8(0x2BC0) != 3) {
        ds.set8(0x2BC0, 4);
        dlg_say(2);
    } else {
        ds.set8(0x2BC0, 2);
        dlg_say_next({0x2BC1, ds.seg()}, {3, 4, 5, 6, 0xFFFF});
    }
    ds.set_ptr(0x2D66, {});
    return 0;
}

// orig: XP01 2523:0053/00AF – action handlers of room 20 (table 3446:06F0)
std::uint16_t Xp01::room20_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x0053: // talk to 96h, give 11h to 96h
        switch (ds.u8(0x2BC0)) {
        case 1:
        case 2:
            dlg_say(ds.u8(0x2BC0) == 1 ? 0 : 1);
            ds.set_ptr(0x2D66, {0x0009, core::ghidra_seg(0x2523)});
            break;
        case 3: dlg_say(7); break;
        case 4: dlg_say(8); break;
        default: break;
        }
        return 10;
    case 0x00AF: // use 11h: becomes "give"
        ds.set16(0x2D48, 9);
        ds.set16(0x2D38, 9);
        return 6;
    default:
        throw std::logic_error("room20_act: unknown handler");
    }
}

// orig: XP01 2523:00C0 room20_main
void Xp01::room20_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    bool show = false;
    switch (ds.u8(0x2BC0)) {
    case 0:
        if (ds.u8(0x2BB4) == 1) {
            show = true;
            ds.set8(0x2BC0, 1); // set after the group is shown (order irrelevant)
        }
        break;
    case 3:
        ds.set8(0x2BC0, 2);
        show = true;
        break;
    case 1:
    case 2:
        show = true;
        break;
    default:
        break;
    }
    if (show) {
        const FarPtr g = layer_group_show(0x96);
        ds.set_ptr(0x2F16, g);
        sprite_play_seq(g, 1);
    } else {
        layer_group_hide(0x96);
        ds.set_ptr(0x2F16, {});
    }
    speaker_set(2, 0, 0xC8, 0);
    speaker_set(3, 0, 0x96, 0);
    speaker_set(4, 0, 0xC8, 0);
    speaker_set(5, 0, 0xFA, 0);
    room_show();
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 2523:01DA room20_dialog_event(type, a, slot)
void Xp01::room20_dialog_event(std::uint16_t type, std::uint16_t a)
{
    auto seq = [&](std::uint16_t s) { sprite_play_seq(ds.ptr(0x2F16), s); };
    switch (type) {
    case 0:
        ds.set16(0x2F14, a & 2);
        if (ds.u16(0x2F14) != 0) {
            ds.set16(0x2F12, 1);
            ds.set16(0x2F10, 0xFFFF);
        } else {
            seq(0); // sic: also when 2F16 is null
        }
        break;
    case 4:
        if (a == 0x15)
            inv_remove(0x11);
        else if (a == 0x16)
            ds.set8(0x2BC0, 3);
        else if (a == 0x17)
            inv_add(0x20);
        break;
    case 5:
    case 6:
        if (ds.u16(0x2F14) != 0)
            seq(0);
        break;
    case 7:
        if (a == 0x0A)
            ds.set16(0x2F12, 0);
        else if (a == 0x1E)
            sfx_play_id(0x1A);
        else if (a == 0x1F)
            sfx_play_id(0x1B);
        break;
    case 8:
        ds.set16(0x2F12, a == 1 ? 2 : 1);
        break;
    case 9:
        if (ds.u16(0x2F14) != 0 && ds.u16(0x2F12) != ds.u16(0x2F10)) {
            ds.set16(0x2F10, ds.u16(0x2F12));
            seq(ds.u16(0x2F12));
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
