// Bi-Fi 2 source port – XP01 module 19B6: room entry/exit, the game frame and verb logic.
// Doc: docs/modules/frameloop.md, docs/modules/verbs.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 19B6:0004 room_enter – player sprites (slot 1, kept if loaded), room DS:200C,
// DS:1ED8 = room has dialogs (DS:2D10), DS:1ED6 = 1, ANIS binding with the saved state
// DS:2018 + 20h·room.
void Xp01::room_enter()
{
    player_load(1, -2);
    room_load();
    ds.set16(0x1ED8, ds.ptr(0x2D10).null() ? 0 : 1);
    ds.set16(0x1ED6, 1);
    ani_room_bind({static_cast<std::uint16_t>((ds.u16(0x200C) << 5) + 0x2018), ds.seg()});
}

// orig: XP01 19B6:0042 verb_state_reset (near) – verb/target state DS:2D38…2D64 cleared,
// DS:2D46 &= FE0Eh, DS:2D6E = 2.
void Xp01::verb_state_reset()
{
    for (const std::uint16_t a : {0x2D3A, 0x2D44})
        ds.set16(a, 0);
    ds.set16(0x2D46, ds.u16(0x2D46) & 0xFE0E);
    for (const std::uint16_t a : {0x2D3C, 0x2D40, 0x2D3E, 0x2D42, 0x2D38, 0x2D48, 0x2D58, 0x2D56, 0x2D5C, 0x2D5A,
                                  0x2D60, 0x2D5E, 0x2D64, 0x2D62, 0x2D50, 0x2D4E})
        ds.set16(a, 0);
    ds.set16(0x2D6E, 2);
}

// orig: XP01 19B6:00BB room_show – first picture of the room: sprites, room and panel drawn,
// then the transition (room 1: curtain + music; room 24h: none, no music; kind 2/7: curtain
// without music; kind 4: bands without music; else bands + music), input flushed, cursor
// (if DS:1ED6), music DS:2D08 (loop), lowest free memory in KB → DS:1EDC with the room in
// DS:1EDA, panel shown (unless DS:2D46 bit 1), dialogs enabled.
void Xp01::room_show()
{
    cursor_hide();
    sprites_update(0);
    room_redraw();
    panel_draw();
    bool music = true;
    const std::uint16_t room = ds.u16(0x200C);
    if (room == 1) {
        screen_curtain_in();
    } else if (room == 0x24) {
        music = false;
    } else {
        const std::uint16_t k = room_kind();
        if (k == 2 || k == 7) {
            music = false;
            screen_curtain_in();
        } else {
            if (k == 4)
                music = false;
            screen_bands_in();
        }
    }
    cursor_unfreeze();
    kbd_flush();
    input_get_event();
    input_get_event();
    if (ds.u16(0x1ED6) != 0)
        cursor_show();
    if (music)
        snd_play_music(ds.ptr(0x2D08), -1);
    const auto kb = static_cast<std::uint16_t>(tc_lxrsh(mem_max_free(), 10));
    const auto used = static_cast<std::uint16_t>(0x27F - kb - (ds.u16(0x006F) >> 6));
    if (ds.u16(0x1EDC) < used) {
        ds.set16(0x1EDC, used);
        ds.set16(0x1EDA, room);
    }
    if (!(ds.u16(0x2D46) & 2))
        panel_show(4);
    ds.set16(0x1CEA, 0);
    dlg_enable(1);
}

// orig: XP01 19B6:0202 frame_present – dialogs drawn, picture shown, dirty blocks cleared.
void Xp01::frame_present()
{
    dialog_draw();
    screen_present();
    dirty_clear_all();
}

} // namespace bifi::engine
