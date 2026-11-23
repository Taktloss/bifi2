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


// ---- verb machinery (docs/modules/verbs.md) ----
// DS:2D3A verb mode, 2D38 verb, 2D48 saved verb, 2D44 target state, 2D3C/2D3E object 1 (id,
// group), 2D40/2D42 object 2, 2D56/2D5A names, 2D5E/2D62 zones, 2D4A walk goal, 2D4E zone
// under the cursor last handled, 2D66 abort callback, player actor DS:176E (+28h = DS:1796).

namespace {
constexpr std::uint16_t kPlayer = 0x176E;
}

// orig: XP01 19B6:064B verb_cancel_running (near) – mode ≥ 4 with an abort callback DS:2D66:
// result of callback(arg) (0 = refuse); otherwise 1. On success: wait bits cleared, callback
// removed, verb state reset.
std::int16_t Xp01::verb_cancel_running(std::uint16_t arg)
{
    std::uint16_t si = 1;
    if (static_cast<std::int16_t>(ds.u16(0x2D3A)) >= 4 && !ds.ptr(0x2D66).null())
        si = static_cast<std::uint16_t>(far_call(ds.ptr(0x2D66), {arg}));
    if (si != 0) {
        ds.set16(0x2D46, ds.u16(0x2D46) & 0xFE0F);
        ds.set_ptr(0x2D66, {});
        verb_state_reset();
    }
    return static_cast<std::int16_t>(si);
}

// orig: XP01 19B6:068A walk_to_object (near) – walk the player to the node of zone word +10h
// (bits 15/14: 01 = node in bits 0–13; 1x = node = object id, direction bits 12–13; player
// already there: only turn). Without a zone: objects ≥ 30h are nodes themselves. 1 = walking
// started (DS:2D4A = goal), 0 = arrived/not possible (pending door goal 2D4A ≥ 7D0h restarted).
std::int16_t Xp01::walk_to_object(std::uint16_t id, FarPtr zone)
{
    const FarPtr player{kPlayer, ds.seg()};
    const auto si = static_cast<std::int16_t>(id);
    if (!zone.null()) {
        std::uint16_t di = 0;
        std::int16_t dir = -1;
        const std::uint16_t dx = w(zone, 0x10);
        const std::uint16_t t = dx & 0xC000;
        if (t == 0x4000) {
            if ((dx & 0x3FFF) != ds.u16(0x1796))
                di = dx & 0x3FFF;
        } else if (t != 0 && (dx & 0xFF) == id) {
            dir = static_cast<std::int16_t>((static_cast<std::int16_t>(dx) >> 12) & 3);
            if (ds.u16(0x1796) != id)
                di = id;
            else
                walk_stop(player, dir);
        }
        if (di == 0) {
            if (static_cast<std::int16_t>(ds.u16(0x2D4A)) >= 0x7D0)
                walk_start(player, static_cast<std::uint16_t>(ds.u16(0x2D4A) - 0x7D0), -1);
            return 0;
        }
        if (walk_start(player, di, dir) != 0) {
            ds.set16(0x2D4A, di);
            return 1;
        }
        return 0;
    }
    if (si >= 0x30) {
        if (walk_start(player, id, -1) != 0) {
            ds.set16(0x2D4A, id);
            return 1;
        }
        ds.set16(0x2D4A, 0);
    }
    return 0;
}

// Object 2 cleared, mode 3 ("with …"), status line refresh (19B6:07AF / 08F8).
void Xp01::verb_enter_second()
{
    ds.set16(0x2D3A, 3);
    ds.set16(0x2D44, 0);
    ds.set16(0x2D48, ds.u16(0x2D38));
    for (const std::uint16_t a : {0x2D40, 0x2D42, 0x2D5C, 0x2D5A, 0x2D64, 0x2D62})
        ds.set16(a, 0);
    ds.set16(0x2D6E, 1);
}

