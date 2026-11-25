// Bi-Fi 2 source port – XP01 modules 2187, 23FA, 272B: rooms 6, 13 and 39, short scenes with
// sound loops (docs/modules/rooms/room06.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 2187:0005 room06_main
void Xp01::room06_main()
{
    const FarPtr hero{0x176E, ds.seg()};
    room_enter();
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A)));
    ds.set16(0x2D4A, 0x7F);
    walk_start(hero, 0x7F, 0);
    const bool done = ds.u16(0x183E) != 0;
    ds.set_ptr(0x2DAA, layer_set_frame(0xF0, -1));
    sprite_play_seq(ds.ptr(0x2DAA), done ? 2 : 0);
    sprite_play_seq(layer_set_frame(0xF1, -1), done ? 1 : 0);
    panel_lock();
    cursor_disable();
    room_show();
    ds.set16(0x200E, ds.u16(0x200C));
    ds.set16(0x200A, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x183E) != 0 && ds.u16(0x1796) == ds.u16(0x2D4A)) {
            ds.set16(0x2D4A, 0);
            ds.set8(0x1770, static_cast<std::uint8_t>(ds.u8(0x1770) | 2));
            sprite_mark_dirty(hero);
            sprite_play_seq(ds.ptr(0x2DAA), 3);
        }
        // engine sound: 1 speeds up, 2 slows down (2DB0 = pause 0…1Eh)
        const std::uint16_t mode = ds.u16(0x2DB2);
        if ((mode == 1 || mode == 2) && ds.u16(0x1CF6) > 0x32) {
            const auto v = static_cast<std::int16_t>(ds.u16(0x2DB0));
            if (mode == 1 && v < 0x1E)
                ds.set16(0x2DB0, static_cast<std::uint16_t>(v + 1));
            else if (mode == 2 && v > 0)
                ds.set16(0x2DB0, static_cast<std::uint16_t>(v - 1));
            ds.set16(0x1CF6, rnd_range(ds.u16(0x2DB0), static_cast<std::uint16_t>(ds.u16(0x2DB0) + 0x0A)));
            sfx_play_id(0x10);
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 2187:017A room06_ani_event(spr, value) – jump table 2187:028B
void Xp01::room06_ani_event(std::uint16_t value)
{
    auto stop_digi = [&] { // DMA entry 18 with 0 (docs/modules/sound.md), only with digital output
        if (ds.u16(0x02B0) != 0)
            snd_stub(0x0436, {0});
    };
    switch (value) {
    case 0x64:
        ds.set16(0x2DB2, 1);
        ds.set16(0x2DB0, 0);
        ds.set16(0x1CF6, rnd_range(0, 0x0A));
        sfx_play_id(0x10);
        break;
    case 0x65:
        ds.set16(0x2DB2, 0);
        stop_digi();
        sfx_play_id(0x11);
        break;
    case 0x66:
        sfx_play_id(0x0E);
        ds.set16(0x2DB2, 2);
        ds.set16(0x2DB0, 0x1E);
        ds.set16(0x1CF6, rnd_range(0x1E, 0x28));
        sfx_play_id(0x10);
        break;
    case 0x67:
        ds.set16(0x2DB2, 0);
        break;
    case 0x68:
        sprite_play_seq(ds.ptr(0x2DAA), 1);
        break;
    case 0x69:
        ds.set16(0x2DAE, 0);
        ds.set16(0x2DB2, 3);
        sfx_play_id(0x0F);
        break;
    case 0x6A:
        stop_digi();
        ds.set16(0x2DB2, 0);
        sfx_play_id(0x0E);
        ds.set16(0x183E, 1);
        break;
    case 0x6B:
        ds.set16(0x2DAE, 0);
        ds.set16(0x2DB2, 4);
        ds.set16(0x1CF6, rnd_range(1, 0x0A));
        sfx_play_id(0x0E);
        break;
    case 0x6C:
        ds.set16(0x2DB2, 0);
        ds.set16(0x200C, 0x27);
        ds.set16(0x200A, 0x7F);
        break;
    case 0x6D: {
        const std::uint16_t n = static_cast<std::uint16_t>(ds.u16(0x2DAE) + 1);
        ds.set16(0x2DAE, n);
        if ((n & 1) || (ds.u16(0x2DB2) == 4 && (n & 3) != 0))
            sfx_play_id(0x0F);
        break;
    }
    default:
        break;
    }
}

// orig: XP01 23FA:0008 room13_main
void Xp01::room13_main()
{
    room_enter();
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A)));
    sprite_play_seq(layer_set_frame(0xF0, -1), 0);
    panel_lock();
    cursor_disable();
    room_show();
    ds.set16(0x200E, ds.u16(0x200C));
    ds.set16(0x200A, 0);
    ds.set16(0x2EBE, 0);
    sfx_play_id(0x0F);
    room_main_loop();
}

