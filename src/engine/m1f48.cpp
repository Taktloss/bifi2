// Bi-Fi 2 source port – XP01 module 1F48: binding the ANIS objects of the room (and the
// global ones) to layer sprites, restoring the saved sprite states. Doc: docs/formats/ani.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 1F48:000E ani_bind_layer_sprite(dst, anis, id, mode) (near) – the first layer
// sprite (not object) with id +13 gets the ANIS object (+18), mode +12 and +01 = 1; *dst =
// the sprite.
void Xp01::ani_bind_layer_sprite(FarPtr dst, FarPtr anis, std::uint16_t id, std::uint8_t mode)
{
    const FarPtr room = ds.ptr(0x2CFC);
    FarPtr layer = ptr(room, 0x18);
    for (std::uint16_t cx = w(room, 0xC); cx != 0; --cx) {
        FarPtr s = ptr(layer, 0xC);
        for (std::uint16_t n = w(layer, 2); n != 0; --n) {
            if (b(s, 0x13) == id) {
                setb(s, 1, 1);
                setptr(s, 0x18, anis);
                setb(s, 0x12, mode);
                setptr(dst, 0, s);
                return;
            }
            s.off = static_cast<std::uint16_t>(s.off + 0x20);
        }
        layer.off = static_cast<std::uint16_t>(layer.off + 0x14);
    }
}

// orig: XP01 1F48:009F ani_find_for_sprite(spr) – binds a mode-0 sprite with id +13 to the
// ANIS object whose +02 is −id (room ANI DS:2D18 first, then the global one DS:1F30; lists
// from entry 1). The sprite becomes mode 0Ah; its frame base +0C moves down by +2C (mirrored:
// +15 + 1), old base in +2E. 0 if there is none.
std::uint16_t Xp01::ani_find_for_sprite(FarPtr spr)
{
    const std::uint16_t id = static_cast<std::uint16_t>(-static_cast<std::int16_t>(b(spr, 0x13)));
    if (id == 0)
        return 0;
    auto find = [&](FarPtr list) {
        FarPtr p;
        do {
            list.off = static_cast<std::uint16_t>(list.off + 4);
            p = ptr(list, 0);
        } while (!p.null() && w(p, 2) != id);
        return p;
    };
    FarPtr p;
    if (!ds.ptr(0x2D18).null())
        p = find(ds.ptr(0x2D18));
    if (p.null())
        p = find(ds.ptr(0x1F30));
    if (p.null())
        return 0;
    setw(spr, 0x2E, w(spr, 0xC));
    std::uint16_t dx = w(spr, 0x2C);
    if (b(spr, 2) & 0x40)
        dx = static_cast<std::uint16_t>(b(spr, 0x15) + 1);
    setw(spr, 0xC, static_cast<std::uint16_t>(w(spr, 0xC) - dx));
    const std::uint8_t f = static_cast<std::uint8_t>(b(spr, 9) + dx);
    setb(spr, 9, f);
    setb(p, 9, f);
    setptr(p, 0x70, spr);
    setptr(spr, 0x18, p);
    setb(spr, 0x12, 0xA);
    return 1;
}

// orig: XP01 1F48:01A1 ani_sprite_reset(spr) – undoes ani_find_for_sprite for a mode-0Ah
// sprite still bound to its object: object idle, mode 0, frame base +0C back up (mirrored:
// by +15 + 1 with +2C = 3·(+15 + 1); else by +2C, which is first limited to +15 + 1 if it
// is >= 3·(+15 + 1)), frame = +15.
void Xp01::ani_sprite_reset(FarPtr spr)
{
    if (b(spr, 0x12) != 0xA)
        return;
    sprite_mark_dirty(spr);
    const FarPtr a = ptr(spr, 0x18);
    if (a.null() || static_cast<std::uint16_t>(-static_cast<std::int16_t>(b(spr, 0x13))) != w(a, 2))
        return;
    setb(a, 7, 0);
    const std::uint16_t dx = static_cast<std::uint16_t>(b(spr, 0x15) + 1);
    setb(spr, 0x12, 0);
    setw(spr, 0x16, 0);
    if (b(spr, 2) & 0x40) {
        setw(spr, 0x2C, static_cast<std::uint16_t>(dx * 3));
        setw(spr, 0xC, static_cast<std::uint16_t>(w(spr, 0xC) + dx));
    } else {
        if (static_cast<std::int16_t>(w(spr, 0x2C)) >= static_cast<std::int16_t>(dx * 3))
            setw(spr, 0x2C, dx);
        setw(spr, 0xC, static_cast<std::uint16_t>(w(spr, 0xC) + w(spr, 0x2C)));
    }
    setb(spr, 9, b(spr, 0x15));
    setw(spr, 0xA, static_cast<std::uint16_t>(w(spr, 0xC) + b(spr, 9)));
    sprite_mark_dirty(spr);
}