// orig: XP01 19B6:0768 verb_check_second (near) – event 8 asks whether the verb needs a second
// object: 0 → verb+1 and mode 3; −1/2 → only verb 4 ("give") tries event 2030h as verb 5
// (0 → verb 5, mode 3); other results → mode 3 with the verb unchanged. 1 = mode 3 entered.
std::int16_t Xp01::verb_check_second()
{
    const std::int16_t r = actions_dispatch(8);
    if (r == -1 || r == 2) {
        bool si = false;
        if (ds.u16(0x2D38) == 4) {
            ds.set16(0x2D38, 5);
            si = actions_dispatch(0x2030) == 0;
            ds.set16(0x2D38, 4);
        }
        if (!si)
            return 0;
        ds.set16(0x2D38, ds.u16(0x2D38) + 1);
    } else if (r == 0) {
        ds.set16(0x2D38, ds.u16(0x2D38) + 1);
    }
    verb_enter_second();
    return 1;
}

// orig: XP01 19B6:07EF verb_start_walk (near) – target state ≥ 2: event 1004h (mode 0/2) or
// 1020h (mode 3); 0 = accepted → mode 4/5/6, saved verb, state 4 → 3. Status line refresh.
void Xp01::verb_start_walk()
{
    if (static_cast<std::int16_t>(ds.u16(0x2D44)) < 2)
        return;
    std::uint16_t si = 4;
    const std::uint16_t m = ds.u16(0x2D3A);
    std::uint16_t ev = 0;
    if (m == 0) {
        ev = 0x1004;
    } else if (m == 2) {
        si = 5;
        ev = 0x1004;
    } else if (m == 3) {
        ev = 0x1020;
        si = 6;
    }
    if (ev != 0 && actions_dispatch(ev) == 0) {
        ds.set16(0x2D3A, si);
        ds.set16(0x2D48, ds.u16(0x2D38));
        if (ds.u16(0x2D44) == 4)
            ds.set16(0x2D44, 3);
    }
    ds.set16(0x2D6E, 1);
}

// orig: XP01 19B6:085E verb_apply_result (near) – action result 8…12 → wait bits DS:2D46
// 40h/80h/10h/20h/100h; anything else ends the verb.
void Xp01::verb_apply_result(std::uint16_t r)
{
    static constexpr std::uint16_t bits[] = {0x40, 0x80, 0x10, 0x20, 0x100};
    const auto i = static_cast<std::uint16_t>(r - 8);
    if (i <= 4)
        ds.set16(0x2D46, ds.u16(0x2D46) | bits[i]);
    else
        verb_state_reset();
}

// orig: XP01 19B6:08A7 verb_on_arrival (near) – the player reached the goal (or none): mode
// 4/5 → event 4 (6 = continue with a second object, 7 = keep), mode 6 → event 20h. Player
// stopped elsewhere (1796h ≠ goal, not −1): event 1080h (≠0 = verb ends) else 80h.
void Xp01::verb_on_arrival()
{
    const std::uint16_t goal = ds.u16(0x2D4A);
    if (goal != 0 && ds.u16(0x1796) != goal) {
        if (ds.u16(0x1796) == 0xFFFF)
            return;
        ds.set16(0x2D4A, 0);
        ds.set16(0x2D3A, 7);
        ds.set16(0x2D46, ds.u16(0x2D46) & 0xFE0F);
        if (actions_dispatch(0x1080) != 0) {
            verb_state_reset();
            return;
        }
        verb_apply_result(static_cast<std::uint16_t>(actions_dispatch(0x80)));
        return;
    }
    ds.set16(0x2D4A, 0);
    const std::uint16_t m = ds.u16(0x2D3A);
    if (m == 4 || m == 5) {
        ds.set16(0x2D3A, 7);
        ds.set16(0x2D46, ds.u16(0x2D46) & 0xFE0F);
        const std::int16_t r = actions_dispatch(4);
        if (r == 6)
            verb_enter_second();
        else if (r != 7)
            verb_apply_result(static_cast<std::uint16_t>(r));
    } else if (m == 6) {
        ds.set16(0x2D3A, 7);
        ds.set16(0x2D46, ds.u16(0x2D46) & 0xFE0F);
        verb_apply_result(static_cast<std::uint16_t>(actions_dispatch(0x20)));
    }
}