// orig: XP01 23FA:008F room13_ani_event(spr, value)
void Xp01::room13_ani_event(std::uint16_t value)
{
    if (value == 0x64) {
        if (ds.u16(0x02B0) != 0)
            snd_stub(0x0436, {0});
        sfx_play_id(0x0E);
    } else if (value == 0x65) {
        ds.set16(0x200C, 0x1C);
        ds.set16(0x200A, 0x72);
    } else if (value == 0x66) {
        const std::uint16_t n = ds.u16(0x2EBE);
        ds.set16(0x2EBE, static_cast<std::uint16_t>(n + 1));
        if (n & 3)
            sfx_play_id(0x0F);
    }
}

// orig: XP01 272B:0009 room39_main
void Xp01::room39_main()
{
    room_enter();
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(ds.u16(0x200A)));
    sprite_play_seq(layer_set_frame(0xF0, -1), 0);
    sprite_play_seq(layer_set_frame(0xF1, -1), 0);
    ds.set16(0x2F96, 0);
    ds.set16(0x2F98, 0);
    ds.set16(0x2F92, 0);
    panel_lock();
    cursor_disable();
    room_show();
    ds.set16(0x200E, ds.u16(0x200C));
    ds.set16(0x200A, 0);
    ds.set16(0x1CF6, 0);
    sfx_play_id(0x10);
    sfx_play_id(0x0F);
    ds.set16(0x2F94, 0);
    do {
        input_get_event();
        input_process();
        if (ds.u16(0x1CF6) > 0x32) {
            const auto v = static_cast<std::int16_t>(ds.u16(0x2F96));
            if (ds.u16(0x2F98) != 0) {
                if (v > 1)
                    ds.set16(0x2F96, static_cast<std::uint16_t>(v - 2));
            } else if (v < 0x1E) {
                ds.set16(0x2F96, static_cast<std::uint16_t>(v + 1));
            }
            if (ds.u16(0x2F92) != 0)
                ds.set16(0x1CF6, rnd_range(0x23, 0x2D));
            else
                ds.set16(0x1CF6, rnd_range(ds.u16(0x2F96), static_cast<std::uint16_t>(ds.u16(0x2F96) + 0x0A)));
            sfx_play_id(0x10);
        }
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 272B:0118 room39_ani_event(spr, value) – jump table 272B:01AE
void Xp01::room39_ani_event(std::uint16_t value)
{
    switch (value) {
    case 0x64:
        ds.set16(0x2F92, 1);
        ds.set16(0x2F90, static_cast<std::uint16_t>(snd_stub(0x044A, {0x64}))); // effect volume, old value
        ds.set16(0x1CF6, 0x32);
        sfx_play_id(0x0E);
        sfx_play_id(0x0E);
        break;
    case 0x65:
        ds.set16(0x200C, 0x0D);
        ds.set16(0x200A, 0x7F);
        break;
    case 0x66: {
        if (ds.u16(0x2F92) != 0) {
            sfx_play_id(0x0F);
            sfx_play_id(0x0F);
        }
        const std::uint16_t n = static_cast<std::uint16_t>(ds.u16(0x2F94) + 1);
        ds.set16(0x2F94, n);
        if (n & 3)
            sfx_play_id(0x0F);
        break;
    }
    case 0x67:
        ds.set16(0x2F92, 0);
        sfx_play_id(0x0E);
        snd_stub(0x044A, {ds.u16(0x2F90)});
        ds.set16(0x2F98, 1);
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
