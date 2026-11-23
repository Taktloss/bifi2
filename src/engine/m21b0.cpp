// Bi-Fi 2 source port – XP01 module 21B0: room 7 (docs/modules/rooms/room07.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 21B0:000F…0208 – action handlers of room 7
std::uint16_t Xp01::room07_act(std::uint16_t addr)
{
    auto rnd_say = [&](std::int16_t lo, std::int16_t hi) {
        dlg_say(static_cast<std::int16_t>(rnd_range(static_cast<std::uint16_t>(lo), static_cast<std::uint16_t>(hi))));
    };
    switch (addr) {
    case 0x000F: // use 14h with 87h
        dlg_say(0x0C);
        inv_replace(0x14, 0x2C);
        sfx_play_id(0x25);
        sfx_play_id(0x26);
        sfx_play_id(0x27);
        break;
    case 0x0043: // use 2Ch with 87h
        dlg_say(0x0D);
        inv_remove(ds.u16(0x2D3C));
        sfx_play_id(0x25);
        sfx_play_id(0x26);
        sfx_play_id(0x27);
        inv_add(0x14);
        break;
    case 0x007D: // use 2Ch with F0h
        if (inv_has(0x1B)) {
            dlg_say(0x12);
            inv_remove(0x2C);
            inv_remove(0x2D);
            inv_remove(0x2E);
            inv_add(0x14);
            sfx_play_id(0x25);
            sfx_play_id(0x26);
            sfx_play_id(0x27);
            sfx_play_id(0x28);
        } else {
            dlg_say(0x0E);
            inv_remove(0x2C);
            inv_remove(0x2D);
            inv_add(0x2E);
        }
        break;
    case 0x00FA: // use 29h with 87h
        dlg_say(0x0F);
        sfx_play_id(0x28);
        sfx_play_id(0x27);
        inv_remove(0x29);
        inv_add(0x2A);
        break;
    case 0x012A: // use 2Ah with 87h
        dlg_say(0x10);
        sfx_play_id(0x0A);
        inv_add(0x29);
        inv_remove(0x2A);
        break;
    case 0x0152: // use 2Ah with F0h
        dlg_say(0x11);
        inv_add(0x29);
        inv_remove(0x2A);
        break;
    case 0x0172: // use 2Eh with 1Ah
        dlg_say(9);
        inv_remove(0x1A);
        inv_add(0x1B);
        break;
    case 0x0192: dlg_say(0x0A); break;     // use 2Eh with 1Bh
    case 0x01A2: rnd_say(-0x33, -0x32); break; // use F0h with anything
    case 0x01BD: dlg_say(-0x18); break;    // use 2Ah with anything
    case 0x01CD: dlg_say(-0x17); break;    // use 29h with anything
    case 0x01DD: dlg_say(-0x19); break;    // use 2Ch with anything
    case 0x01ED: rnd_say(-0x20, -0x1E); break; // use 14h with anything
    case 0x0208: rnd_say(-0x25, -0x23); break; // use 1Ah with anything
    default:
        throw std::logic_error("room07_act: unknown handler");
    }
    return 10;
}