// orig: XP01 19B6:098D verb_poll (near) – per frame: modes 4–6 run verb_on_arrival once the
// player stands (1796h ≠ −1) and no dialog is active (arg ≤ 0); mode 7 → 8; mode 8 waits for
// the bits in DS:2D46 (10h dialog, 20h timer 2D6A, 100h flag 2D6C, 80h walking) and then
// ends the verb. Finally a pending door sprite DS:1F3A is closed once the player left it.
void Xp01::verb_poll(std::int16_t ax)
{
    const auto i = static_cast<std::uint16_t>(ds.u16(0x2D3A) - 4);
    if (i <= 2) {
        if (ds.u16(0x1796) != 0xFFFF && ax <= 0)
            verb_on_arrival();
    } else if (i == 3) {
        ds.set16(0x2D3A, 8);
    } else if (i == 4) {
        const std::uint16_t f = ds.u16(0x2D46);
        bool cancel;
        if ((f & 0x10) && ax <= 0)
            cancel = true;
        else if ((f & 0x20) && ds.u16(0x2D6A) == 0)
            cancel = true;
        else if ((f & 0x100) && ds.u16(0x2D6C) == 0)
            cancel = true;
        else if ((f & 0x80) && ds.u16(0x1796) != 0xFFFF)
            cancel = true;
        else
            cancel = (f & 0x1F0) == 0;
        if (cancel)
            verb_cancel_running(0);
    }
    const std::uint16_t door = ds.u16(0x1F3A);
    if (door != 0 && ds.u16(0x1796) != door && ds.u16(0x2D4A) != door)
        seq_pending_reset();
}

// orig: XP01 19B6:13D6 seq_pending_reset – DS:1F3A ≠ 0: layer sprite DS:1F3A to sequence 0,
// DS:1F3A = 0.
void Xp01::seq_pending_reset()
{
    if (ds.u16(0x1F3A) == 0)
        return;
    sprite_play_seq(room_find_layer_sprite(ds.u16(0x1F3A)), 0);
    ds.set16(0x1F3A, 0);
}

// orig: XP01 19B6:0A2F object_hover (near) – object under the cursor (id ≤ 0 → 7FFFh): item
// < 30h (name DS:10AA[id], group DS:05A1[id]) or zone (name +12h, group bits 8–11 of +10h).
// Mode 0: object 1, event 1 (−1/2 = no action); mode 2: object 1 with a verb, event 2;
// mode 3: object 2, event 10h. Results 2/5/7/other → state 1/4/5/3.
void Xp01::object_hover(std::uint16_t id, FarPtr zone)
{
    auto si = static_cast<std::int16_t>(id);
    if (si <= 0)
        si = 0x7FFF;
    const auto usi = static_cast<std::uint16_t>(si);
    FarPtr name;
    std::uint16_t dx;
    if (si < 0x30) {
        name = ds.ptr(static_cast<std::uint16_t>(0x10AA + usi * 4));
        dx = ds.u8(static_cast<std::uint16_t>(0x05A1 + usi));
    } else {
        if (zone.null())
            return;
        name = ptr(zone, 0x12);
        dx = static_cast<std::uint16_t>((static_cast<std::int16_t>(w(zone, 0x10)) >> 8) & 0xF);
    }
    const std::uint16_t m = ds.u16(0x2D3A);
    auto first = [&] {
        ds.set16(0x2D3C, usi);
        ds.set16(0x2D3E, dx);
        ds.set_ptr(0x2D56, name);
        ds.set_ptr(0x2D5E, zone);
    };
    auto no_first = [&] {
        ds.set16(0x2D44, 1);
        ds.set16(0x2D3E, 0);
        ds.set_ptr(0x2D56, {});
    };
    if (m == 0) {
        if (ds.u16(0x2D3C) == usi)
            return;
        first();
        const std::int16_t r = actions_dispatch(1);
        if (r == -1 || r == 2)
            no_first();
        else
            ds.set16(0x2D44, 2);
    } else if (m == 2) {
        if (ds.u16(0x2D44) == 4 && ds.u16(0x2D3C) != usi) {
            ds.set16(0x2D44, 0);
            ds.set16(0x2D38, ds.u16(0x2D48));
        }
        if (ds.u16(0x2D3C) == usi)
            return;
        first();
        ds.set16(0x2D48, ds.u16(0x2D38));
        const std::int16_t r = actions_dispatch(2);
        if (r == 2)
            no_first();
        else
            ds.set16(0x2D44, r == 5 ? 4 : r == 7 ? 5 : 3);
    } else if (m == 3) {
        if (ds.u16(0x2D3C) == usi && usi != 0x7FFF && ds.u16(0x2D40) != usi) {
            ds.set16(0x2D40, usi);
            ds.set16(0x2D44, 1);
            ds.set16(0x2D42, 0);
            ds.set_ptr(0x2D5A, {});
            ds.set_ptr(0x2D62, {});
            ds.set16(0x2D6E, 1);
        }
        const std::uint16_t s = ds.u16(0x2D44);
        if ((s == 4 || s == 5) && ds.u16(0x2D40) != usi) {
            ds.set16(0x2D44, 0);
            ds.set16(0x2D38, ds.u16(0x2D48));
        }
        if (ds.u16(0x2D40) == usi)
            return;
        ds.set16(0x2D40, usi);
        ds.set16(0x2D42, dx);
        ds.set_ptr(0x2D5A, name);
        ds.set_ptr(0x2D62, zone);
        ds.set16(0x2D48, ds.u16(0x2D38));
        const std::int16_t r = actions_dispatch(0x10);
        if (r == 2) {
            ds.set16(0x2D44, 1);
            ds.set16(0x2D42, 0);
            ds.set_ptr(0x2D5A, {});
        } else {
            ds.set16(0x2D44, r == 5 ? 4 : r == 7 ? 5 : 3);
        }
    } else {
        return;
    }
    ds.set16(0x2D6E, 1);
}

