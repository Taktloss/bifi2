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

// orig: XP01 19B6:018E room_leave – cursor off, verbs reset, both dialog slots ended, panel
// mode 4, one more frame; except for room kinds 2/4/7: music faded (2000), random transition
// rnd_range(1, 6) and music stopped.
void Xp01::room_leave()
{
    cursor_hide();
    verb_state_reset();
    dlg_slot_end(0);
    dlg_slot_end(1);
    panel_mode_set(4);
    game_frame();
    const std::uint16_t k = room_kind();
    if (k == 2 || k == 4 || k == 7)
        return;
    snd_fade_music(0x7D0);
    room_transition(rnd_range(1, 6));
    snd_stop_music();
}

// orig: XP01 19B6:01E9 game_frame – dt = DS:1CEA (the timer may count on meanwhile, only dt is
// subtracted), world_update, room and panel drawn, then frame_present (falls through to 0202).
void Xp01::game_frame()
{
    const std::uint16_t dt = ds.u16(0x1CEA);
    ds.set16(0x1CEA, static_cast<std::uint16_t>(ds.u16(0x1CEA) - dt));
    world_update(static_cast<std::int16_t>(dt));
    room_redraw();
    panel_draw();
    frame_present();
}

// orig: XP01 19B6:0212 room_setup(room, arg) – takes over the room table entry 3181:(room·44h
// + 7): actions (+34h), speakers 1–10 from the layer sprite / object ids +22h…+2Bh, dialog and
// ANI hooks (+38h/+3Ch, default 19B6:1BD2), room hook +40h, panel. arg > 0: entry at node/
// object arg (sprites 6Eh…7Bh are doors etc., see docs/modules/rooms.md), arg = −1: player
// halts, otherwise player to node 7Fh or the default node +02.
void Xp01::room_setup(std::uint16_t room, std::int16_t arg)
{
    const FarPtr player{0x176E, ds.seg()};
    const std::uint16_t seg19b6 = core::ghidra_seg(0x19B6);
    mem_set({0x2D38, ds.seg()}, 0, 0x38);
    ds.set16(0x2D6E, 0x0A);
    ds.set16(0x1F3A, 0);
    const FarPtr rt{static_cast<std::uint16_t>(room * 0x44 + 7), core::ghidra_seg(0x3181)};
    actions_set_room(ptr(rt, 0x34));
    if (ds.u16(0x1ED8) != 0)
        speaker_set_object2(0, 0, player);
    for (std::uint16_t di = 0; di < 10;) {
        const std::uint8_t id = b(rt, 0x22 + di);
        ++di;
        if (id == 0) {
            speaker_set_kind(di, 0);
            continue;
        }
        const FarPtr spr = room_find_layer_sprite(id);
        speaker_set_object(di, 0, spr);
        if (!(spr.off | spr.seg))
            speaker_set_object2(di, 0, room_find_object(id));
    }
    auto hook = [&](int off, std::uint16_t dst) {
        const FarPtr f = ptr(rt, off);
        ds.set_ptr(dst, (f.off | f.seg) ? f : FarPtr{0x1BD2, seg19b6});
    };
    hook(0x38, 0x1ECE);
    hook(0x3C, 0x1ED2);
    dlg_set_event_callback({0x186C, seg19b6});
    ds.set_ptr(0x2D1C, ptr(rt, 0x40));
    ds.set_ptr(0x1F3E, {0x1A75, seg19b6});
    panel_init();
    panel_mode_set(4);
    if (arg > 0) {
        const auto si = static_cast<std::uint16_t>(arg);
        const FarPtr spr = room_find_layer_sprite(si);
        if ((spr.off | spr.seg) && arg >= 0x6E) {
            bool set_frame = false, remember = false;
            if (arg <= 0x77)
                set_frame = remember = b(spr) == 4;
            else if (arg == 0x78 || arg == 0x7B)
                set_frame = remember = true;
            else if (arg == 0x79)
                set_frame = true;
            if (remember)
                ds.set16(0x1F3A, si);
            if (set_frame)
                layer_set_frame(si, -1);
            sprite_mark_dirty(spr);
        }
        if (ds.u16(0x1ED8) != 0) {
            if (walk_to(player, static_cast<std::uint16_t>(si + 0x7D0), -1) != 0) {
                ds.set16(0x2D4A, si);
                walk_start(player, si, -1);
            } else {
                walk_to(player, si, -1);
            }
        }
    } else if (arg == -1) {
        if (ds.u16(0x1ED8) != 0)
            actor_halt(player);
    } else if (ds.u16(0x1ED8) != 0) {
        if (walk_to(player, 0x7F, -2) == 0)
            walk_to(player, b(rt, 2), -1);
    }
    dlg_init(ds.u16(0x1ED8));
}

