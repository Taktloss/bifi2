// Bi-Fi 2 source port – XP01 module 24DE: room 17 "Denkfabrik" (docs/modules/rooms/room17.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 24DE:0000/001B/0027 – action handlers of room 17 (table 3446:0600)
std::uint16_t Xp01::room17_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x0000: // talk to 42h/43h/44h
        dlg_say(static_cast<std::int16_t>(rnd_range(0, 2)));
        return 10;
    case 0x001B: // look at F0h
        ds.set8(0x2BA7, 1);
        return 0;
    case 0x0027: // talk to 94h
        if (ds.u8(0x2BBE) == 2)
            dlg_say(static_cast<std::int16_t>(rnd_range(4, 6)));
        else if (ds.u8(0x2BBE) == 3)
            dlg_say(static_cast<std::int16_t>(rnd_range(7, 8)));
        return 10;
    default:
        throw std::logic_error("room17_act: unknown handler");
    }
}

// orig: XP01 24DE:0059 room17_main
void Xp01::room17_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    if (ds.u8(0x2BBE) != 4 && ds.u8(0x2BA6) == 3) {
        layer_group_show(0xF0);
        ds.set8(0x2BBE, 4);
    } else if (ds.u8(0x2BBE) == 1) {
        verb_set_target(0x94, 1, 3);
        ds.set8(0x2BBE, 2);
    } else if (ds.u8(0x2BBE) == 2 && ds.u8(0x2BA6) == 2) {
        ds.set8(0x2BBE, 3);
    }
    if (ds.u8(0x2BBE) != 4 && ds.u8(0x2BBE) != 0) {
        const FarPtr g = layer_group_show(0x94);
        ds.set_ptr(0x2F0A, g);
        sprite_play_seq(g, 0);
    } else {
        layer_group_hide(0x94);
    }
    room_show();
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 24DE:0133 room17_dialog_event(type, a, slot)
void Xp01::room17_dialog_event(std::uint16_t type, std::uint16_t a)
{
    switch (type) {
    case 0:
        ds.set16(0x2F08, a & 2);
        ds.set16(0x2F06, 0xFFFF);
        break;
    case 5:
    case 6:
        if (ds.u16(0x2F08) != 0) {
            sprite_play_seq(ds.ptr(0x2F0A), 0);
            ds.set16(0x2F08, 0);
        }
        break;
    case 8:
        if (ds.u16(0x2F08) != 0 && ds.u16(0x2F06) != a) {
            ds.set16(0x2F06, a);
            sprite_play_seq(ds.ptr(0x2F0A), static_cast<std::uint16_t>(a + 1));
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