// orig: XP01 21B0:0223 room07_main
void Xp01::room07_main()
{
    const FarPtr hero{0x176E, ds.seg()};
    auto node = [&](FarPtr p) { return mem.u16(p.seg, static_cast<std::uint16_t>(p.off + 0x28)); };
    ds.set16(0x2DD2, 0);
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    switch (ds.u8(0x2BA6)) { // jump table 21B0:065A (values 3…6)
    case 3:
        panel_lock();
        ds.set_ptr(0x2DC2, layer_group_show(0xF3));
        ds.set_ptr(0x2DC6, layer_group_show(0x98));
        ds.set_ptr(0x2DCA, layer_group_show(0x94));
        layer_group_show(0xF6);
        if (inv_has(0x18) || inv_has(0x17)) {
            ds.set16(0x2DD2, 3);
            ds.set16(0x2D4A, 0xFA0);
            walk_start(hero, 0xFA0, 0);
        } else {
            ds.set16(0x2DD2, 2);
            dlg_say(2);
        }
        break;
    case 4:
        panel_lock();
        for (std::uint16_t g : {0xF3, 0x98, 0x94, 0xF6})
            layer_group_hide(g);
        ds.set_ptr(0x2DBE, layer_set_frame(0xF1, -1));
        ds.set8(0x2BA6, 5);
        dlg_say(0x0B);
        break;
    case 5:
        sprite_play_seq(layer_set_frame(0xF1, -1), 1);
        sprite_play_seq(layer_group_show(0xF0), 0);
        break;
    case 6:
        sprite_play_seq(layer_set_frame(0xF1, -1), 1);
        layer_group_hide(0xF0);
        break;
    default:
        panel_lock();
        ds.set16(0x2DD2, 1);
        dlg_say_next_obj(0xFA1, 1, {0x2BA3, ds.seg()}, {0, 1, 0xFFFF});
        ds.set_ptr(0x2DC2, layer_group_show(0xF3));
        ds.set_ptr(0x2DC6, layer_group_hide(0x98));
        ds.set_ptr(0x2DCA, layer_group_hide(0x94));
        layer_group_hide(0xF6);
        if (ds.u8(0x2BBE) == 0)
            ds.set8(0x2BBE, 1);
        break;
    }
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        const FarPtr fig = ds.ptr(0x2DBA);
        switch (ds.u16(0x2DD2)) { // jump table 21B0:0642 (values 3…14)
        case 3:
            if (ds.u16(0x1796) == 0xFA0) {
                ds.set_ptr(0x2DBA, room_find_object(0xF2));
                speaker_set_object2(0, 0, ds.ptr(0x2DBA));
                actor_place_on_graph(ds.ptr(0x2DBA), 1, 0xBB8, 0);
                if (inv_has(0x18)) {
                    ds.set16(0x2DD0, 1);
                    inv_remove(0x18);
                    ds.set16(0x2DD2, ds.u8(0x2BA7) == 0 ? 6 : 8);
                } else if (inv_has(0x17)) {
                    ds.set16(0x2DD0, 0);
                    inv_remove(0x17);
                    ds.set16(0x2DD2, 4);
                }
                walk_start(ds.ptr(0x2DBA), 0xBB9, 2);
            }
            break;
        case 4:
            if (node(fig) == 0xBB9) {
                ds.set16(0x2DD2, 5);
                dlg_say_next({0x2BA4, ds.seg()}, {3, 8, 0xFFFF});
            }
            break;
        case 6:
            if (node(fig) == 0xBB9) {
                ds.set16(0x2DD2, 7);
                dlg_say_next({0x2BA5, ds.seg()}, {4, 5, 6, 0xFFFF});
            }
            break;
        case 8:
            if (node(fig) == 0xBB9) {
                ds.set16(0x2DD2, 9);
                dlg_say(7);
            }
            break;
        case 10:
            if (node(fig) == 0xBBA) {
                ds.set16(0x2DD2, 0x0B);
                dlg_slot_resume(0);
            }
            break;
        case 13:
            if (node(fig) == 0xBB8) {
                speaker_set_object2(0, 0, hero);
                actor_detach(ds.ptr(0x2DBA));
                inv_add(ds.u16(0x2DD0) != 0 ? 0x18 : 0x17);
                exit_walk_start(0x6E);
                ds.set16(0x2DD2, 0x0E);
            }
            break;
        default:
            break;
        }
        if (ds.u16(0x2DCE) == 0x1F) {
            if (ds.u16(0x1CF6) > 0x1E) {
                sfx_play_id(0x25);
                const std::uint16_t r = rnd_range(0, 5);
                if (r <= 2)
                    sfx_play_id(static_cast<std::uint16_t>(r + 0x26));
                ds.set16(0x1CF6, rnd_range(0, 0x0A));
            }
        } else if (ds.u16(0x2DCE) == 0x10) {
            if (ds.u16(0x1CF6) > 0x14) {
                sfx_play_id(0x22);
                ds.set16(0x1CF6, rnd_range(0, 0x0A));
            }
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    if (inv_has(0x2E)) {
        inv_remove(0x2E);
        inv_add(0x2D);
    }
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 21B0:0662 room07_ani_event(spr, value)
void Xp01::room07_ani_event(std::uint16_t value)
{
    if (value == 0x64) {
        sfx_play_id(0x22);
        sfx_play_id(0x23);
        sprite_play_seq(layer_set_frame(0xF0, -1), 1);
        ds.set16(0x2DCE, 0);
    } else if (value == 0x66) {
        sfx_play_id(0x25);
        panel_unlock();
    }
}

// orig: XP01 21B0:06B4 room07_dialog_event(type, a, slot)
void Xp01::room07_dialog_event(std::uint16_t type, std::uint16_t a)
{
    auto group = [&](int i) { return ds.ptr(static_cast<std::uint16_t>(0x2DC2 + i * 4)); }; // F3h, 98h, 94h
    auto all_groups = [&](std::uint16_t seq) {
        for (int di = static_cast<std::int16_t>(ds.u16(0x2DB4)); di-- != 0;)
            sprite_play_seq(group(di), seq);
    };
    const std::uint16_t state = ds.u16(0x2DD2);
    switch (type) { // jump table 21B0:0A71
    case 0: {
        ds.set16(0x2DB8, 0xFFFF);
        ds.set16(0x2DB6, 0xFFFF);
        ds.set16(0x2DB4, 0);
        // jump table 21B0:0A57 over 2DD2 = 1…13: who joins the conversation
        static constexpr std::uint16_t roles[13] = {4, 0, 0, 0x14, 0x16, 0x14, 0x16, 0x14, 0x16, 0x14, 0x29, 0x29, 0x14};
        const std::uint16_t di = (state >= 1 && state <= 13) ? roles[state - 1] : 0;
        if (di & 1)
            walk_stop(ds.ptr(0x2DBA), 3);
        else if (di & 2)
            walk_stop(ds.ptr(0x2DBA), 2);
        if (di & 4) {
            sprite_play_seq(group(0), 0);
            ds.set16(0x2DB4, 1);
        } else if (di & 8) {
            sprite_play_seq(group(0), 4);
            ds.set16(0x2DB4, 1);
        }
        if (di & 0x10) {
            sprite_play_seq(group(1), 0);
            sprite_play_seq(group(2), 0);
            ds.set16(0x2DB4, 3);
        } else if (di & 0x20) {
            sprite_play_seq(group(1), 4);
            sprite_play_seq(group(2), 4);
            ds.set16(0x2DB4, 3);
        }
        break;
    }
    case 5:
    case 6:
        ds.set16(0x2DB4, 0);
        if (ds.u16(0x2DCE) == 0x1F)
            ds.set16(0x2DCE, 0);
        break;
    case 9: {
        std::uint16_t si = static_cast<std::int16_t>(a) < 0 ? 0 : a;
        auto try_fig = [&](std::uint16_t seq) {
            if (sprite_play_seq_any(ds.ptr(0x2DBA), seq) != 0)
                ds.set16(0x2DB6, si);
        };
        auto groups_to = [&](std::uint16_t seq) {
            if (ds.u16(0x2DB8) == seq)
                return;
            ds.set16(0x2DB8, seq);
            all_groups(seq);
        };
        switch (state) { // jump table 21B0:0A3D
        case 1: case 2: case 4: case 5: case 6: case 7: case 8: case 13:
            groups_to(si);
            break;
        case 9:
            if (ds.u16(0x2DB6) != si)
                try_fig(si);
            groups_to(si);
            break;
        case 10:
            groups_to(4);
            break;
        case 11:
            if (ds.u16(0x2DB6) != si)
                try_fig(si == 0 ? 4 : 5);
            groups_to(4);
            break;
        case 12:
            if (si == 0) {
                si = 4;
                if (ds.u16(0x2DB6) != 4)
                    try_fig(4);
            } else if (ds.u16(0x2DB6) != 5) {
                try_fig(5); // stores si, not 5 (orig.)
            }
            groups_to(si);
            break;
        default:
            break;
        }
        break;
    }
    case 7:
        switch (a) { // jump table 21B0:0A11
        case 0x0A: exit_walk_start(0x6E); break;
        case 0x0B:
            walk_start(ds.ptr(0x2DBA), 0xBB8, 0);
            ds.set16(0x2DD2, 0x0D);
            break;
        case 0x0C:
            inv_add(0x18);
            ds.set8(0x2BA6, 4);
            ds.set16(0x200C, 1);
            ds.set16(0x200A, 1);
            break;
        case 0x0D:
            walk_start(ds.ptr(0x2DBA), 0xBBA, 3);
            dlg_slot_pause(0);
            ds.set16(0x2DD2, 0x0A);
            break;
        case 0x0E:
            ds.set16(0x2DB8, 0xFFFF);
            ds.set16(0x2DD2, 0x0B);
            break;
        case 0x0F: ds.set16(0x2DD2, 0x0C); break;
        case 0x10:
            ds.set16(0x2DD2, 0x0F);
            ds.set16(0x2DCE, 0x10);
            ds.set16(0x1CF6, 0);
            sprite_play_seq(ds.ptr(0x2DBE), 0);
            sfx_play_id(0x22);
            break;
        case 0x1E:
            sfx_play_id(0x25);
            sfx_play_id(0x23);
            sfx_play_id(0x23);
            layer_group_hide(0xF0);
            ds.set8(0x2BA6, 6);
            break;
        case 0x1F:
            sfx_play_id(0x25);
            ds.set16(0x2DCE, 0x1F);
            ds.set16(0x1CF6, 0);
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
