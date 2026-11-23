// Bi-Fi 2 source port – XP01 module 26D7: room 28 "Öliens-Halle" (docs/modules/rooms/room28.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
std::uint16_t neg(int v) { return static_cast<std::uint16_t>(v); }
} // namespace

// orig: XP01 26D7:0009/0033/0059/0074/0082 – action handlers of room 28 (table 3446:0A70)
std::uint16_t Xp01::room28_act(std::uint16_t addr)
{
    switch (addr) {
    case 0x0009: // use 5 with A0h
        ds.set8(0x2BCC, 2);
        layer_set_frame(0xF0, 0);
        inv_remove(5);
        dlg_say(2);
        return 10;
    case 0x0033: // use -5 / Dh with A0h
        if (ds.u8(0x2BCC) >= 2)
            dlg_say(static_cast<std::int16_t>(rnd_range(neg(-0x20), neg(-0x1E))));
        else
            dlg_say(3);
        return 10;
    case 0x0059: // look at 72h
        dlg_say(ds.u8(0x2BD2) == 0 ? 0 : 1);
        return 10;
    case 0x0074: // verb 0 on 72h: becomes "look at"
        ds.set16(0x2D38, 1);
        return 1;
    case 0x0082: // use A0h
        if (ds.u8(0x2BCC) >= 2)
            dlg_say(static_cast<std::int16_t>(rnd_range(neg(-0x20), neg(-0x1E))));
        else
            dlg_say(static_cast<std::int16_t>(rnd_range(neg(-0x22), neg(-0x21))));
        return 10;
    default:
        throw std::logic_error("room28_act: unknown handler");
    }
}

// orig: XP01 26D7:00AA room28_main
void Xp01::room28_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    if (ds.u16(0x200A) == 0x72) {
        ds.set8(0x2BD2, 1);
        ds.set16(0x2D4A, 0xFA0);
        walk_start({0x176E, ds.seg()}, 0xFA0, 1);
    } else {
        layer_set_frame(0x72, 1);
    }
    room_show();
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 26D7:0130 room28_dialog_event(type, a, slot)
void Xp01::room28_dialog_event(std::uint16_t type, std::uint16_t a)
{
    if (type == 7 && a == 0x1E)
        sfx_play_id(0x1C);
}

} // namespace bifi::engine
