// Bi-Fi 2 source port – XP01 module 16E3: drawing the room into the current sprite target
// (tile layers by the dirty map, then the sprite entries of each layer).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

// orig: XP01 16E3:0005 sprite_draw_entry(e) (near) – sprite entry (0x20 bytes): +02 flags
// (80h forced redraw, 40h mirrored), +03 anchor (1 centre, 2 foot), +04/+06 position,
// +08 resource set (far table DS:2D24 + 4·n), +0A image index, +0E/+10 scale (100h = 1).
// Drawn only if forced or its rectangle touches a dirty block; scaled images go through the
// buffer DS:2CF4 (size DS:2CF2). Row-packed images (type word 1) are never scaled.
void Xp01::sprite_draw_entry(FarPtr e)
{
    std::int16_t flag = b(e, 2) & 0x40;
    auto x = static_cast<std::int16_t>(w(e, 4));
    auto y = static_cast<std::int16_t>(w(e, 6));
    const FarPtr table = ds.ptr(static_cast<std::uint16_t>(0x2D24 + b(e, 8) * 4));
    const FarPtr img = ptr(table + static_cast<std::uint16_t>(w(e, 0x0A) << 2));
    auto wd = static_cast<std::int16_t>(w(img, 0));
    auto ht = static_cast<std::int16_t>(w(img, 2));
    auto scale = [&](std::int16_t v, std::uint16_t f) {
        const std::uint32_t p = tc_lxrsh(tc_lxmul(static_cast<std::uint32_t>(static_cast<std::int32_t>(v)), f), 8);
        auto r = static_cast<std::int16_t>(p);
        return r >= 0x100 ? std::int16_t{0xFF} : r;
    };
    if (w(e, 0x0E) != 0 && w(e, 0x0E) != 0x100) {
        ++flag;
        wd = scale(wd, w(e, 0x0E));
    }
    if (w(e, 0x10) != 0 && w(e, 0x10) != 0x100) {
        ++flag;
        ht = scale(ht, w(e, 0x10));
    }
    switch (b(e, 3)) {
    case 1:
        x = static_cast<std::int16_t>(x - (wd >> 1));
        y = static_cast<std::int16_t>(y - (ht >> 1));
        break;
    case 2:
        x = static_cast<std::int16_t>(x - (wd >> 1));
        y = static_cast<std::int16_t>(y - ht);
        break;
    default:
        break;
    }
    std::int16_t hit;
    if (b(e, 2) & 0x80) {
        setb(e, 2, b(e, 2) & 0x7F);
        hit = 1;
    } else {
        hit = dirty_test(x, y, wd, ht);
    }
    if (!hit)
        return;
    dirty_mark(x, y, wd, ht);
    if (flag != 0 && !(w(img, 6) == 0 && w(img, 4) == 1)) {
        const auto sx = static_cast<std::int16_t>(flag > 2 ? -static_cast<std::int16_t>(w(e, 0x0E)) : w(e, 0x0E));
        if (!sprite_scale(img, ds.ptr(0x2CF4), ds.u16(0x2CF2), sx, static_cast<std::int16_t>(w(e, 0x10))))
            return;
        sprite_draw_clip(x, y, ds.ptr(0x2CF4));
        return;
    }
    sprite_draw_clip(x, y, img);
}

