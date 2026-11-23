// Bi-Fi 2 source port – XP01 module 22C1: room 9 (docs/modules/rooms/room09.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 22C1:0007…0152 – action handlers of room 9
std::uint16_t Xp01::room09_act(std::uint16_t addr)
{
    // 0007…00E7: figure 88h…8Ch – first a fixed tree, then one of two at random
    auto figure = [&](std::uint16_t counter, std::int16_t first, std::uint16_t lo, std::uint16_t hi) {
        dlg_slot_end(1);
        if (ds.u8(counter) == 0) {
            dlg_say(first);
            ds.set8(counter, static_cast<std::uint8_t>(ds.u8(counter) + 1));
        } else {
            dlg_say(static_cast<std::int16_t>(rnd_range(lo, hi)));
        }
        return std::uint16_t{10};
    };
    switch (addr) {
    case 0x0007: return figure(0x2BAF, 0x07, 0x08, 0x09);
    case 0x003F: return figure(0x2BB0, 0x0A, 0x0B, 0x0C);
    case 0x0077: return figure(0x2BB1, 0x0D, 0x0E, 0x0F);
    case 0x00AF: return figure(0x2BB3, 0x10, 0x11, 0x12);
    case 0x00E7: return figure(0x2BB2, 0x13, 0x14, 0x15);
    case 0x011F: // use 13h with 80h
        dlg_say(6);
        ds.set8(0x2BAD, 1);
        return 10;
    case 0x0134: // look at 80h
        dlg_say(ds.u8(0x2BAD) == 1 ? 0x17 : 0x16);
        return 10;
    case 0x0152: // use 13h with anything
        dlg_say(-0x11);
        return 10;
    default:
        throw std::logic_error("room09_act: unknown handler");
    }
}

