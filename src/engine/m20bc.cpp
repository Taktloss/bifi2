// Bi-Fi 2 source port – XP01 module 20BC: room 4 "Pforte" (docs/modules/rooms/room04.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"
#include "engine/framereplay.h"

namespace bifi::engine {

namespace {
constexpr std::uint16_t kEnd = 0xFFFF; // list end of dlg_say_next
} // namespace

// orig: XP01 19B6:15DB dlg_say_next(counter, tree0, …, −1) – says tree[*counter] and counts on
// up to the last one; more than 17 entries or a tree > 32h: fatal DS:0615.
std::uint16_t Xp01::dlg_say_next(FarPtr counter, const std::vector<std::uint16_t>& trees)
{
    int si = 0;
    while (trees.at(static_cast<std::size_t>(si)) != kEnd) {
        if (si > 0x10 || trees[static_cast<std::size_t>(si)] > 0x32)
            fatal_exit(0x0615);
        ++si;
    }
    int idx;
    if (b(counter) < si - 1) {
        idx = b(counter);
        setb(counter, 0, static_cast<std::uint8_t>(b(counter) + 1));
    } else {
        idx = si - 1;
    }
    return dlg_say(static_cast<std::int16_t>(trees.at(static_cast<std::size_t>(idx))));
}

// orig: XP01 19B6:16C4 verb_set_target(obj, dir, tree) – "talk to obj" set up as if chosen by the
// player (verb 3, target in 2D3C), walk towards obj, then say the tree.
std::uint16_t Xp01::verb_set_target(std::int16_t obj, std::int16_t dir, std::int16_t tree)
{
    std::int16_t cx = 0;
    if (obj < 0x100) {
        if (obj >= 0x30) {
            if (ds.u16(0x2D04) != 0 || ds.u16(0x2D06) != 0) {
                const std::uint16_t key = static_cast<std::uint16_t>(obj) | 0x8000;
                const FarPtr list = ds.ptr(0x2D04);
                std::uint16_t di = w(list, 6);
                FarPtr e = ptr(list, 0);
                while (di-- != 0) {
                    if ((w(e, 0x10) & 0x80FF) == key) {
                        ds.set16(0x2D56, w(e, 0x12));
                        ds.set16(0x2D58, w(e, 0x14));
                        cx = obj;
                        ds.set_ptr(0x2D5E, e);
                        break;
                    }
                    e.off = static_cast<std::uint16_t>(e.off + 0x2E);
                }
                ds.set16(0x2D46, ds.u16(0x2D46) & 0xFFFE);
            }
        } else if (obj > 0) {
            const auto o = static_cast<std::uint16_t>(0x10AA + obj * 4);
            ds.set16(0x2D56, ds.u16(o));
            ds.set16(0x2D58, ds.u16(o + 2));
            cx = obj;
        }
        if (cx > 0) {
            ds.set16(0x2D3C, static_cast<std::uint16_t>(cx));
            ds.set16(0x2D44, 3);
            ds.set16(0x2D46, ds.u16(0x2D46) & 0xFFFE);
        } else {
            ds.set16(0x2D44, 0);
            ds.set16(0x2D46, ds.u16(0x2D46) | 0xFFFE); // sic: OR with FFFE, not 1
            ds.set16(0x2D3C, 0);
            ds.set16(0x2D58, 0);
            ds.set16(0x2D56, 0);
        }
        ds.set16(0x2D3A, 7);
        ds.set16(0x2D38, 3);
        ds.set16(0x2D46, static_cast<std::uint16_t>((ds.u16(0x2D46) & 0xFE0F) | 0x10));
        ds.set16(0x2D6E, 1);
    }
    if (walk_start({0x176E, ds.seg()}, static_cast<std::uint16_t>(obj), dir) != 0)
        ds.set16(0x2D4A, static_cast<std::uint16_t>(obj));
    return dlg_say(tree);
}

// orig: XP01 19B6:164D dlg_say_next_obj(obj, dir, counter, tree0, …, −1) – like dlg_say_next,
// output through verb_set_target.
std::uint16_t Xp01::dlg_say_next_obj(std::int16_t obj, std::int16_t dir, FarPtr counter,
                                     const std::vector<std::uint16_t>& trees)
{
    int si = 0;
    while (trees.at(static_cast<std::size_t>(si)) != kEnd) {
        if (si > 0x10 || trees[static_cast<std::size_t>(si)] > 0x32)
            fatal_exit(0x0615);
        ++si;
    }
    int idx;
    if (b(counter) < si) {
        idx = b(counter);
        setb(counter, 0, static_cast<std::uint8_t>(b(counter) + 1));
    } else {
        idx = si - 1;
    }
    return verb_set_target(obj, dir, static_cast<std::int16_t>(trees.at(static_cast<std::size_t>(idx))));
}

// orig: XP01 20BC:000E room04_act_v3_o166 – talk to B
std::uint16_t Xp01::room04_act_000E()
{
    const FarPtr cnt{0x2BD1, ds.seg()};
    switch (ds.u8(0x2BD1)) {
    case 0: case 1: case 2:
        dlg_say_next(cnt, {0x11, 0x12, 0x13, kEnd});
        break;
    case 3: case 5: case 6: case 7:
        dlg_say_next(cnt, {0x11, 0x12, 0x13, 0x14, 0x1A, 0x15, 0x16, 0x17, kEnd});
        break;
    case 4: case 9:
        dlg_say(0x1A);
        break;
    case 8:
        if (inv_has(0x29))
            dlg_say(0x18);
        else if (inv_has(0x2A))
            dlg_say(0x19);
        break;
    default:
        break;
    }
    return 10;
}

// orig: XP01 20BC:009B/00AB/0144/0162 – fixed reactions
std::uint16_t Xp01::room04_act_simple(std::uint16_t addr)
{
    switch (addr) {
    case 0x009B: dlg_say(0x1B); return 10;
    case 0x00AB: dlg_say(ds.u8(0x2B99) < 2 ? 0x0D : 0x0E); return 10;
    case 0x0144: dlg_say(ds.u8(0x2B99) < 2 ? 0x0F : 0x10); return 10;
    case 0x0162:
        ds.set16(0x2D48, 9);
        ds.set16(0x2D38, 9);
        return 6;
    default: throw std::logic_error("room04_act_simple: unknown handler");
    }
}

// orig: XP01 20BC:00C9 room04_act_v3_o129 – talk to A
std::uint16_t Xp01::room04_act_00C9()
{
    if (ds.u8(0x2B99) >= 2) {
        dlg_say(0x0B);
    } else if (ds.u8(0x2B9A) > 5 || ds.u8(0x2B98) == 1) {
        dlg_say(static_cast<std::int16_t>(rnd_range(6, 8)));
    } else {
        ds.set8(0x2B98, 1);
        dlg_say_next({0x2B9A, ds.seg()}, {0, 1, 2, 3, 4, 5, 6, kEnd});
    }
    return 10;
}

// orig: XP01 20BC:0120 room04_act_v9_o21_o129 – give item 15h to A
std::uint16_t Xp01::room04_act_0120()
{
    if (ds.u8(0x2B99) < 1)
        dlg_say(9);
    dlg_say_queued(0x0A);
    ds.set8(0x2B99, 2);
    return 10;
}

// orig: XP01 20BC:0173 room04_act_v4_std – use: an item one has becomes "give"
std::uint16_t Xp01::room04_act_0173()
{
    if (!inv_has(ds.u16(0x2D3C)))
        return 0;
    ds.set16(0x2D48, 9);
    ds.set16(0x2D38, 9);
    return 6;
}

// orig: XP01 20BC:0196 room04_main
void Xp01::room04_main()
{
    room_enter();
    const std::uint16_t entry = ds.u16(0x200A);
    ds.set16(0x200E, ds.u16(0x200C));
    room_setup(ds.u16(0x200C), static_cast<std::int16_t>(entry));
    ds.set8(0x2B98, 0);
    const FarPtr a = room_find_layer_sprite(0x81);
    ds.set_ptr(0x2D90, a);
    if (ds.u8(0x2B99) < 2) {
        sprite_set_frame(a, 5);
        sprite_play_seq(a, 0);
    } else {
        sprite_set_frame(ds.ptr(0x2D90), 0x12);
        sprite_play_seq(ds.ptr(0x2D90), 1);
    }
    const FarPtr g = layer_group_show(0xA6);
    ds.set_ptr(0x2D8C, g);
    const std::uint8_t s = ds.u8(0x2BD1);
    if (s <= 3) {
        sprite_play_seq(g, 1);
        if (inv_has(0x21))
            ds.set8(0x2BD1, 3);
    } else if (s <= 8) {
        if (s == 4)
            ds.set8(0x2BD1, 5);
        sprite_play_seq(ds.ptr(0x2D8C), 2);
        if (inv_has(0x2A) || inv_has(0x29))
            ds.set8(0x2BD1, 8);
    } else {
        sprite_play_seq(ds.ptr(0x2D8C), 0);
    }
    room_show();
    ds.set16(0x200A, 0);
    if (ds.u8(0x2B9A) == 0) {
        ds.set16(0x2D4A, 0x81);
        walk_start({0x176E, ds.seg()}, 0x81, 0);
        ds.set16(0x2D3A, 7);
        ds.set16(0x2D46, 0x10);
        room04_act_00C9();
    }
    room_main_loop();
}

// Common end of the room handlers (e.g. 20BC:02C3…02F6): input/frame loop until the room
// changes, then save the animation state, room_leave, room_unload.
void Xp01::room_main_loop()
{
    do {
        input_get_event();
        input_process();
        game_frame();
    } while (ds.u16(0x200A) == 0);
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    room_leave();
    room_unload();
}

// orig: XP01 20BC:02F7 room04_ani_event(spr, value)
void Xp01::room04_ani_event(std::uint16_t value)
{
    if (value == 100)
        sfx_play_id(0x0E);
}

// orig: XP01 20BC:030C room04_dialog_event(type, a, slot)
void Xp01::room04_dialog_event(std::uint16_t type, std::uint16_t a)
{
    const auto dx = static_cast<std::int16_t>(a);
    if (replay)
        replay->trace("room04_dialog_event", type, a, 0);
    auto seq_a = [&](std::uint16_t seq) { sprite_play_seq(ds.ptr(0x2D90), seq); };
    auto seq_b = [&](std::uint16_t seq) { sprite_play_seq(ds.ptr(0x2D8C), seq); };
    // 2BD1 → sequence of B: tables 20BC:0589 (end) and 0575 (line start), same values
    auto b_seq = [&](std::uint8_t v) -> int { return v > 9 ? -1 : v <= 3 ? 1 : (v == 4 || v == 9) ? 0 : 2; };
    switch (type) {
    case 0:
        ds.set16(0x2D88, a & 4);
        ds.set16(0x2D84, 0xFFFF);
        ds.set16(0x2D86, 0xFFFF);
        break;
    case 5:
    case 6:
        if (ds.u16(0x2D8A) != 0)
            seq_a(ds.u8(0x2B99) < 2 ? 3 : 4);
        ds.set16(0x2D8A, 0);
        if (ds.u16(0x2D88) != 0) {
            if (const int q = b_seq(ds.u8(0x2BD1)); q >= 0)
                seq_b(static_cast<std::uint16_t>(q));
        }
        ds.set16(0x2D88, 0);
        break;
    case 8:
        if (ds.u16(0x2D8A) != 0)
            ds.set16(0x2D84, dx > 0 ? 5 : 6);
        if (ds.u16(0x2D88) != 0) {
            if (const int q = b_seq(ds.u8(0x2BD1)); q >= 0)
                ds.set16(0x2D84, static_cast<std::uint16_t>(q));
            if (dx > 1)
                ds.set16(0x2D84, static_cast<std::uint16_t>(ds.u16(0x2D84) + 3));
        }
        break;
    case 9:
        if (ds.u16(0x2D8A) != 0 && ds.u16(0x2D86) != ds.u16(0x2D84)) {
            ds.set16(0x2D86, ds.u16(0x2D84));
            seq_a(ds.u16(0x2D84));
        }
        if (ds.u16(0x2D88) != 0 && ds.u16(0x2D86) != ds.u16(0x2D84)) {
            ds.set16(0x2D86, ds.u16(0x2D84));
            seq_b(ds.u16(0x2D84));
        }
        break;
    case 7:
        if (a == 5) {
            ds.set16(0x2D84, 7);
        } else if (a == 0x0A) {
            ds.set16(0x2D8A, 1);
            ds.set16(0x2D84, 2);
        } else if (a == 0x0B && ds.u16(0x2D8A) != 0) {
            ds.set16(0x2D8A, 0);
            seq_a(3);
        }
        break;
    case 4:
        switch (a) {
        case 1: inv_add(1); inv_add(2); break;
        case 2: inv_remove(0x15); break;
        case 3: ds.set8(0x2B99, 1); break;
        case 4: ds.set16(0x2D8A, 0); seq_a(8); layer_group_show(0x16); break;
        case 5: ds.set16(0x2D8A, 0); seq_a(4); break;
        case 6: layer_group_hide(0x16); inv_add(0x16); break;
        case 0x2B: inv_remove(0x21); break;
        case 0x2C: inv_add(0x1E); seq_b(3); break;
        case 0x2D: inv_remove(0x2A); break;
        case 0x2E: inv_add(0x2B); seq_b(3); ds.set8(0x2BD1, 9); break;
        default: break;
        }
        break;
    default:
        break;
    }
}

} // namespace bifi::engine
