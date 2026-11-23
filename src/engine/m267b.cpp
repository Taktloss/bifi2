// Bi-Fi 2 source port – XP01 module 267B: room 26 "Vorführraum" (docs/modules/rooms/room26.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
constexpr std::int16_t kRollX = 0x67, kRollY = 0x11, kRollW = 0x72, kRollH = 0x35;
FarPtr roll_actor() { return {0x0960, core::ghidra_seg(0x3446)}; }
} // namespace

// orig: XP01 267B:0003/0029/004F/006A – action handlers of room 26 (table 3446:099E)
std::uint16_t Xp01::room26_act(std::uint16_t addr)
{
    const bool film = ds.u8(0x2BAD) >= 1;
    switch (addr) {
    case 0x0003: // look at 9Fh
        dlg_say(film ? (ds.u8(0x2BCB) == 0 ? 1 : 2) : 0);
        return 10;
    case 0x0029: // use 1Fh with 9Fh
        dlg_say(film ? (ds.u8(0x2BCB) == 0 ? 3 : 4) : 5);
        return 10;
    case 0x004F: // use 9Fh with anything
        dlg_say(film ? 7 : 6);
        return 10;
    case 0x006A: // use 1Fh with anything: global trees 22h–24h
        dlg_say(static_cast<std::int16_t>(rnd_range(static_cast<std::uint16_t>(-0x25),
                                                     static_cast<std::uint16_t>(-0x23))));
        return 10;
    default:
        throw std::logic_error("room26_act: unknown handler");
    }
}

// orig: XP01 267B:0085 room26_main
void Xp01::room26_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    if (ds.u8(0x2BAD) == 1 && ds.u8(0x2BCB) == 0)
        layer_set_frame(0x9F, 1);
    ds.set16(0x2F6E, static_cast<std::uint16_t>(roll_build()));
    ds.set_ptr(0x2D34, {0x099A, core::ghidra_seg(0x3446)});
    actor_relink(roll_actor());
    ds.set16(0x2F70, 0);
    ds.set16(0x2F6C, 0);
    setb(roll_actor(), 2, static_cast<std::uint8_t>(b(roll_actor(), 2) & 0xFD));
    roll_seek(0);
    dirty_mark(kRollX, kRollY, kRollW, kRollH);
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        game_frame();
    } while (ds.u16(0x200A) == 0);
    actor_detach(roll_actor());
    roll_free();
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 267B:015B room26_roll_cb(spr, phase) – sequence/object callback DS:2D1C
void Xp01::room26_roll_cb(std::uint16_t phase)
{
    if (phase != 0) {
        if (static_cast<std::int16_t>(ds.u16(0x2F70)) <= static_cast<std::int16_t>(ds.u16(0x2F6E)) &&
            dirty_test(kRollX, kRollY, kRollW, kRollH) != 0) {
            roll_draw();
            dirty_mark(kRollX, kRollY, kRollW, kRollH);
        }
        return;
    }
    if (ds.u16(0x2F6C) != 0) {
        ds.set16(0x2F6C, static_cast<std::uint16_t>(ds.u16(0x2F6C) - 1));
        if (static_cast<std::int16_t>(ds.u16(0x2F6C)) > 0)
            return;
        sfx_play_id(static_cast<std::int16_t>(ds.u16(0x2F70)) > 1 ? 0x0A : 9);
    }
    ds.set16(0x2F70, static_cast<std::uint16_t>(ds.u16(0x2F70) + 1));
    ds.set16(0x2F6C, static_cast<std::uint16_t>(roll_seek(static_cast<std::int16_t>(ds.u16(0x2F70))) * 3));
    dirty_mark(kRollX, kRollY, kRollW, kRollH);
    if (static_cast<std::int16_t>(ds.u16(0x2F70)) >= static_cast<std::int16_t>(ds.u16(0x2F6E))) {
        sfx_play_id(0x0E);
        ds.set16(0x2F70, 0);
        roll_seek(0);
    }
}

// orig: XP01 267B:01FE room26_dialog_event(type, a, slot)
void Xp01::room26_dialog_event(std::uint16_t type, std::uint16_t a)
{
    if (type == 4 && a == 0x24) {
        layer_group_hide(0x9F);
        layer_group_show(0xF0);
        sfx_play_id(0x1D);
        sfx_play_id(0x1D);
        ds.set8(0x2BCB, 1);
    } else if (type == 7 && a == 0x1E) {
        sfx_play_id(0x1E);
        sfx_play_id(0x1E);
    }
}

} // namespace bifi::engine
