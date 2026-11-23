// Bi-Fi 2 source port – XP01 module 1FE3: global default action handlers
// (docs/modules/actions.md "Globale Handler").
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
constexpr std::uint16_t neg(int v) { return static_cast<std::uint16_t>(v); }
} // namespace

std::int16_t Xp01::glob_obj() const { return static_cast<std::int16_t>(ds.u16(0x2D3C)); }

// Zone text of object 1 (DS:2D5E + off) as player text; false if there is none.
bool Xp01::glob_zone_text(int off)
{
    const FarPtr z = ds.ptr(0x2D5E);
    if (z.null())
        return false;
    const FarPtr t = ptr(z, off);
    if (t.null())
        return false;
    dlg_player_text(t);
    return true;
}

// orig: XP01 1FE3:000E exit_pass_cb – callback DS:2D66 of glob_act_v12_std
std::uint16_t Xp01::exit_pass_cb(std::uint16_t arg)
{
    if (arg != 0)
        return 1;
    panel_lock();
    ds.set16(0x2D38, 0x0C);
    if (static_cast<std::int16_t>(ds.u16(0x2D4A)) < 0x7D0) {
        const auto id = static_cast<std::uint16_t>(ds.u16(0x2D3C) + 0x7D0);
        if (walk_start({0x176E, ds.seg()}, id, -1) > 0) {
            ds.set16(0x2D4A, id);
            ds.set16(0x2D46, ds.u16(0x2D46) & 0xFE0F);
            const auto o = glob_obj();
            if (o >= 0x64 && o <= 0x6D) {
                ds.set16(0x2D6C, 3);
                ds.set16(0x2D46, ds.u16(0x2D46) | 0x100);
            } else {
                ds.set16(0x2D46, ds.u16(0x2D46) | 0x80);
            }
            return 0;
        }
    }
    const std::uint16_t di = ds.u16(0x2D3C);
    const std::uint16_t rs = core::ghidra_seg(0x3181);
    std::int16_t si = 0;
    for (std::uint16_t dx = 0; dx < 0x10; ++dx) {
        const auto base = static_cast<std::uint16_t>(ds.u16(0x200E) * 0x44 + dx);
        if (mem.u8(rs, static_cast<std::uint16_t>(base + 9)) == di) {
            si = mem.u8(rs, static_cast<std::uint16_t>(base + 0x19));
            break;
        }
    }
    if (si > 0 && si < 0x5C) {
        if (mem.u16(rs, static_cast<std::uint16_t>(si * 0x44 + 7)) == 0) {
            panel_unlock();
        } else {
            if (inv_has(0x2D)) {
                inv_remove(0x2D);
                inv_add(0x2C);
            }
            ds.set16(0x200A, di);
            ds.set16(0x200C, static_cast<std::uint16_t>(si));
        }
    }
    return 1;
}

// orig: XP01 1FE3:0112 glob_act_v1_o28
std::uint16_t Xp01::glob_act_0112()
{
    if (!inv_has(0x1C))
        return 0;
    dlg_say(-0x0A);
    if (ds.u8(0x2BAC) == 0)
        ds.set8(0x2BAC, 1);
    return 10;
}

// orig: XP01 1FE3:013E/0180/01AC/014E/0172/0190/01BC/01D7/01F3/020F/0233 – fixed reactions
std::uint16_t Xp01::glob_act_simple(std::uint16_t addr)
{
    switch (addr) {
    case 0x013E: dlg_say(-9); break;
    case 0x014E: dlg_say(-8); inv_remove(0x19); inv_replace(0x17, 0x18); break;
    case 0x0172: ds.set16(0x2D38, 0x0A); return 5;
    case 0x0180: dlg_say(-7); break;
    case 0x0190: dlg_say(-0x0E); inv_replace(0x22, 0x19); break;
    case 0x01AC: dlg_say(-3); break;
    case 0x01BC: dlg_say(static_cast<std::int16_t>(rnd_range(neg(-0x22), neg(-0x21)))); break;
    case 0x01D7: dlg_say(-4); inv_replace(6, 7); break;
    case 0x01F3: dlg_say(-5); inv_replace(0x0B, 0x0C); break;
    case 0x020F: inv_remove(0x0C); inv_replace(6, 8); dlg_say(-6); break;
    case 0x0233: inv_remove(0x0B); inv_replace(7, 8); dlg_say(-6); break;
    case 0x02E6: ds.set16(0x2D38, layer_is_open(ds.u16(0x2D3C)) ? 0x0C : 6); return 5;
    case 0x030A: case 0x0326: ds.set16(0x2D38, 0x0C); return 1;
    case 0x0318: ds.set16(0x2D38, 0x0C); return 5;
    case 0x06FD: case 0x0718: dlg_say(static_cast<std::int16_t>(rnd_range(neg(-0x25), neg(-0x23)))); break;
    case 0x083A: ds.set16(0x2D38, 1); return 1;
    default: throw std::logic_error("glob_act_simple: unknown handler");
    }
    return 10;
}