// orig: XP01 16E3:01E1 room_redraw – clip bottom = room height (sprite state +06); per layer
// (RDO header DS:2CFC, layers +18h, 14h bytes): dirty tiles from dirty_to_tilemap (map
// DS:165C), type 1 byte map / type 2 word mask, then static sprites (+0C, +02 entries) and the
// linked list (+10, next +20). Entries with flag 10h go to the room hook DS:2D1C.
void Xp01::room_redraw()
{
    const FarPtr hdr = ds.ptr(0x2CFC);
    FarPtr layer = ptr(hdr, 0x18);
    setw(ds.ptr(0x2CEE), 6, w(hdr, 2));
    for (std::uint16_t n = w(hdr, 0x0C); n--; layer = layer + 0x14) {
        const auto rows = static_cast<std::int16_t>(w(hdr, 0x0A));
        const auto cols = static_cast<std::int16_t>(w(hdr, 8));
        const auto th = static_cast<std::int16_t>(w(hdr, 6));
        const auto tw = static_cast<std::int16_t>(w(hdr, 4));
        if (dirty_to_tilemap(ds.ptr(0x165C), tw, th, cols, rows)) {
            const FarPtr tiles = ptr(layer, 8) + -4;
            FarPtr map = ds.ptr(0x165C);
            const std::uint16_t type = w(layer, 0);
            if (type == 1 || type == 2) {
                FarPtr cell = ptr(layer, 4);
                std::int16_t yy = 0;
                for (auto r = static_cast<std::uint16_t>(rows); r--; yy = static_cast<std::int16_t>(yy + th)) {
                    std::int16_t xx = 0;
                    for (auto c = static_cast<std::uint16_t>(cols); c--; xx = static_cast<std::int16_t>(xx + tw)) {
                        auto m = static_cast<std::uint16_t>(static_cast<std::int8_t>(b(map)));
                        map = map + 1;
                        std::uint16_t v;
                        if (type == 1) {
                            v = b(cell);
                            cell = cell + 1;
                        } else {
                            v = w(cell);
                            cell = cell + 2;
                        }
                        m &= v;
                        if (!m)
                            continue;
                        sprite_draw_clip(xx, yy, ptr(tiles + static_cast<std::uint16_t>(m << 2)));
                        dirty_mark(xx, yy, tw, th);
                    }
                }
            }
        }
        // static sprites
        FarPtr e = ptr(layer, 0x0C);
        for (std::uint16_t c = w(layer, 2); c--; e = e + 0x20) {
            if ((b(e, 2) & 3) != 1) {
                setb(e, 2, b(e, 2) & 0x7F);
                continue;
            }
            if (b(e, 2) & 0x10) {
                if (ds.ptr(0x2D1C).null())
                    continue;
                far_call(ds.ptr(0x2D1C), {e.off, e.seg, 1});
                setb(e, 2, b(e, 2) & 0x7F);
                continue;
            }
            sprite_draw_entry(e);
        }
        // linked sprites (no flag clearing after the hook here, unlike above)
        for (FarPtr p = ptr(layer, 0x10); !p.null(); p = ptr(p, 0x20)) {
            if ((b(p, 2) & 3) != 1) {
                setb(p, 2, b(p, 2) & 0x7F);
                continue;
            }
            if (b(p, 2) & 0x10) {
                if (!ds.ptr(0x2D1C).null())
                    far_call(ds.ptr(0x2D1C), {p.off, p.seg, 1});
                continue;
            }
            sprite_draw_entry(p);
        }
    }
}

// orig: XP01 16E3:047E room_find_layer_sprite(id) – first static layer sprite (layers RDO
// DS:2CFC+18h, count +0Ch; entries far +0Ch, count +02, 20h bytes) with +13 == id; else null.
FarPtr Xp01::room_find_layer_sprite(std::uint16_t id)
{
    const FarPtr hdr = ds.ptr(0x2CFC);
    FarPtr layer = ptr(hdr, 0x18);
    for (std::uint16_t n = w(hdr, 0x0C); n--; layer.off = static_cast<std::uint16_t>(layer.off + 0x14)) {
        FarPtr e = ptr(layer, 0x0C);
        for (std::uint16_t k = w(layer, 2); k--; e.off = static_cast<std::uint16_t>(e.off + 0x20))
            if (b(e, 0x13) == id)
                return e;
    }
    return {};
}

// orig: XP01 16E3:04EF room_find_object(id) – objects (RDO far +14h, count +0Eh, 30h bytes),
// then the dynamic list of every layer (far +10h, next +20h), +13 == id; else null.
FarPtr Xp01::room_find_object(std::uint16_t id)
{
    const FarPtr hdr = ds.ptr(0x2CFC);
    FarPtr o = ptr(hdr, 0x14);
    for (std::uint16_t k = w(hdr, 0x0E); k--; o.off = static_cast<std::uint16_t>(o.off + 0x30))
        if (b(o, 0x13) == id)
            return o;
    FarPtr layer = ptr(hdr, 0x18);
    for (std::uint16_t n = w(hdr, 0x0C); n--; layer.off = static_cast<std::uint16_t>(layer.off + 0x14))
        for (FarPtr e = ptr(layer, 0x10); e.off | e.seg; e = ptr(e, 0x20))
            if (b(e, 0x13) == id)
                return e;
    return {};
}

} // namespace bifi::engine
