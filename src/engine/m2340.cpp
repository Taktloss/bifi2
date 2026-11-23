// Bi-Fi 2 source port – XP01 module 2340: room 10 (docs/modules/rooms/room10.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 2340:0008 room10_act – the only action (verb 0, mask 0080)
std::uint16_t Xp01::room10_act(std::uint16_t addr)
{
    if (addr != 0x0008)
        throw std::logic_error("room10_act: unknown handler");
    dlg_say(-0x0D);
    return 10;
}

// orig: XP01 2340:0018 room10_main
void Xp01::room10_main()
{
    const FarPtr hero{0x176E, ds.seg()};
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    static constexpr std::uint16_t ids[4] = {0xF4, 0xF0, 0xF2, 0xF6};
    for (int i = 0; i < 4; ++i)
        ds.set_ptr(static_cast<std::uint16_t>(0x2E60 + i * 4), room_find_layer_sprite(ids[i]));
    if (ds.u8(0x2BC0) >= 4) {
        for (std::uint16_t id : ids)
            layer_group_hide(id);
    } else {
        speaker_set(1, 0, 0xC8, 0x46);
        speaker_set(3, 0, 0x118, 0x46);
        nod_block(hero, 0x3E8);
        nod_block(hero, 0x3E9);
        dlg_say_slot1_random(0, 4, 1);
    }
    room_show();
    ds.set16(0x200A, 0);
    room_main_loop();
}

// orig: XP01 2340:012A room10_dialog_event(type, a, slot)
void Xp01::room10_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot)
{
    // per figure i = 0…3 (F4h, F0h, F2h, F6h): busy 2E42+2i, queued 2E4A+2i, sequence 2E52+2i,
    // sprite 2E60+4i; 2E5A = value of the last type-8 event, 2E5C = value last applied
    auto busy = [](int i) { return static_cast<std::uint16_t>(0x2E42 + i * 2); };
    auto queued = [](int i) { return static_cast<std::uint16_t>(0x2E4A + i * 2); };
    auto seq = [](int i) { return static_cast<std::uint16_t>(0x2E52 + i * 2); };
    auto spr = [&](int i) { return ds.ptr(static_cast<std::uint16_t>(0x2E60 + i * 4)); };
    if (slot == 0)
        return;
    const std::uint16_t v = ds.u16(0x2E5A);
    switch (type) { // jump table 2340:0381
    case 0:
        ds.set16(0x18A8, 1);
        ds.set16(0x2E5C, 0);
        for (int si = 3; si >= 0; --si) {
            ds.set16(busy(si), 0);
            ds.set16(seq(si), 0);
            sprite_play_seq(spr(si), 0);
        }
        break;
    case 8:
        ds.set16(0x2E5A, a);
        break;
    case 9:
        switch (ds.u16(0x18A8)) { // jump table 2340:0379
        case 1:
        case 4:
            if (ds.u16(0x2E5C) == v)
                break;
            for (int si = 3; si >= 0; --si) {
                ds.set16(seq(si), v);
                sprite_play_seq(spr(si), v);
            }
            ds.set16(0x2E5C, v);
            break;
        case 2:
            if (ds.u16(0x2E5C) != v) {
                for (int si = 2; si >= 0; --si)
                    if (ds.u16(queued(si)) == 0)
                        ds.set16(queued(si), v);
                ds.set16(0x2E5C, v);
            }
            for (int si = 2; si >= 0; --si) {
                if (ds.u16(queued(si)) == 0)
                    continue;
                if (ds.u16(busy(si)) == 0) {
                    ds.set16(seq(si), ds.u16(queued(si)));
                    sprite_play_seq(spr(si), ds.u16(queued(si)));
                }
                ds.set16(queued(si), ds.u16(queued(si)) != v ? v : 0);
            }
            break;
        case 3: {
            if (v == ds.u16(0x2E5C))
                break;
            // figure index v − 1 without range check (orig.)
            const auto s = static_cast<std::uint16_t>(0x2E50 + v * 2);
            ds.set16(s, 5);
            sprite_play_seq(ds.ptr(static_cast<std::uint16_t>(0x2E5C + v * 4)), 5);
            ds.set16(0x2E5C, v);
            break;
        }
        default:
            break;
        }
        break;
    case 7:
        if (ds.u16(0x18A8) == 0)
            break;
        switch (a) { // jump table 2340:0369
        case 0x0A:
            ds.set16(0x18A8, 2);
            ds.set16(seq(3), 5);
            sprite_play_seq(spr(3), 5);
            break;
        case 0x0B:
            ds.set16(0x2E5C, 0);
            ds.set16(0x18A8, 3);
            break;
        case 0x0C: ds.set16(0x18A8, 4); break;
        case 0x0D:
            ds.set16(busy(2), 1);
            sprite_play_seq(spr(2), 7);
            break;
        case 0x0E:
            ds.set16(busy(2), 1);
            sprite_play_seq(spr(2), 6);
            break;
        case 0x0F:
            ds.set16(busy(2), 0);
            ds.set16(queued(2), v);
            break;
        case 0x10:
            ds.set16(busy(1), 1);
            sprite_play_seq(spr(1), 6);
            break;
        case 0x11:
            ds.set16(busy(1), 0);
            ds.set16(queued(1), v);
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