// orig: XP01 19B6:0C7A object_select (near) – click on an object: while a verb runs (modes
// 4–8) the same object toggles back to choosing (4 → 0, 5 → 2, 6 → 3), another one cancels
// the running verb (callback arg 1, mode 8: 2) and hovers it; mode 7 ignores clicks. In modes
// 0/2/3 the hover is updated and, with a usable target (state ≥ 2), the verb starts: second
// object check, walk, and verb_on_arrival if no walk is needed.
void Xp01::object_select(std::uint16_t id, FarPtr zone)
{
    auto si = static_cast<std::int16_t>(id);
    if (si <= 0)
        si = 0x7FFF;
    const auto usi = static_cast<std::uint16_t>(si);
    const auto i = static_cast<std::uint16_t>(ds.u16(0x2D3A) - 4);
    if (i <= 4) {
        std::uint16_t arg = 1;
        if (i == 3)
            return;
        if (i < 3) {
            static constexpr std::uint16_t cmp[] = {0x2D3C, 0x2D3C, 0x2D40};
            static constexpr std::uint16_t back[] = {0, 2, 3};
            if (usi == ds.u16(cmp[i])) {
                ds.set16(0x2D3A, back[i]);
                ds.set16(0x2D6E, 1);
                return;
            }
        } else {
            arg = 2;
        }
        if (verb_cancel_running(arg) == 0)
            return;
        object_hover(usi, zone);
        return;
    }
    object_hover(usi, zone);
    if (si >= 0x30 && zone.null())
        return;
    const std::uint16_t m = ds.u16(0x2D3A);
    const std::uint16_t s = ds.u16(0x2D44);
    if (m == 0 || m == 2) {
        if (s == 0 || s == 1)
            return;
        if (verb_check_second() == 0)
            verb_start_walk();
        if (walk_to_object(ds.u16(0x2D3C), ds.ptr(0x2D5E)) != 0)
            return;
        verb_on_arrival();
    } else if (m == 3) {
        if (s == 0 || s == 1)
            return;
        verb_start_walk();
        if (walk_to_object(ds.u16(0x2D40), ds.ptr(0x2D62)) != 0)
            return;
        verb_on_arrival();
    }
}

// orig: XP01 19B6:0DB0 room_exit_index (near) – exit id → 1 + index in the room's exit list
// 3181:(room·44h + 9 …+18h); 0 = not an exit (or id 0).
std::uint16_t Xp01::room_exit_index(std::uint16_t id)
{
    if (id == 0)
        return 0;
    for (std::uint16_t dx = 0; dx < 0x10; ++dx)
        if (room_exit_id(dx) == id)
            return static_cast<std::uint16_t>(dx + 1);
    return 0;
}

std::uint8_t Xp01::room_exit_id(std::uint16_t i) const
{
    const auto bx = static_cast<std::uint16_t>(ds.u16(0x200C) * 0x44 + i);
    return mem.u8(core::ghidra_seg(0x3181), static_cast<std::uint16_t>(bx + 9));
}