// orig: XP01 1FE3:0257 glob_act_v6_g2 – open a door/exit
std::uint16_t Xp01::glob_act_0257()
{
    const std::uint16_t o = ds.u16(0x2D3C);
    if (layer_is_open(o)) {
        dlg_say(-0x4D);
        return 10;
    }
    sprite_play_seq(room_find_layer_sprite(o), 1);
    ds.set16(0x1F3A, ds.u16(0x2D3C));
    if (ds.u8(0x2B9B) == 0) {
        dlg_say(-1);
        ds.set8(0x2B9B, static_cast<std::uint8_t>(ds.u8(0x2B9B) + 1));
        return 10;
    }
    ds.set16(0x2D6C, 2);
    return 0x0C;
}

// orig: XP01 1FE3:02B1 glob_act_v6_g3
std::uint16_t Xp01::glob_act_02B1()
{
    if (ds.u8(0x2BA2) == 1)
        return glob_act_0257();
    sfx_play_id(8);
    dlg_say(-2);
    ds.set_ptr(0x2D66, {});
    return 10;
}

// orig: XP01 1FE3:0334/037D/03BB/05F6 – zone text or a fixed/random tree
std::uint16_t Xp01::glob_act_text(std::uint16_t addr)
{
    switch (addr) {
    case 0x0334:
        if (!glob_zone_text(0x2A))
            dlg_say(static_cast<std::int16_t>(rnd_range(neg(-0x36), neg(-0x35))));
        break;
    case 0x037D:
        if (!glob_zone_text(0x1A))
            dlg_say(-0x28);
        break;
    case 0x03BB:
        if (!glob_zone_text(0x1E))
            dlg_say(static_cast<std::int16_t>(rnd_range(neg(-0x1C), neg(-0x1B))));
        break;
    case 0x05F6:
        if (!glob_zone_text(0x26))
            dlg_say(static_cast<std::int16_t>(rnd_range(neg(-0x20), neg(-0x1E))));
        break;
    case 0x063F:
        if (!glob_zone_text(0x26))
            dlg_say(layer_is_open(ds.u16(0x2D3C)) ? -0x4B : -0x4A);
        break;
    default: throw std::logic_error("glob_act_text: unknown handler");
    }
    return 10;
}

// orig: XP01 1FE3:0404 glob_act_v1_std – look at
std::uint16_t Xp01::glob_act_0404()
{
    if (glob_zone_text(0x22))
        return 10;
    const auto o = glob_obj();
    const std::uint16_t g = ds.u16(0x2D3E);
    std::uint16_t tree;
    if (o < 0x30 && o > 0)
        tree = static_cast<std::uint16_t>(~(o + 0x3FFF));
    else if (g == 1)
        tree = layer_is_open(static_cast<std::uint16_t>(o)) ? 0xFFBB : 0xFFBA;
    else if (g == 2)
        tree = layer_is_open(static_cast<std::uint16_t>(o)) ? 0xFFB9 : 0xFFB8;
    else if (g == 7)
        tree = neg(-0x49);
    else
        tree = rnd_range(neg(-0x44), neg(-0x42));
    dlg_say(static_cast<std::int16_t>(tree));
    return 10;
}

// orig: XP01 1FE3:04AE glob_act_v3_std
std::uint16_t Xp01::glob_act_04AE()
{
    const auto o = glob_obj();
    const std::uint16_t g = ds.u16(0x2D3E);
    std::uint16_t tree;
    if (o < 0x30 && o > 0 && inv_has(static_cast<std::uint16_t>(o)))
        tree = rnd_range(neg(-0x3D), neg(-0x3C));
    else if (g == 5)
        tree = neg(-0x0D);
    else if ((g == 1 || g == 2) && !layer_is_open(static_cast<std::uint16_t>(o)))
        tree = rnd_range(neg(-0x3F), neg(-0x3E));
    else
        tree = rnd_range(neg(-0x41), neg(-0x40));
    dlg_say(static_cast<std::int16_t>(tree));
    return 10;
}

