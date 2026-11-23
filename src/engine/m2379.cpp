// Bi-Fi 2 source port – XP01 module 2379: room 11 (docs/modules/rooms/room11.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
// Figure i = 0…4 (layers F2h, F0h, F4h, F6h, F8h): base 2E70+2i, wanted 2E7A+2i, current 2E84+2i,
// sprite 2E96+4i.
constexpr std::uint16_t base_at(int i) { return static_cast<std::uint16_t>(0x2E70 + i * 2); }
constexpr std::uint16_t want_at(int i) { return static_cast<std::uint16_t>(0x2E7A + i * 2); }
constexpr std::uint16_t cur_at(int i) { return static_cast<std::uint16_t>(0x2E84 + i * 2); }
constexpr std::uint16_t spr_at(int i) { return static_cast<std::uint16_t>(0x2E96 + i * 4); }
} // namespace

// orig: XP01 2379:0005 room11_act – the only action (verb 0, mask 0080)
std::uint16_t Xp01::room11_act(std::uint16_t addr)
{
    if (addr != 0x0005)
        throw std::logic_error("room11_act: unknown handler");
    dlg_say(-0x0D);
    return 10;
}

// orig: XP01 2379:0015 room11_main
void Xp01::room11_main()
{
    const FarPtr hero{0x176E, ds.seg()};
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    static constexpr std::uint16_t ids[5] = {0xF2, 0xF0, 0xF4, 0xF6, 0xF8};
    for (int i = 0; i < 5; ++i)
        ds.set_ptr(spr_at(i), room_find_layer_sprite(ids[i]));
    if (ds.u8(0x2BB4) == 0) {
        for (std::uint16_t n = 0x3E8; n <= 0x3EB; ++n)
            nod_block(hero, n);
        verb_set_target(0xFA0, 3, 0);
        ds.set8(0x2BB4, 1);
        const FarPtr f = layer_set_frame(0xF9, 0);
        mem.set8(f.seg, static_cast<std::uint16_t>(f.off + 0x12), 0);
    } else {
        for (std::uint16_t g : {0xF2, 0xF0, 0xF4, 0xF6, 0xF9})
            layer_group_hide(g);
    }
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2E94) != 0 && ds.u16(0x1796) == 0xFA2) {
            ds.set16(0x2E94, 0);
            dlg_slot_resume(0);
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 2379:0175 room11_ani_event(spr, value)
void Xp01::room11_ani_event(std::uint16_t value)
{
    if (value == 0xFFFE) {
        ds.set16(0x2E92, 0);
        inv_add(0x11);
    } else if (value == 0xFFFF) {
        if (ds.u16(0x2E92) == 2)
            sprite_play_seq(ds.ptr(spr_at(0)), 6);
        ds.set16(0x2E92, 3);
        sfx_play_id(7);
        layer_group_hide(0xF9);
        dlg_set_1ec2(1);
    }
}

// orig: XP01 2379:01CE room11_dialog_event(type, a, slot)
void Xp01::room11_dialog_event(std::uint16_t type, std::uint16_t a)
{
    const FarPtr hero{0x176E, ds.seg()};
    auto apply = [&](int i, std::uint16_t v) { // cur ≠ v → cur = v, play
        if (ds.u16(cur_at(i)) == v)
            return false;
        ds.set16(cur_at(i), v);
        sprite_play_seq(ds.ptr(spr_at(i)), v);
        return true;
    };
    switch (type) { // jump table 2379:0535
    case 0:
        if (static_cast<std::int16_t>(a) > 1) {
            ds.set16(0x18AA, 1);
            ds.set16(0x2E90, 0);
            ds.set16(0x2E92, 0);
            for (int si = 4; si >= 0; --si) {
                ds.set16(base_at(si), 0);
                ds.set16(cur_at(si), 0);
                sprite_play_seq(ds.ptr(spr_at(si)), 0);
            }
            ds.set16(base_at(1), 1);
        } else {
            ds.set16(0x18AA, 0);
        }
        break;
    case 4:
        if (a == 0x0D)
            ds.set16(want_at(0), 6);
        break;
    case 5:
    case 6:
        if (ds.u16(0x18AA) == 0)
            break;
        if (ds.u16(0x2E92) != 0) {
            inv_add(0x11);
            ds.set16(0x2E92, 0);
        }
        ds.set16(0x18AA, 0);
        ds.set16(0x200C, 1);
        ds.set16(0x200A, 4);
        break;
    case 8:
        ds.set16(0x2E8E, a);
        break;
    case 9:
        switch (ds.u16(0x18AA)) {
        case 1:
        case 3: {
            const std::uint16_t idx = ds.u16(0x2E8E);
            if (idx == 1 || idx == 3 || idx == 4) {
                const auto w = static_cast<std::uint16_t>(0x2E78 + idx * 2);
                if (ds.u16(w) == 0)
                    ds.set16(w, 1);
            }
            for (int si = 3; si >= 0; --si) {
                apply(si, ds.u16(want_at(si)));
                ds.set16(want_at(si), ds.u16(base_at(si)));
            }
            break;
        }
        case 2:
            if (apply(1, ds.u16(want_at(1))))
                ds.set16(want_at(1), ds.u16(base_at(1)));
            if (ds.u16(0x2E8E) == 2) {
                ds.set16(want_at(4), 0);
                ds.set16(want_at(0), 0);
            } else {
                ds.set16(want_at(4), 1);
                ds.set16(want_at(0), 4);
            }
            apply(4, ds.u16(want_at(4)));
            if (ds.u16(want_at(0)) != ds.u16(cur_at(0))) {
                if (ds.u16(0x2E92) == 0) {
                    apply(0, ds.u16(want_at(0)));
                    ds.set16(want_at(0), 0);
                } else if (ds.u16(0x2E92) == 1) {
                    ds.set16(0x2E92, 2);
                }
            }
            apply(2, ds.u16(want_at(2)));
            break;
        default:
            break;
        }
        break;
    case 7:
        if (ds.u16(0x18AA) == 0)
            break;
        switch (a) { // jump table 2379:0517
        case 0x0A: {
            ds.set16(0x18AA, 2);
            ds.set16(base_at(1), 2);
            ds.set16(want_at(1), 2);
            ds.set16(cur_at(3), 0);
            sprite_play_seq(ds.ptr(spr_at(3)), 0);
            const FarPtr f = room_find_layer_sprite(0xF9);
            mem.set8(f.seg, static_cast<std::uint16_t>(f.off + 0x12), 1);
            sfx_play_id(5);
            break;
        }
        case 0x0B:
            ds.set16(0x18AA, 3);
            ds.set16(base_at(1), 1);
            ds.set16(want_at(1), 1);
            break;
        case 0x0C: ds.set16(want_at(1), 0); break;
        case 0x0D:
        case 0x0E:
            ds.set16(base_at(1), a == 0x0D ? 3 : 2);
            ds.set16(want_at(1), a == 0x0D ? 3 : 2);
            break;
        case 0x0F: ds.set16(want_at(0), 3); break;
        case 0x10:
            ds.set16(0x2E92, 1);
            sfx_play_id(0x1A);
            ds.set16(want_at(0), 5);
            break;
        case 0x11: case 0x12: case 0x13: case 0x14: case 0x15:
            ds.set16(want_at(2), static_cast<std::uint16_t>(a - 0x0F));
            break;
        case 0x16: {
            const FarPtr f = layer_set_frame(0xF9, 0);
            mem.set8(f.seg, static_cast<std::uint16_t>(f.off + 0x12), 0);
            sfx_play_id(6);
            ds.set16(want_at(2), 7);
            break;
        }
        case 0x17:
            walk_start(hero, 0xFA1, 1);
            break;
        case 0x18:
            walk_start(hero, 0xFA2, 0);
            dlg_slot_pause(0);
            ds.set16(0x2E94, 1);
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