// orig: XP01 1F48:0260 ani_room_bind(save) – after room_load: checks every room ANIS object
// ("ANIS" at +74, else fatal ".ANI defekt" DS:1812) and binds it to its layer sprite(s)
// (single: mode 7; composite: main part mode 8, other parts 9). Then the saved states
// (bytes from `save`, DS:2018 + 20h·room) for sprite types 0/1, type 4 defaults, ANIS frames,
// the click zones (sprite_sync_zone), the room palettes, drawing target = engine buffer, the
// room zones (MBX) to the front of the zone list; everything dirty.
void Xp01::ani_room_bind(FarPtr save)
{
    if (!ds.ptr(0x2D18).null()) {
        FarPtr list = ds.ptr(0x2D18);
        for (;;) {
            list.off = static_cast<std::uint16_t>(list.off + 4);
            const FarPtr a = ptr(list, 0);
            if (a.null())
                break;
            if (w(a, 0x76) != 0x5349 || w(a, 0x74) != 0x4E41)
                fatal_exit(0x1812);
            if (static_cast<std::int16_t>(w(a, 2)) <= 0)
                continue;
            std::uint16_t bx = w(a, 0);
            if (bx == 0) {
                ani_bind_layer_sprite(a + 0x70, a, w(a, 2), 7);
                continue;
            }
            FarPtr first;
            do {
                const FarPtr part = ds.ptr(0x2D18) + bx;
                if (!(w(part, 2) & 0xFF) && first.null()) {
                    first = part;
                    const std::uint16_t id = w(part, 4);
                    setw(a, 2, id);
                    ani_bind_layer_sprite(a + 0x70, a, id, 8);
                    setptr(part, 6, ptr(a, 0x70));
                } else {
                    ani_bind_layer_sprite(part + 6, a, w(part, 4), 9);
                }
                bx = w(part, 0);
            } while (bx != 0);
        }
    }
    const FarPtr room = ds.ptr(0x2CFC);
    FarPtr layer = ptr(room, 0x18);
    for (std::uint16_t si = w(room, 0xC); si != 0; --si) {
        FarPtr s = ptr(layer, 0xC);
        for (std::uint16_t di = w(layer, 2); di != 0; --di) {
            switch (b(s, 0)) {
            case 0: {
                const std::uint8_t v = b(save);
                save.off = static_cast<std::uint16_t>(save.off + 1);
                if (v == 1 || v == 2)
                    setb(s, 2, static_cast<std::uint8_t>(v - 1));
                break;
            }
            case 1: {
                const std::uint8_t v = b(save);
                save.off = static_cast<std::uint16_t>(save.off + 1);
                if (v == 1) {
                    setb(s, 2, 0);
                } else if (v != 0) {
                    setb(s, 2, 1);
                    setb(s, 9, static_cast<std::uint8_t>(v - 2));
                    setw(s, 0xA, static_cast<std::uint16_t>(w(s, 0xC) + b(s, 9)));
                }
                break;
            }
            case 4:
                if (b(s, 9) == 0) {
                    setb(s, 2, 1);
                    setb(s, 9, 1);
                    setw(s, 0xA, static_cast<std::uint16_t>(w(s, 0xC) + 1));
                }
                break;
            default:
                break;
            }
            switch (b(s, 0x12)) {
            case 7:
                if (!ptr(s, 0x18).null())
                    setb(ptr(s, 0x18), 9, b(s, 9));
                else
                    setb(s, 0x12, 0);
                break;
            case 8:
            case 9:
                if (ptr(s, 0x18).null())
                    setb(s, 0x12, 0);
                break;
            default:
                break;
            }
            sprite_sync_zone(s);
            s.off = static_cast<std::uint16_t>(s.off + 0x20);
        }
        layer.off = static_cast<std::uint16_t>(layer.off + 0x14);
    }
    for (std::uint16_t i = 0; w(room, 0x10) > i; ++i) {
        vga_wait_vretrace();
        const FarPtr p = ptr(ptr(room, 0x1C), static_cast<std::uint16_t>(i << 2));
        if (b(p) == 0) {
            setb(p, 2, 0);
            setb(p, 4, 0);
            setb(p, 3, 0);
        }
        pal_load(p);
    }
    engine_buffer_reset();
    const FarPtr desc = ds.ptr(0x1D24);
    sprite_set_target(0, 0, static_cast<std::int16_t>(w(room, 0)), static_cast<std::int16_t>(w(room, 2)), w(room, 0),
                      w(room, 2), ptr(desc, 4));
    if (!ds.ptr(0x2D04).null()) {
        const FarPtr m = ds.ptr(0x2D04);
        FarPtr z = ptr(m, 0);
        for (std::uint16_t n = w(m, 6); n != 0; --n) {
            zone_remove(z);
            z.off = static_cast<std::uint16_t>(z.off + 0x2E);
        }
        z = m + 8;
        for (std::uint16_t n = w(m, 4); n != 0; --n) {
            zone_remove(z);
            z.off = static_cast<std::uint16_t>(z.off + 0x12);
        }
    }
    dirty_mark_all();
}