// orig: XP01 19B6:0DE4 zone_find_by_id (near) – active zone (+4 bit 0) of the room MBX
// DS:2D04 whose word +10h & 80FFh equals id | 8000h (zones 2Eh bytes, count +6).
FarPtr Xp01::zone_find_by_id(std::uint16_t id)
{
    const FarPtr hdr = ds.ptr(0x2D04);
    if (hdr.null())
        return {};
    const std::uint16_t cx = id | 0x8000;
    std::uint16_t si = w(hdr, 6);
    FarPtr p = ptr(hdr, 0);
    while (si-- != 0) {
        if ((w(p, 4) & 1) && (w(p, 0x10) & 0x80FF) == cx)
            return p;
        p.off = static_cast<std::uint16_t>(p.off + 0x2E);
    }
    return {};
}

// orig: XP01 19B6:0E40 zone_next_nonexit (near) – first active object zone (+10h bit 15,
// +4 bit 0) from p along the list (+0) that is not an exit.
FarPtr Xp01::zone_next_nonexit(FarPtr p)
{
    while (!p.null()) {
        if ((w(p, 0x10) & 0x8000) && (w(p, 4) & 1) && room_exit_index(w(p, 0x10) & 0xFF) == 0)
            return p;
        p = ptr(p, 0);
    }
    return {};
}

// orig: XP01 19B6:0E8E cursor_next_zone (near) – Tab: cursor to the centre of the next object
// zone after the one under the cursor; from an exit (or at the end) on to the next exits of
// the room, then the first object zone (list DS:0496), then the first exit.
void Xp01::cursor_next_zone()
{
    FarPtr p = ds.ptr(0x19B8);
    std::uint16_t si = 0;
    std::uint16_t di = 0xFFFF;
    if (!p.null() && (w(p, 0x10) & 0x8000)) {
        si = room_exit_index(w(p, 0x10) & 0xFF);
        if (si == 0) {
            p = zone_next_nonexit(ptr(p, 0));
            if (!p.null())
                di = w(p, 0x10) & 0xFF;
        }
    }
    if (di == 0xFFFF) {
        p = {};
        while (si < 0x10) {
            p = zone_find_by_id(room_exit_id(si++));
            if (!p.null())
                break;
        }
        if (p.null()) {
            p = zone_next_nonexit(ds.ptr(0x0496));
            if (p.null()) {
                si = 0;
                do
                    p = zone_find_by_id(room_exit_id(si++));
                while (p.null() && si < 0x10);
            }
        }
    }
    if (!p.null())
        cursor_set_pos(static_cast<std::int16_t>(w(p, 8) + (w(p, 0x0C) >> 1)),
                       static_cast<std::int16_t>(w(p, 0x0A) + (w(p, 0x0E) >> 1)));
}

// orig: XP01 19B6:17D4 panel_lock – DS:2D46 |= 2, panel_mode_set(4).
void Xp01::panel_lock()
{
    ds.set16(0x2D46, ds.u16(0x2D46) | 2);
    panel_mode_set(4);
}

// orig: XP01 19B6:1826 cursor_disable – DS:1ED6 = 0, cursor_hide, cursor_unfreeze.
void Xp01::cursor_disable()
{
    ds.set16(0x1ED6, 0);
    cursor_hide();
    cursor_unfreeze();
}

// orig: XP01 19B6:17E2 panel_unlock – DS:2D46 &= ~2, panel_show(4).
void Xp01::panel_unlock()
{
    ds.set16(0x2D46, ds.u16(0x2D46) & 0xFFFD);
    panel_show(4);
}

// orig: XP01 19B6:0465 action_escape – abort callback installed by Esc (DS:2D66): arg ≠ 0 → 0
// (refused). Ends dialog slot 0. Skippable action (DS:2D46 bit 3) outside room 24h: global
// tree ~4Bh is said, wait for it (bit 4), callback removed, panel unlocked, 0. Otherwise
// (not skippable: options menu 1C5E:0436 first): verb reset, panel unlocked unless the game
// ends (DS:200A), 1.
std::uint16_t Xp01::action_escape(std::uint16_t arg)
{
    if (arg != 0)
        return 0;
    dlg_slot_end(0);
    if (ds.u16(0x2D46) & 8) {
        if (ds.u16(0x200E) != 0x24) {
            dlg_say(static_cast<std::int16_t>(-0x4C));
            ds.set16(0x2D46, (ds.u16(0x2D46) & 0xFE0F) | 0x10);
            ds.set_ptr(0x2D66, {});
            panel_unlock();
            return 0;
        }
    } else {
        far_call({0x0436, core::ghidra_seg(0x1C5E)}, {}); // options_menu, not ported yet
    }
    verb_state_reset();
    if (ds.u16(0x200A) == 0)
        panel_unlock();
    return 1;
}

