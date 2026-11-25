// Bi-Fi 2 source port – XP01 module 207A: room 1, intermission between the scenes
// (docs/modules/rooms/room01.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 207A:0008 room01_cb – walk callback DS:2D66: ends the room after the dialog
std::uint16_t Xp01::room01_cb(std::uint16_t arg)
{
    if (arg != 0)
        return 0;
    ds.set16(0x200A, 0x7F);
    return 1;
}

// orig: XP01 207A:0020 room01_main
void Xp01::room01_main()
{
    const auto entry = static_cast<std::int16_t>(ds.u16(0x200A));
    if (entry < 0 || entry >= 9) {
        ds.set16(0x200C, 0xFFFE);
        return;
    }
    auto spr = [&](int i) { return ds.ptr(static_cast<std::uint16_t>(0x2D72 + i * 4)); };
    room_enter();
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), entry);
    static constexpr std::uint16_t ids[4] = {0xF2, 0xEA, 0xEE, 0xE6};
    for (int i = 0; i < 4; ++i)
        ds.set_ptr(static_cast<std::uint16_t>(0x2D72 + i * 4), room_find_layer_sprite(ids[i]));
    for (int si = 3; si >= 0; --si) {
        sprite_play_seq(spr(si), static_cast<std::uint16_t>(si ^ 2));
        speaker_set(static_cast<std::uint16_t>(si), 0, 0xA0, 0x50);
    }
    panel_lock();
    dlg_say(entry);
    cursor_disable();
    room_show();
    panel_lock();
    ds.set16(0x2D3A, 7);
    ds.set16(0x2D46, 0x13);
    ds.set_ptr(0x2D66, {0x0008, core::ghidra_seg(0x207A)});
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ds.set16(0x200C, ds.u16(static_cast<std::uint16_t>(0x182C + entry * 2))); // next room per entry
    ds.set16(0x200E, 1);
    if (ds.u16(0x200C) != 0xFFFF) {
        room_leave();
        room_unload();
        return;
    }
    // last intermission: end of the game
    for (int si = 3; si >= 0; --si)
        sprite_play_seq(spr(si), static_cast<std::uint16_t>(si ^ 2));
    panel_hide(1);
    snd_fade_music(0x7D0);
    ds.set16(0x1CF6, 0);
    do {
        game_frame();
        cpu_spin(); // port: virtual CPU time – nothing left to draw, so no retrace wait passes time
    } while (ds.u16(0x1CF6) < 0xC8);
    snd_stop_music();
    room_unload();
    snd_stub(0x044A, {0x50}); // DMA entry 22: effect volume (docs/modules/sound.md)
    outro_play();
}

// orig: XP01 207A:01AA room01_dialog_event(type, a, slot)
void Xp01::room01_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot)
{
    if (type == 0) {
        ds.set16(0x2D70, 0xFFFF);
    } else if (type == 9 && a != ds.u16(0x2D70)) {
        dlg_slot_pause(slot);
        for (int di = 3; di >= 0; --di)
            sprite_play_seq(ds.ptr(static_cast<std::uint16_t>(0x2D72 + di * 4)), a);
        ds.set16(0x2D70, a);
    }
}

} // namespace bifi::engine