// orig: XP01 1F48:06B9 sprite_sync_zone(spr) – sprites with id +13 != 0 and type 0 or >= 5:
// the click zone with the same id (|8000h) is active (+04 bit 0) exactly while the sprite is
// visible.
void Xp01::sprite_sync_zone(FarPtr spr)
{
    const std::uint16_t key = static_cast<std::uint16_t>(b(spr, 0x13) | 0x8000);
    if (key == 0x8000)
        return;
    const std::uint8_t t = b(spr, 0);
    if (t >= 1 && t <= 4) // table CS:0743: all four cases return
        return;
    if (ds.ptr(0x2D04).null())
        return;
    const FarPtr m = ds.ptr(0x2D04);
    FarPtr z = ptr(m, 0);
    for (std::uint16_t cx = w(m, 6); cx != 0; --cx) {
        if ((w(z, 0x10) & 0x80FF) == key) {
            if (b(spr, 2) & 1)
                setw(z, 4, w(z, 4) | 1);
            else
                setw(z, 4, w(z, 4) & 0xFFFE);
            return;
        }
        z.off = static_cast<std::uint16_t>(z.off + 0x2E);
    }
}

// orig: XP01 1B73:0003 player_load(slot, force) – RESOURCE\PLAYER.DAT (DS:0BA6) into slot
// DS:2D24[slot]; an occupied slot is kept unless force >= 0 (then freed and reloaded).
void Xp01::player_load(std::uint16_t slot, std::int16_t force)
{
    const std::uint16_t o = static_cast<std::uint16_t>(0x2D24 + (slot << 2));
    if (!ds.ptr(o).null()) {
        if (force < 0)
            return;
        player_free(slot);
    }
    const FarPtr fi{0x0970, core::kScratchSeg}; // bp-5Eh
    path_make({0x0BA6, ds.seg()}, fi, 0x50);
    setw(fi, 0x55, 0);
    setw(fi, 0x57, 0);
    setw(fi, 0x59, 0);
    setw(fi, 0x5B, 0);
    file_load(fi);
    reloc_offset_list(ptr(fi, 0x59));
    ds.set_ptr(o, ptr(fi, 0x59));
}

// orig: XP01 1B73:007F player_free(slot)
void Xp01::player_free(std::uint16_t slot)
{
    const std::uint16_t o = static_cast<std::uint16_t>(0x2D24 + (slot << 2));
    if (ds.ptr(o).null())
        return;
    mem_free2(ds.ptr(o));
    ds.set_ptr(o, {});
}