// orig: XP01 19B6:0FB3 input_process – one input step: dialog input, verb_poll, then panel
// buttons (verbs, > 100h) or objects, keys (Esc, Tab, debug keys) and clicks on zones, and
// finally the hover update for zones/inventory. 1 = game ends (DS:200A) or panel locked.
std::int16_t Xp01::input_process()
{
    timer_watchdog();
    const std::int16_t di = dlg_input();
    verb_poll(di);
    if (ds.u16(0x200A) != 0)
        return 1;
    if (ds.u16(0x2D46) & 2) {
        if ((ds.u16(0x1F38) & 1) && ds.u16(0x19A6) == 0xFFFF && ds.u16(0x19AA) == 0x303)
            panel_unlock();
        return 1;
    }
    auto si = static_cast<std::int16_t>(panel_hit());
    if (si > 0) {
        ds.set_ptr(0x2D4E, {});
        ds.set16(0x2D6E, 1);
        if (si <= 0x100) {
            object_select(static_cast<std::uint16_t>(si), {});
            return 0;
        }
        const auto verb = static_cast<std::uint16_t>(si & 0xFF);
        auto choose = [&] { // 1042
            ds.set16(0x2D48, verb);
            ds.set16(0x2D38, verb);
            ds.set16(0x2D44, 0);
            ds.set16(0x2D3C, 0);
            ds.set16(0x2D3E, 0);
        };
        auto running = [&](std::uint16_t arg) { // 106F/107E → 108B
            if (verb_cancel_running(arg) == 0)
                return;
            ds.set16(0x2D3A, 1);
            ds.set16(0x2D48, verb);
            ds.set16(0x2D38, verb);
        };
        switch (ds.u16(0x2D3A)) {
        case 0: case 1: case 3:
            ds.set16(0x2D3A, 2);
            choose();
            break;
        case 2:
            if (ds.u16(0x2D38) != verb) {
                choose();
            } else {
                ds.set16(0x2D3A, 1);
                ds.set16(0x2D44, 0);
                ds.set16(0x2D3C, 0);
                ds.set16(0x2D3E, 0);
            }
            break;
        case 4: case 5: case 6:
            running(1);
            break;
        case 8:
            running(2);
            break;
        default:
            break;
        }
        return 0;
    }
    const auto ev = static_cast<std::uint16_t>(ds.u16(0x19A6) + 1);
    if (ev == 0) {
        static constexpr std::uint16_t keys[] = {0x100, 0x105, 0x302, 0x30A, 0x401, 0x402};
        const std::uint16_t key = ds.u16(0x19AA);
        int k = 0;
        while (k < 6 && keys[k] != key)
            ++k;
        switch (k) {
        case 0: // Esc: cancel, then a running action becomes abortable via action_escape
            if (verb_cancel_running(1) != 0) {
                panel_lock();
                ds.set16(0x2D38, 0x0E);
                ds.set_ptr(0x2D66, {0x0465, core::ghidra_seg(0x19B6)});
                ds.set16(0x2D6E, 3);
                ds.set16(0x2D46, ds.u16(0x2D46) & 0xFE0F);
                ds.set16(0x2D3A, 7);
                if (ds.u16(0x1796) == 0xFFFF)
                    ds.set16(0x2D46, ds.u16(0x2D46) | 0x80);
            }
            break;
        case 1:
            cursor_next_zone();
            break;
        case 2:
            if ((ds.u16(0x1F38) & 1) && far_call({0x04CA, core::ghidra_seg(0x19B6)}, {}) != 0) // debug_room_select, not ported yet
                return 0;
            break;
        case 3:
            if (ds.u16(0x1F38) & 1) {
                ds.set16(0x200A, 0xFFFF);
                ds.set16(0x200C, 0xFFFE);
            }
            break;
        case 4: // 0DA7: timer_set_base_rate(−1), not ported yet
            far_call({0x166D, core::ghidra_seg(0x29C8)}, {0xFFFF});
            break;
        case 5:
            if (ds.u16(0x1F38) & 4)
                for (std::uint16_t i = 1; i < 0x30; ++i)
                    inv_add(i);
            break;
        default:
            break;
        }
    } else if (ev >= 6 && ev <= 8) {
        const FarPtr z = ds.ptr(0x19B8);
        if (!z.null() && (w(z, 0x10) & 0x8000))
            object_select(w(z, 0x10) & 0xFF, z);
    }
    if (di > 0)
        return 0;
    const FarPtr cur = ds.ptr(0x19B8);
    if (ds.ptr(0x2D4E) == cur)
        return 0;
    si = static_cast<std::int16_t>(inv_hit());
    if (si == -1)
        return 0;
    if (si != 0) {
        if (di != 0)
            dlg_slot_end(0);
        ds.set_ptr(0x2D4E, cur);
        if (si >= 0) {
            object_hover(static_cast<std::uint16_t>(si), {});
            return 0;
        }
        si = static_cast<std::int16_t>(~si);
        if (si >= 0x0F || ds.u16(0x2D38) == static_cast<std::uint16_t>(si) ||
            static_cast<std::int16_t>(ds.u16(0x2D3A)) >= 2)
            return 0;
        verb_state_reset();
        ds.set16(0x2D38, static_cast<std::uint16_t>(si));
        ds.set16(0x2D3A, 1);
        ds.set16(0x2D6E, 1);
        return 0;
    }
    if (ds.u16(0x2D3A) == 1)
        verb_state_reset();
    const FarPtr p = ds.ptr(0x19B8);
    if (!p.null() && (w(p, 0x10) & 0x8000)) {
        const FarPtr text = ptr(p, 0x16);
        if (p == ds.ptr(0x2D4E))
            return 0;
        ds.set_ptr(0x2D4E, p);
        if (!text.null()) {
            if (dlg_show_text(text, 0, 0, 0, 0, 0) == 0)
                ds.set_ptr(0x2D4E, {});
        } else if (di < 0) {
            dlg_slot_end(0);
        }
        object_hover(w(p, 0x10) & 0xFF, p);
        return 0;
    }
    if (di != 0)
        dlg_slot_end(0);
    if (static_cast<std::int16_t>(ds.u16(0x2D3A)) <= 1)
        verb_state_reset();
    if (ds.ptr(0x2D4E) == p)
        return 0;
    ds.set_ptr(0x2D4E, p);
    if (ds.u16(0x2D44) == 4) {
        ds.set16(0x2D44, 0);
        ds.set16(0x2D38, ds.u16(0x2D48));
        ds.set16(0x2D6E, 1);
    }
    const std::uint16_t m = ds.u16(0x2D3A);
    if (m == 0 || m == 2) {
        if (ds.u16(0x2D3C) == 0)
            return 0;
        ds.set16(0x2D3C, 0);
        ds.set16(0x2D3E, 0);
        ds.set16(0x2D6E, 1);
        ds.set_ptr(0x2D56, {});
    } else if (m == 3) {
        if (ds.u16(0x2D40) == 0)
            return 0;
        ds.set16(0x2D40, 0);
        ds.set16(0x2D42, 0);
        ds.set16(0x2D6E, 1);
    } else {
        return 0;
    }
    ds.set_ptr(0x2D5A, {});
    return 0;
}

} // namespace bifi::engine