// orig: XP01 1FE3:0518 glob_act_v2_std – take
std::uint16_t Xp01::glob_act_0518()
{
    if (glob_zone_text(0x2A))
        return 10;
    const auto o = glob_obj();
    const auto uo = static_cast<std::uint16_t>(o);
    if (o < 0x30 && o > 0) {
        if (inv_has(uo)) {
            dlg_say(-0x31);
            return 10;
        }
        const FarPtr spr = room_find_layer_sprite(uo);
        if (spr.null())
            return 10;
        walk_to_node(3);
        sfx_play_id(0x0A);
        inv_add(uo);
        setb(spr, 2, static_cast<std::uint8_t>(b(spr, 2) & 0xFE));
        sprite_mark_dirty(spr);
        const FarPtr z = ds.ptr(0x2D5E);
        if (!z.null()) {
            setw(z, 4, static_cast<std::uint16_t>(w(z, 4) & 0xFFFE));
            cursor_refresh_shape();
        }
        return 1;
    }
    const std::uint16_t g = ds.u16(0x2D3E);
    const std::uint16_t tree = (g == 1 || g == 2) ? rnd_range(neg(-0x2D), neg(-0x2B)) : rnd_range(neg(-0x33), neg(-0x32));
    dlg_say(static_cast<std::int16_t>(tree));
    return 10;
}

// orig: XP01 1FE3:068F glob_act_v4_std
std::uint16_t Xp01::glob_act_068F()
{
    if (glob_zone_text(0x1E))
        return 10;
    const std::uint16_t o = ds.u16(0x2D3C);
    std::uint16_t t = 0;
    if (o < 0x30)
        t = mem.u8(core::ghidra_seg(0x3336), static_cast<std::uint16_t>(o + 0xD0));
    dlg_say(static_cast<std::int16_t>(t ? static_cast<std::uint16_t>(~t) : rnd_range(neg(-0x20), neg(-0x1E))));
    return 10;
}

// orig: XP01 1FE3:0733 glob_act_v6_std – open
std::uint16_t Xp01::glob_act_0733()
{
    if (glob_zone_text(0x1A))
        return 10;
    const std::uint16_t o = ds.u16(0x2D3C);
    const std::uint16_t t = o < 0x30 ? mem.u8(core::ghidra_seg(0x3336), static_cast<std::uint16_t>(o + 0x100)) : 0;
    std::uint16_t tree;
    switch (t) {
    case 0: tree = rnd_range(neg(-0x2A), neg(-0x2B)); break; // arguments as in the original
    case 1: tree = rnd_range(neg(-0x2A), neg(-0x29)); break;
    case 2: tree = rnd_range(neg(-0x2D), neg(-0x2B)); break;
    case 3: tree = rnd_range(neg(-0x30), neg(-0x2E)); break;
    default: tree = static_cast<std::uint16_t>(~t); break;
    }
    dlg_say(static_cast<std::int16_t>(tree));
    return 10;
}

// orig: XP01 1FE3:07D2 glob_act_v12_std – go through an exit
std::uint16_t Xp01::glob_act_07D2()
{
    ds.set_ptr(0x2D66, {0x000E, core::ghidra_seg(0x1FE3)});
    const std::uint16_t o = ds.u16(0x2D3C);
    if ((ds.u16(0x1F3A) != o || ds.u16(0x1796) == o) && layer_is_open(o)) {
        const auto id = static_cast<std::uint16_t>(o + 0x7D0);
        if (walk_start({0x176E, ds.seg()}, id, -1) != 0) {
            panel_lock();
            ds.set16(0x2D4A, id);
        }
        return 9;
    }
    ds.set16(0x2D38, 6);
    return 0xFFFF;
}

// orig: XP01 1FE3:0848 exit_walk_cancel
std::uint16_t Xp01::exit_walk_cancel(std::uint16_t arg)
{
    if (arg == 0) {
        ds.set16(0x2D48, 0x0C);
        ds.set16(0x2D38, 0x0C);
        ds.set16(0x2D3A, 4);
        ds.set16(0x2D46, ds.u16(0x2D46) | 1);
        const std::uint16_t o = ds.u16(0x2D3C);
        ds.set16(0x2D4A, o);
        walk_start({0x176E, ds.seg()}, o, -1);
        ds.set_ptr(0x2D66, {});
    }
    return 0;
}

// orig: XP01 1FE3:088A exit_walk_start
void Xp01::exit_walk_start(std::uint16_t obj)
{
    ds.set_ptr(0x2D66, {0x0848, core::ghidra_seg(0x1FE3)});
    ds.set16(0x2D46, static_cast<std::uint16_t>((ds.u16(0x2D46) & 0xFE0F) | 0x12));
    ds.set16(0x2D3C, obj);
    ds.set16(0x2D3E, 1);
    if (static_cast<std::int16_t>(ds.u16(0x2D3A)) < 7) {
        ds.set16(0x2D46, ds.u16(0x2D46) | 1);
        ds.set16(0x2D3A, 7);
    }
}

} // namespace bifi::engine