// orig: XP01 1F48:074B layer_is_open(id) – no sprite: 1; sprite type 4 (door): +02 & 2;
// any other type: 3.
std::uint16_t Xp01::layer_is_open(std::uint16_t id)
{
    const FarPtr s = room_find_layer_sprite(id);
    if (!(s.off | s.seg))
        return 1;
    if (b(s) != 4)
        return 3;
    return b(s, 2) & 2;
}

namespace {
// Parts of a group sprite (mode 8): far ANIS object +18h, links are offsets into DS:2D18
// (word +0 next, far +6 sprite).
template <class F>
void for_group_parts(Xp01& x, FarPtr s, F f)
{
    FarPtr link = x.ptr(s, 0x18);
    for (std::uint16_t off; (off = x.w(link)) != 0;) {
        const FarPtr base = x.ds.ptr(0x2D18);
        link = {static_cast<std::uint16_t>(base.off + off), base.seg};
        f(x.ptr(link, 6));
    }
}
} // namespace

// orig: XP01 1F48:0784 layer_group_show(id) – layer sprite visible (a group: all parts that are
// not yet visible), marked dirty, click zone synchronised. Returns the sprite (null if none).
FarPtr Xp01::layer_group_show(std::uint16_t id)
{
    const FarPtr s = room_find_layer_sprite(id);
    if (!(s.off | s.seg))
        return s;
    if (b(s, 0x12) == 8) {
        for_group_parts(*this, s, [&](FarPtr p) {
            if (!(b(p, 2) & 1)) {
                setb(p, 2, b(p, 2) | 1);
                sprite_mark_dirty(p);
            }
        });
    } else {
        setb(s, 2, b(s, 2) | 1);
        sprite_mark_dirty(s);
    }
    sprite_sync_zone(s);
    return s;
}

// orig: XP01 1F48:08AA layer_group_hide(id) – counterpart: sprites that are visible and not
// hidden ((+02 & 3) == 1) are marked dirty, then bit 0 is cleared (also for the parts).
FarPtr Xp01::layer_group_hide(std::uint16_t id)
{
    const FarPtr s = room_find_layer_sprite(id);
    if (!(s.off | s.seg))
        return s;
    auto hide = [&](FarPtr p) {
        if ((b(p, 2) & 3) == 1)
            sprite_mark_dirty(p);
        setb(p, 2, b(p, 2) & 0xFE);
    };
    if (b(s, 0x12) == 8)
        for_group_parts(*this, s, hide);
    else
        hide(s);
    sprite_sync_zone(s);
    return s;
}

// orig: XP01 1F48:096E layer_set_frame(id, frame) – layer sprite visible, sprite_set_frame
// (−1 hides), dirty, click zone synchronised. Returns the sprite (null if none).
FarPtr Xp01::layer_set_frame(std::uint16_t id, std::int16_t frame)
{
    const FarPtr s = room_find_layer_sprite(id);
    if (s.off | s.seg) {
        setb(s, 2, b(s, 2) | 1);
        sprite_set_frame(s, frame);
        sprite_mark_dirty(s);
        sprite_sync_zone(s);
    }
    return s;
}

// orig: XP01 1F48:0611 ani_save_state(buf) – one byte per animated layer entry of the room
// (types 0, 1, 5): type 0: 1 + (+2 & 1); types 1/5: +2 = 0 → 1, else +9 + 2. Returns the
// number of bytes. room_enter hands the bytes back via ani_room_bind (DS:2018 + 20h·room).
std::uint16_t Xp01::ani_save_state(FarPtr buf)
{
    const FarPtr hdr = ds.ptr(0x2CFC);
    FarPtr layer = ptr(hdr, 0x18);
    std::uint16_t cx = 0;
    for (std::uint16_t si = w(hdr, 0x0C); si--; layer = layer + 0x14) {
        FarPtr e = ptr(layer, 0x0C);
        for (std::uint16_t n = w(layer, 2); n--; e = e + 0x20) {
            const std::uint8_t t = b(e, 0);
            std::uint8_t v;
            if (t == 0)
                v = static_cast<std::uint8_t>((b(e, 2) & 1) + 1);
            else if (t == 1 || t == 5)
                v = b(e, 2) != 0 ? static_cast<std::uint8_t>(b(e, 9) + 2) : 1;
            else
                continue;
            setb(buf, cx++, v);
        }
    }
    return cx;
}

} // namespace bifi::engine