// orig: XP01 22C1:0162 room09_main
void Xp01::room09_main()
{
    const FarPtr target{0x0438, core::ghidra_seg(0x3446)}; // 32 RGB triples, target of the flicker
    const FarPtr cur{0x1848, ds.seg()};                       // DS:1846 = {start, count, RGB…}
    auto T = [&](int i, int c) { return b(target, i * 3 + c); };
    auto D = [&](int i, int c) { return ds.u8(static_cast<std::uint16_t>(0x1848 + i * 3 + c)); };
    auto setD = [&](int i, int c, std::uint8_t v) { ds.set8(static_cast<std::uint16_t>(0x1848 + i * 3 + c), v); };

    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    const FarPtr room_pal = ptr(ptr(ds.ptr(0x2CFC), 0x1C));
    const FarPtr room_rgb{static_cast<std::uint16_t>(room_pal.off + 2), room_pal.seg};
    const FarPtr local{0x0F00, core::kScratchSeg}; // bp-0Ch: {index, count, r, g, b}
    setb(local, 1, 1);
    mem_copy(room_rgb, target, 0x60);
    for (int i = 0x1F; i >= 0; --i) { // the static table keeps its doubled green on re-entry (orig.)
        setb(target, i * 3 + 1, static_cast<std::uint8_t>(T(i, 1) << 1));
        if (T(i, 1) > 0x3F)
            setb(target, i * 3 + 1, 0x3F);
    }
    std::uint16_t next_sound = 0x14; // si
    if (ds.u8(0x2BAD) < 1) {
        static constexpr std::uint16_t groups[5] = {0x88, 0x89, 0x8A, 0x8B, 0x8C};
        for (int k = 0; k < 5; ++k)
            ds.set_ptr(static_cast<std::uint16_t>(0x2E2A + k * 4), layer_group_show(groups[k]));
        ds.set_ptr(0x2E3E, layer_group_hide(0xF5));
        for (int k = 4; k >= 0; --k)
            sprite_play_seq(ds.ptr(static_cast<std::uint16_t>(0x2E2A + k * 4)), 0);
        if (ds.u8(0x2BAE) == 0) {
            ds.set8(0x2BBC, 1);
            dlg_say(0);
            ds.set8(0x2BAE, static_cast<std::uint8_t>(ds.u8(0x2BAE) + 1));
        } else {
            dlg_say_slot1_random(1, 5, 1);
        }
        ds.set16(0x2E0E, 0);
        pal_ramp_apply3(room_rgb, cur, 1, 1, 1, 0x20);
    } else {
        for (std::uint16_t g : {0x88, 0x89, 0x8A, 0x8B, 0x8C, 0xF5})
            layer_group_hide(g);
        ds.set16(0x2E0E, 1);
        mem_copy(target, cur, 0x60);
    }
    pal_load({0x1846, ds.seg()});
    room_show();
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x2E0E) != 0) {
            ds.set16(0x2E0E, static_cast<std::uint16_t>(ds.u16(0x2E0E) + 1));
            if (static_cast<std::int16_t>(ds.u16(0x2E0E)) > 0x28 || ds.u16(0x2E0A) != 0) {
                // one colour step towards the target (22C1:0366…0549)
                ds.set16(0x2E0E, rnd_range(1, 0x0A));
                auto c = static_cast<std::uint8_t>(rnd_range(0, 0x1F));
                for (int i = 0x1F; i >= 0; --i) {
                    if (T(i, 0) <= D(i, 0) && T(i, 2) <= D(i, 2))
                        continue;
                    if (D(c, 0) >= T(c, 0) && D(c, 2) >= T(c, 2))
                        c = static_cast<std::uint8_t>(i);
                    break;
                }
                std::uint8_t r = D(c, 0);
                if (T(c, 0) > r)
                    setD(c, 0, ++r);
                std::uint8_t bl = D(c, 2);
                if (T(c, 2) > bl)
                    setD(c, 2, ++bl);
                const std::uint8_t g = D(c, 1);
                int d = T(c, 1) - g;
                if (d > 2) {
                    d = 1;
                } else if (d < -2) {
                    d = -1;
                } else {
                    d = static_cast<std::int16_t>(rnd_range(0, 3)) - 2;
                    if (d == 0)
                        d = 2;
                }
                d += g;
                d = d < 0 ? 0 : (d > 0x3F ? 0x3F : d);
                setD(c, 1, static_cast<std::uint8_t>(d));
                setb(local, 0, c);
                setb(local, 2, r);
                setb(local, 3, static_cast<std::uint8_t>(d));
                setb(local, 4, bl);
                pal_load(local);
            }
        }
        if (ds.u16(0x2E0A) != 0 && ds.u16(0x1CF6) > next_sound) {
            sfx_play_id(0x29);
            const std::uint16_t r = rnd_range(0, 6);
            if (r <= 3) // jump table 22C1:0603, all four entries alike
                sfx_play_id(static_cast<std::uint16_t>(r + 0x25));
            const std::uint16_t extra = rnd_range(0, static_cast<std::uint16_t>(ds.u16(0x1CF6) >> 3));
            next_sound = static_cast<std::uint16_t>(ds.u16(0x1CF6) + extra + 0x14);
        }
        if (ds.u16(0x2E0C) != 0 && ds.u16(0x1CF6) > 0x190) {
            walk_stop({0x176E, ds.seg()}, 2);
            dlg_slot_resume(0);
            ds.set16(0x2E0A, 0);
            ds.set16(0x2E0C, 0);
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 22C1:060B room09_dialog_event(type, a, slot)
void Xp01::room09_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot)
{
    auto mask = [&](int si) { return std::uint16_t{ds.u8(static_cast<std::uint16_t>(0x1840 + si))}; };
    auto want = [](int si) { return static_cast<std::uint16_t>(0x2E1E + si * 2); };
    auto have = [](int si) { return static_cast<std::uint16_t>(0x2E12 + si * 2); };
    auto spr = [&](int si) { return ds.ptr(static_cast<std::uint16_t>(0x2E2A + si * 4)); };
    switch (type) { // jump table 22C1:07E4
    case 0:
        a &= 0xFFBF;
        ds.set16(0x2E10, a);
        for (int si = 5; si >= 0; --si) {
            ds.set16(want(si), (a & mask(si)) ? 1 : 0xFFFF);
            ds.set16(have(si), 0xFFFF);
        }
        break;
    case 5:
    case 6:
        for (int si = 5; si >= 0; --si) {
            if (ds.u16(0x2E10) & mask(si))
                sprite_play_seq(spr(si), 0);
            ds.set16(have(si), 0xFFFF);
            ds.set16(want(si), 0xFFFF);
        }
        ds.set16(0x2E10, 0);
        break;
    case 7:
        switch (a) { // jump table 22C1:07D8
        case 0x0A:
            inv_replace(0x13, 0x14);
            ds.set16(0x2E0A, 1);
            layer_group_show(0x80);
            ds.set16(0x2E0E, 1);
            ds.set16(0x1CF6, 0);
            break;
        case 0x0B:
            dlg_slot_pause(slot);
            ds.set16(0x2E0C, 1);
            break;
        case 0x0C:
            walk_stop({0x176E, ds.seg()}, 3);
            ds.set16(0x2E10, ds.u16(0x2E10) | 0x40);
            layer_set_frame(0xF5, -1);
            ds.set16(0x2E28, 3);
            break;
        case 0x0D: ds.set16(0x2E28, 4); break;
        case 0x0E:
            ds.set16(0x2E10, static_cast<std::uint16_t>(ds.u16(0x2E10) & ~std::uint16_t{ds.u8(0x1844)}));
            ds.set16(0x2E26, 0);
            break;
        case 0x0F:
            ds.set16(0x200C, 1);
            ds.set16(0x200A, 3);
            break;
        default:
            break;
        }
        break;
    case 8:
        for (int si = 5; si >= 0; --si) {
            if (!(ds.u16(0x2E10) & mask(si)))
                continue;
            if (static_cast<std::int16_t>(a) >= 0)
                ds.set16(want(si), b({0x0390, core::ghidra_seg(0x3446)}, si * 7 + static_cast<std::int16_t>(a)));
            else
                ds.set16(want(si), 0);
        }
        break;
    case 9:
        for (int si = 5; si >= 0; --si) {
            const std::uint16_t v = ds.u16(want(si));
            if (v != ds.u16(have(si))) {
                ds.set16(have(si), v);
                sprite_play_seq(spr(si), v);
            }
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