namespace bifi::engine {

// orig: XP01 19B6:186C room_dialog_event(type, a, b) – global pre-processing of dialog events
// 4…8 (docs/modules/dialog_events.md), then always the room handler DS:1ECE(type, a, b).
std::uint16_t Xp01::room_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t b)
{
    const FarPtr player{0x176E, ds.seg()};
    auto walk_stop_cur = [&] { walk_stop(player, static_cast<std::int16_t>(ds.u16(0x1ECA))); };
    switch (type) {
    case 4:
        if (a == 0x0A)
            inv_remove(9);
        else if (a == 0x0B)
            inv_add(0x0A);
        else if (a == 0x0C)
            inv_remove(0x0A);
        break;
    case 5:
    case 6:
        if (b == 0 && ds.u16(0x1ECC) != 0 && ds.u8(0x1780) == 0x0A) {
            walk_stop_cur();
            ds.set16(0x1ECC, 0);
        }
        break;
    case 8:
        if (b == 0 && ds.u16(0x1ECC) == 2 && ds.u8(0x1780) == 0x0A) {
            if (ds.u16(0x1796) != 0xFFFF)
                walk_stop_cur();
            ds.set16(0x1ECC, 0);
        }
        break;
    case 7:
        if (a >= 0x32 && a <= 0x3B) {
            static constexpr std::uint16_t sfx[10] = {5, 6, 7, 8, 9, 10, 12, 11, 13, 14};
            sfx_play_id(sfx[a - 0x32]);
        } else if (a >= 0x5A && a <= 0x5D) {
            const auto dir = static_cast<std::uint16_t>(a - 0x5A);
            if (ds.u16(0x1796) != 0xFFFF) {
                ds.set16(0x1ECA, dir);
                walk_stop(player, static_cast<std::int16_t>(dir));
            } else {
                ds.set16(0x179C, dir);
                ds.set16(0x1ECA, dir);
            }
            ds.set16(0x1ECC, 0);
        } else if (a >= 0x5E && a <= 0x63) {
            const bool far_nodes = a >= 0x62;
            if (ds.u16(0x1796) != 0xFFFF && (ds.u8(0x1780) == 0 || ds.u8(0x1780) == 0x0A) &&
                walk_to_node(static_cast<std::int16_t>(a - (far_nodes ? 0x62 : 0x5E))) != 0) {
                ds.set16(0x1ECC, far_nodes ? 2 : 1);
                const auto div = static_cast<std::int16_t>(ds.u8(0x1783) + 1);
                ds.set16(0x1ECA, static_cast<std::uint16_t>(static_cast<std::int16_t>(ds.u16(0x179A)) / div));
            }
        }
        break;
    default:
        break;
    }
    return static_cast<std::uint16_t>(far_call(ds.ptr(0x1ECE), {type, a, b})); // AX of the room handler
}

} // namespace bifi::engine

