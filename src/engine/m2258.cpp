// Bi-Fi 2 source port – XP01 module 2258: room 8 (docs/modules/rooms/room08.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
// Sprites of groups F1h…F4h at 2DEA + 4i, sequence tables (far ptr, 3446:03xx) at 2DFA + 4i,
// sequences wanted/current at 2DE0 + 2i / 2DD8 + 2i.
constexpr std::uint16_t spr_at(int i) { return static_cast<std::uint16_t>(0x2DEA + i * 4); }
constexpr std::uint16_t tab_at(int i) { return static_cast<std::uint16_t>(0x2DFA + i * 4); }
constexpr std::uint16_t want_at(int i) { return static_cast<std::uint16_t>(0x2DE0 + i * 2); }
constexpr std::uint16_t cur_at(int i) { return static_cast<std::uint16_t>(0x2DD8 + i * 2); }
} // namespace

// orig: XP01 2258:0005 room08_main
void Xp01::room08_main()
{
    const std::uint16_t dseg = core::ghidra_seg(0x3446);
    auto show_all = [&] {
        for (int si = 3; si >= 0; --si) {
            ds.set_ptr(spr_at(si), layer_group_show(static_cast<std::uint16_t>(0xF1 + si)));
            sprite_play_seq(ds.ptr(spr_at(si)), 0);
        }
    };
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    if (ds.u8(0x2BA8) < 3) {
        panel_lock();
        ds.set_ptr(tab_at(0), {0x0360, dseg});
        dlg_say_next({0x2BA9, ds.seg()}, {0, 1, 2, 0xFFFF});
        ds.set_ptr(spr_at(0), layer_group_show(0xF1));
        sprite_play_seq(ds.ptr(spr_at(0)), 0);
    } else {
        switch (ds.u8(0x2BAC)) {
        case 0:
            panel_lock();
            ds.set_ptr(tab_at(0), {0x0360, dseg});
            show_all();
            dlg_say_next({0x2BAA, ds.seg()}, {6, 7, 8, 0xFFFF});
            ds.set8(0x2BAB, 1);
            break;
        case 1:
            panel_lock();
            ds.set_ptr(tab_at(0), {0x0360, dseg});
            show_all();
            if (inv_has(0x1D)) {
                const FarPtr p = layer_set_frame(0xF5, -1);
                const std::uint16_t v = mem.u16(p.seg, static_cast<std::uint16_t>(p.off + 0x0C));
                for (int si = 6; si >= 0; --si) {
                    const FarPtr q = layer_set_frame(static_cast<std::uint16_t>(0xC8 + si), -1);
                    if (q.off != 0 || q.seg != 0) {
                        mem.set16(q.seg, static_cast<std::uint16_t>(q.off + 0x0A), v);
                        mem.set16(q.seg, static_cast<std::uint16_t>(q.off + 0x0C), v);
                    }
                }
                dlg_say(ds.u8(0x2BAB) == 0 ? 0x0D : 0x0E);
                ds.set8(0x2BAC, 2);
            } else if (ds.u8(0x2BAB) == 0) {
                dlg_say(9);
                ds.set8(0x2BAB, 2);
            } else {
                dlg_say_next({0x2BAB, ds.seg()}, {9, 0x0A, 0x0B, 0x0C, 0xFFFF});
            }
            break;
        case 2:
            for (int si = 3; si >= 0; --si) {
                ds.set_ptr(tab_at(si), {});
                layer_group_hide(static_cast<std::uint16_t>(0xF1 + si));
            }
            break;
        default:
            break;
        }
    }
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2DE8) != 0 && static_cast<std::int16_t>(ds.u16(0x1796)) > 0) {
            dlg_slot_resume(0);
            ds.set16(0x2DE8, 0);
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 2258:0252 room08_ani_event(spr, value)
void Xp01::room08_ani_event(std::uint16_t value)
{
    auto countdown = [&] { // ax = 2DD6--; ax > 0 → not yet
        const auto v = static_cast<std::int16_t>(ds.u16(0x2DD6));
        ds.set16(0x2DD6, static_cast<std::uint16_t>(v - 1));
        return v > 0;
    };
    switch (value) {
    case 0x64:
        sfx_play_id(static_cast<std::uint16_t>(rnd_range(0, 2) + 0x20));
        break;
    case 0x65: {
        const std::uint16_t r = rnd_range(0, 4);
        sfx_play_id(r == 0 || r == 1 ? 0x23 : static_cast<std::uint16_t>(rnd_range(0, 3) + 0x20));
        if (countdown())
            break;
        ds.set16(0x2DD6, 7);
        sprite_play_seq(room_find_layer_sprite(0xF5), 1);
        for (int si = 6; si >= 0; --si)
            sprite_play_seq(room_find_layer_sprite(static_cast<std::uint16_t>(0xC8 + si)), 1);
        sfx_play_id(0x15);
        sfx_play_id(0x15);
        layer_group_show(0xF6);
        ds.set16(cur_at(0), 6);
        sprite_play_seq(ds.ptr(spr_at(0)), 6);
        ds.set_ptr(tab_at(0), {0x0366, core::ghidra_seg(0x3446)});
        break;
    }
    case 0x66:
        if (countdown())
            break;
        cursor_show();
        dlg_say(5);
        break;
    default:
        break;
    }
}

// orig: XP01 2258:035E room08_dialog_event(type, a, slot)
void Xp01::room08_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot)
{
    const std::uint16_t dseg = core::ghidra_seg(0x3446);
    const FarPtr hero{0x176E, ds.seg()};
    auto has_tab = [&](int si) { const FarPtr t = ds.ptr(tab_at(si)); return t.off != 0 || t.seg != 0; };
    switch (type) { // jump table 2258:0683
    case 0:
        if (a & 0x1C) {
            ds.set_ptr(tab_at(1), {static_cast<std::uint16_t>(ds.u16(0x1796) == 0xF0 ? 0x0372 : 0x036C), dseg});
            ds.set_ptr(tab_at(2), {0x0378, dseg});
            ds.set_ptr(tab_at(3), {0x037E, dseg});
            for (int si = 3; si >= 1; --si) {
                ds.set16(want_at(si), 0);
                ds.set16(cur_at(si), 0);
                sprite_play_seq(ds.ptr(spr_at(si)), 0);
            }
        } else {
            for (int si = 3; si >= 1; --si)
                ds.set_ptr(tab_at(si), {});
        }
        if (!(a & 2)) {
            ds.set_ptr(tab_at(0), {});
        } else {
            const std::uint16_t v = b(ds.ptr(tab_at(0)));
            ds.set16(want_at(0), v);
            ds.set16(cur_at(0), v);
        }
        break;
    case 5:
    case 6:
        for (int si = 3; si >= 0; --si) {
            if (has_tab(si)) {
                sprite_play_seq(ds.ptr(spr_at(si)), b(ds.ptr(tab_at(si))));
                ds.set_ptr(tab_at(si), {});
            }
            ds.set16(want_at(si), 0xFFFF);
            ds.set16(cur_at(si), 0xFFFF);
        }
        ds.set16(want_at(0), 0xFFFF);
        ds.set16(cur_at(0), 0xFFFF);
        if (ds.u16(0x2DD4) != 0) {
            cursor_disable();
            ds.set16(0x2DD6, 7);
            walk_stop(hero, 3);
            for (int si = 3; si >= 0; --si)
                sprite_play_seq(ds.ptr(spr_at(si)), 0);
            sprite_play_seq(room_find_layer_sprite(0xF5), 0);
            for (int si = 6; si >= 0; --si)
                sprite_play_seq(room_find_layer_sprite(static_cast<std::uint16_t>(0xC8 + si)), 0);
            ds.set16(0x2DD4, 0);
        }
        break;
    case 8:
        for (int si = 3; si >= 0; --si)
            if (has_tab(si))
                ds.set16(want_at(si), b(ds.ptr(tab_at(si)), static_cast<std::int16_t>(a) + 1));
        break;
    case 9:
        for (int si = 3; si >= 0; --si) {
            if (has_tab(si) && ds.u16(cur_at(si)) != ds.u16(want_at(si))) {
                ds.set16(cur_at(si), ds.u16(want_at(si)));
                sprite_play_seq(ds.ptr(spr_at(si)), ds.u16(want_at(si)));
            }
        }
        break;
    case 7:
        switch (a) { // jump table 2258:0667
        case 0x0A: exit_walk_start(0x6F); break;
        case 0x0B:
            ds.set16(0x200A, 2);
            ds.set16(0x200C, 1);
            break;
        case 0x0C:
            ds.set16(0x2D4A, 0xF0);
            walk_start(hero, 0xF0, 1);
            break;
        case 0x0D:
            ds.set16(0x2D4A, 0xF1);
            walk_start(hero, 0xF1, 3);
            break;
        case 0x0E:
            ds.set16(0x2D4A, 0xFA0);
            walk_start(hero, 0xFA0, 1);
            break;
        case 0x0F:
        case 0x10:
        case 0x11:
            dlg_slot_pause(slot);
            ds.set16(0x2DE8, a == 0x0F ? 0xF0 : a == 0x10 ? 0xF1 : 0xFA0);
            break;
        case 0x12:
            layer_group_show(0x1D);
            inv_remove(0x1D);
            break;
        case 0x13: ds.set16(0x2DD4, 1); break;
        case 0x14: ds.set16(0x2DE2, 7); break;
        case 0x15: ds.set16(0x2DE2, 6); break;
        case 0x16: ds.set16(0x2DE0, 0x0C); break;
        case 0x17: ds.set16(0x2DE4, 6); break;
        default: break;
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