// orig: XP01 19B6:13FA status_line_build (near) – status line text from verb, mode and the two
// object names (format table DS:116A, colour codes 9/0Dh), or the room name in the debug mode
// DS:1F38 & 20h; then DS:2D6E = 0. The sprintf buffer (stack bp-70h in the original) is
// scratch 9F00:0D00 here; panel_text copies it.
void Xp01::status_line_build()
{
    const FarPtr buf{0x0D00, core::kScratchSeg};
    std::uint16_t bx = 0, si = 9, cx = 9;
    switch (ds.u16(0x2D3A)) { // table 19B6:1576
    case 0:
        if (ds.u16(0x2D44) != 0) {
            bx = 9;
            si = 9;
        }
        break;
    case 2:
        bx = 0xD;
        si = 9;
        break;
    case 3:
        bx = 0xD;
        si = 0xD;
        break;
    case 4: case 5: case 6: case 7: case 8:
        bx = si = cx = 0xD;
        break;
    default: // 1 and > 8
        bx = 9;
        si = 9;
        break;
    }
    std::uint16_t align = 1;
    if (bx != 0 && ds.u16(0x2D38) != 0) {
        FarPtr p1 = ds.ptr(0x2D56), p2 = ds.ptr(0x2D5A);
        if (!(p1.off | p1.seg))
            p1 = {0x05D1, ds.seg()};
        if (!(p2.off | p2.seg))
            p2 = {0x05D1, ds.seg()};
        if (ds.u16(0x2D44) == 5) {
            std::swap(p1, p2);
            std::swap(si, cx);
        }
        const std::uint16_t args[] = {bx, si, p1.off, p1.seg, bx, cx, p2.off, p2.seg, bx};
        tc_sprintf(buf, ds.ptr(0x116A + (ds.u16(0x2D38) << 2)), args);
        panel_text(buf, 1);
    } else if ((ds.u16(0x1F38) & 0x20) && ds.u16(0x200E) == ds.u16(0x200C)) {
        const std::uint16_t room = ds.u16(0x200E);
        FarPtr name = ptr({static_cast<std::uint16_t>(room * 0x44 + 0x37), core::ghidra_seg(0x3181)});
        if (!(name.off | name.seg))
            name = {static_cast<std::uint16_t>(static_cast<std::int16_t>(room) >= 0x28 ? 0x05FC : 0x05D1), ds.seg()};
        const std::uint16_t args[] = {name.off, name.seg, room};
        tc_sprintf(buf, {0x0606, ds.seg()}, args);
        align = 2;
        panel_text(buf, align);
    } else {
        panel_text({0x05D9, ds.seg()}, 1);
    }
    ds.set16(0x2D6E, 0);
}

// orig: XP01 19B6:1588 world_update – status line after the request counter DS:2D6E passed 2
// (not while DS:2D46 & 5), then dialogs, walking, sprites and the wait counter DS:2D6A.
std::int16_t Xp01::world_update(std::int16_t dt)
{
    const std::uint16_t req = ds.u16(0x2D6E);
    if (req != 0 && !(ds.u16(0x2D46) & 5)) {
        ds.set16(0x2D6E, static_cast<std::uint16_t>(req + 1));
        if (static_cast<std::int16_t>(req) > 2)
            status_line_build();
    }
    dialog_update(dt);
    walk_update(dt);
    sprites_update(dt);
    if (ds.u16(0x2D46) & 0x20) {
        const std::int32_t v = ds.i16(0x2D6A) - dt; // jg after sub: exact difference > 0
        ds.set16(0x2D6A, static_cast<std::uint16_t>(v > 0 ? v : 0));
    }
    return 0;
}

} // namespace bifi::engine