namespace bifi::engine {

// orig: XP01 19B6:1A75 room_ani_event(spr, value) – ANI opcode 17: global sounds/dialog
// control for values 1…9 (sprite id spr+13h: doors 72h…7Bh), clears DS:2D6C when equal, then
// always the room handler DS:1ED2(spr, value). See docs/modules/anim.md.
std::uint16_t Xp01::room_ani_event(FarPtr spr, std::uint16_t value)
{
    auto door_sound = [&] { // 1ADC
        const std::uint8_t id = b(spr, 0x13);
        if (id == 0x72 || id == 0x73)
            sfx_play_id(0x11);
        else if (id == 0x7B)
            sfx_play_id(0x12);
    };
    const auto t = static_cast<std::uint16_t>(b(spr, 0x13) - 0x72); // 0…9 = ids 72h…7Bh
    switch (value) {
    case 1: dlg_set_1ec2(value); break;
    case 2: door_sound(); break;
    case 3: // 1AFE, table 1B98
        if (t == 0 || t == 1) {
            sfx_play_id(0x11);
            sfx_play_id(0x14);
        } else if (t == 7) {
            sfx_play_id(0x18);
            sfx_play_id(0x0E);
        } else if (t == 9) {
            sfx_play_id(0x12);
        }
        break;
    case 5: dlg_slot_pause(0); break;
    case 6: dlg_slot_resume(0); break;
    case 8: // 1AAA, table 1BAC; falls through into case 2 (1ADC)
        if (t == 7) {
            sfx_play_id(0x1F);
        } else {
            if (t == 0 || t == 1)
                sfx_play_id(0x10);
            else if (t == 9)
                sfx_play_id(0x12);
            sfx_play_id(3);
        }
        door_sound();
        break;
    case 9: // 1B30, table 1B84
        if (t != 7) {
            if (t == 0)
                sfx_play_id(0x11);
            if (t == 0 || t == 1)
                sfx_play_id(0x10);
            else if (t == 9)
                sfx_play_id(0x12);
            sfx_play_id(4);
        }
        break;
    default:
        break;
    }
    if (value == ds.u16(0x2D6C))
        ds.set16(0x2D6C, 0);
    return static_cast<std::uint16_t>(far_call(ds.ptr(0x1ED2), {spr.off, spr.seg, value}));
}

} // namespace bifi::engine
