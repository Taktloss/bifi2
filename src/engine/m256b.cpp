// Bi-Fi 2 source port – XP01 module 256B: room 22 (docs/modules/rooms/room22.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 256B:000A…0289 – action handlers of room 22
std::uint16_t Xp01::room22_act(std::uint16_t addr)
{
    const std::uint8_t state = ds.u8(0x2BBF);
    switch (addr) {
    case 0x000A: // look at 95h (jump table 256B:0048)
        switch (state) {
        case 0: dlg_say(0); break;
        case 1: dlg_say(1); break;
        case 2: dlg_say(2); break;
        case 3: dlg_say(3); break;
        case 4: dlg_say(ds.u8(0x2BC6) == 0 ? 3 : 4); break;
        default: break;
        }
        return 10;
    case 0x0052: // verb 6 on 95h
        if (state == 0) {
            dlg_say_next({0x2BD5, ds.seg()}, {5, 6, 7, 8, 0xFFFF});
            return 10;
        }
        if (state == 1) {
            layer_group_show(0x17);
            layer_set_frame(0x95, -1);
            ds.set8(0x2BBF, 2);
        } else if (state == 4) {
            ds.set8(0x2BBF, 3);
            layer_set_frame(0x95, 1);
        } else {
            dlg_say(-0x4D);
            return 10;
        }
        sfx_play_id(3);
        return 1;
    case 0x00CA: // verb 7 on 95h
        if (state == 2) {
            ds.set8(0x2BBF, 1);
            layer_group_hide(0x17);
            layer_set_frame(0x95, 0);
        } else if (state == 3) {
            ds.set8(0x2BBF, 4);
            layer_set_frame(0x95, 2);
        } else {
            dlg_say(-0x4A);
            return 10;
        }
        sfx_play_id(4);
        return 1;
    case 0x011B: // use Dh with 95h
        if (state == 0) {
            ds.set8(0x2BBF, 1);
            dlg_say(9);
        } else {
            dlg_say(0x0A);
        }
        return 10;
    case 0x013B: // use -4 with 95h
        if (state != 0)
            return 1;
        dlg_say_next({0x2BDB, ds.seg()}, {0x0B, 0x0C, 0x0D, 0x0E, 0xFFFF});
        return 10;
    case 0x0165: // use -5 with 95h
        if (state != 0)
            return 1;
        dlg_say(static_cast<std::int16_t>(rnd_range(0x0F, 0x12)));
        return 10;
    case 0x018C: // verb 3 on 8Dh
        dlg_say_next({0x2BC4, ds.seg()}, {0x14, 0x15, 0x16, 0x17, 0x18, 0xFFFF});
        return 10;
    case 0x01AC: // verb 1 on 44h
        if (ds.u8(0x2BD4) != 0)
            return 0;
        ds.set8(0x2BD4, 1);
        inv_add(9);
        dlg_say(0x19);
        return 10;
    case 0x01D4: // verb 1 on 43h
        if (ds.u8(0x2BA6) == 3 && ds.u8(0x2BA4) != 0 && inv_has(0x17)) {
            dlg_say(0x1A);
            return 10;
        }
        return 0;
    case 0x0202: // take 17h
        if (inv_has(0x17))
            return 0;
        inv_add(0x17);
        ds.set8(0x2BBF, 3);
        layer_group_hide(0x17);
        layer_set_frame(0x95, 1);
        sfx_play_id(0x0A);
        sfx_play_id(0x0B);
        sfx_play_id(0x0C);
        return 1;
    case 0x0254: // use Dh with anything: global trees 22h–24h
        dlg_say(static_cast<std::int16_t>(rnd_range(static_cast<std::uint16_t>(-0x25),
                                                     static_cast<std::uint16_t>(-0x23))));
        return 10;
    case 0x026F: // use 19h with 17h
        if (!inv_has(0x17))
            room22_act(0x0202);
        return 0;
    case 0x0289: // verb 4 on 95h
        if (state != 0)
            return 0;
        ds.set16(0x2D48, 5);
        ds.set16(0x2D38, 5);
        return 6;
    default:
        throw std::logic_error("room22_act: unknown handler");
    }
}

// orig: XP01 256B:02A5 room22_main
void Xp01::room22_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    if (ds.u8(0x2BA8) == 2) {
        ds.set_ptr(0x2F20, layer_group_show(0x8D));
        sprite_play_seq(ds.ptr(0x2F20), 0);
    } else {
        layer_group_hide(0x8D);
    }
    if (ds.u8(0x2BC6) == 0) {
        ds.set8(0x2BBF, 4);
        layer_set_frame(0x95, 2);
    }
    static constexpr std::int16_t frame[5] = {0, 1, -1, 1, 2}; // jump table 256B:036F
    if (ds.u8(0x2BBF) <= 4)
        layer_set_frame(0x95, frame[ds.u8(0x2BBF)]);
    room_show();
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 256B:0379 room22_dialog_event(type, a, slot)
void Xp01::room22_dialog_event(std::uint16_t type, std::uint16_t a)
{
    if (type == 4 && a == 0x19) {
        ds.set8(0x2BA8, 3);
        inv_add(4);
    }
}

} // namespace bifi::engine
