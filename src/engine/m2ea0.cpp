// Bi-Fi 2 source port – XP01 module 2EA0 (assembler): sprite drawing on the emulated memory.
// The target state lives where the original keeps it (code segment 2EA0, CS:00D4…00E3), because
// game code changes it through the pointer from sprite_target_state (e.g. XP01 16E3:0209).
// The clip temporaries CS:00C2…00D3 (written by 2EA0:00F0 clip_compute and the row drawers)
// are internal to these routines and not reproduced (docs/ARCHITECTURE.md §4).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include "gfx/sprite.h"

namespace bifi::engine {

namespace {
constexpr std::uint16_t kFontColour = 0xF6E, kFontSpacing = 0xF6F, kFont = 0xF70; // CS of 2EA0
constexpr std::uint16_t kX0 = 0xD4, kY0 = 0xD6, kX1 = 0xD8, kY1 = 0xDA, kPitch = 0xDC, kUnk = 0xDE,
                        kDst = 0xE0;
} // namespace

FarPtr Xp01::sprite_state_ptr(std::uint16_t off) const
{
    return {off, core::ghidra_seg(0x2EA0)};
}

gfx::SpriteTarget Xp01::sprite_target()
{
    FarPtr st = sprite_state_ptr(0);
    FarPtr dst = ptr(st, kDst);
    gfx::SpriteTarget t;
    t.pixels = mem.span({0, dst.seg}, 0x10000).data();
    t.size = 0x10000;
    t.segment = true;
    t.base = dst.off;
    t.pitch = w(st, kPitch);
    t.x0 = static_cast<std::int16_t>(w(st, kX0));
    t.y0 = static_cast<std::int16_t>(w(st, kY0));
    t.x1 = static_cast<std::int16_t>(w(st, kX1));
    t.y1 = static_cast<std::int16_t>(w(st, kY1));
    return t;
}

// Sprite bytes at p up to the end of its segment. UNVERIFIED: an image crossing the segment end
// would wrap to offset 0 in the original (lodsb); not seen in the data so far.
std::span<const std::uint8_t> Xp01::sprite_bytes(FarPtr p)
{
    return mem.span(p, 0x10000u - p.off);
}

// orig: XP01 2EA0:0E1E sprite_target_state – pointer to CS:00D4
FarPtr Xp01::sprite_target_state() const
{
    return sprite_state_ptr(kX0);
}

// orig: XP01 2EA0:0E24 sprite_set_target(cx, cy, cw, ch, pitch, u, dst)
void Xp01::sprite_set_target(std::int16_t cx, std::int16_t cy, std::int16_t cw, std::int16_t ch,
                             std::uint16_t pitch, std::uint16_t u, FarPtr dst)
{
    FarPtr st = sprite_state_ptr(0);
    setptr(st, kDst, dst);
    setw(st, kX0, static_cast<std::uint16_t>(cx));
    setw(st, kX1, static_cast<std::uint16_t>(cx + cw));
    setw(st, kY0, static_cast<std::uint16_t>(cy));
    setw(st, kY1, static_cast<std::uint16_t>(cy + ch));
    setw(st, kPitch, pitch);
    setw(st, kUnk, u);
}

// orig: XP01 2EA0:0E5F sprite_draw_clip(x, y, spr)
std::int16_t Xp01::sprite_draw_clip(std::int16_t x, std::int16_t y, FarPtr spr)
{
    return static_cast<std::int16_t>(gfx::sprite_draw_clip(sprite_target(), x, y, sprite_bytes(spr)));
}

// orig: XP01 2EA0:0EC3 sprite_draw_clip_tr(x, y, spr)
std::int16_t Xp01::sprite_draw_clip_tr(std::int16_t x, std::int16_t y, FarPtr spr)
{
    return static_cast<std::int16_t>(gfx::sprite_draw_clip_tr(sprite_target(), x, y, sprite_bytes(spr)));
}

// orig: XP01 2EA0:0F16 sprite_draw(x, y, spr)
void Xp01::sprite_draw(std::int16_t x, std::int16_t y, FarPtr spr)
{
    gfx::sprite_draw(sprite_target(), x, y, sprite_bytes(spr));
}

// orig: XP01 2EA0:0F74 text_draw_char(x, y, c) – one-character string (on the stack in the
// original, here scratch 9F00:0900).
void Xp01::text_draw_char(std::int16_t x, std::int16_t y, std::uint8_t c)
{
    const FarPtr buf{0x0900, core::kScratchSeg};
    setb(buf, 0, c);
    setb(buf, 1, 0);
    text_draw(x, y, buf);
}

// orig: XP01 2EA0:0F8F text_draw(x, y, s) – font *CS:0F70 {+2 first char (byte), +4 count
// (byte), +A glyphs of 8 bytes {present, colour, width, …, +6 sprite offset from +A}}. A glyph
// whose stored colour differs from CS:0F6E is recoloured in place first; x advances by the
// sprite width plus the signed spacing CS:0F6F.
void Xp01::text_draw(std::int16_t x, std::int16_t y, FarPtr s)
{
    const FarPtr st = sprite_state_ptr(0);
    const FarPtr font = ptr(st, kFont);
    const std::uint8_t first = b(font, 2), count = b(font, 4);
    const FarPtr glyphs = font + 0xA;
    for (;;) {
        std::uint8_t c = b(s);
        ++s.off;
        if (c == 0)
            return;
        if (c < first)
            continue;
        c = static_cast<std::uint8_t>(c - first);
        if (c >= count)
            continue;
        FarPtr g = glyphs + static_cast<std::uint16_t>(c << 3);
        if (b(g) == 0)
            continue;
        const std::uint8_t old = b(g, 1), col = b(st, kFontColour);
        setb(g, 1, col);
        const FarPtr spr = glyphs + w(g, 6);
        if (old != col)
            sprite_recolor(spr, static_cast<std::uint8_t>(col - old));
        const std::int16_t at = x;
        x = static_cast<std::int16_t>(x + static_cast<std::int8_t>(b(st, kFontSpacing)) + w(spr));
        sprite_draw_clip(at, y, spr);
    }
}

// orig: XP01 2EA0:100D text_width(s) – sum of the glyph widths plus spacing·(n − 1).
std::int16_t Xp01::text_width(FarPtr s)
{
    const FarPtr st = sprite_state_ptr(0);
    const FarPtr font = ptr(st, kFont);
    const std::uint8_t first = b(font, 2), count = b(font, 4);
    const FarPtr glyphs = font + 0xA;
    std::uint16_t sum = 0;
    std::int16_t n = 0;
    for (;;) {
        std::uint8_t c = b(s);
        ++s.off;
        if (c == 0)
            break;
        if (c < first)
            continue;
        c = static_cast<std::uint8_t>(c - first);
        if (c >= count)
            continue;
        FarPtr g = glyphs + static_cast<std::uint16_t>(c << 3);
        if (b(g) == 0)
            continue;
        sum = static_cast<std::uint16_t>(sum + w(g, 2));
        ++n;
    }
    std::uint16_t ax = 0;
    if (--n > 0)
        ax = static_cast<std::uint16_t>(static_cast<std::int8_t>(b(st, kFontSpacing)) * n);
    return static_cast<std::int16_t>(ax + sum);
}

// orig: XP01 2EA0:1062 char_width(c) – glyph width without the "present" check (word compares).
std::int16_t Xp01::char_width(std::uint8_t c)
{
    const FarPtr font = ptr(sprite_state_ptr(0), kFont);
    const std::uint16_t i = static_cast<std::uint16_t>(c - w(font, 2));
    if (c < w(font, 2) || i >= w(font, 4))
        return 0;
    return static_cast<std::int16_t>(w(font + 0xC, static_cast<std::uint16_t>(i << 3)));
}

// orig: XP01 2EA0:108C font_state – pointer to CS:0F6A
FarPtr Xp01::font_state() const
{
    return sprite_state_ptr(0xF6A);
}

// orig: XP01 2EA0:1175 sprite_recolor(spr, delta) / 1143 (near) – adds delta to every pixel
// byte of a sprite. Type 0: w·h bytes; packed: the opcode stream of the row format (jump
// table CS:1092, opcode in the high byte of each word). Opcode 0Eh leaves BH = 0, so a later
// full row (04h) uses only the low byte of the width (as in the original).
void Xp01::sprite_recolor(FarPtr spr, std::uint8_t delta)
{
    FarPtr si = spr;
    auto add = [&](std::uint16_t n) { // "dec cx / jne": 0 runs 65536 times
        do {
            setb(si, 0, static_cast<std::uint8_t>(b(si) + delta));
            ++si.off;
        } while (--n);
    };
    auto next = [&] {
        std::uint8_t v = b(si);
        ++si.off;
        return v;
    };
    const std::uint16_t wd = w(si), ht = w(si, 2);
    const std::uint8_t type = b(si, 4);
    si.off += 8;
    if (type == 0) {
        add(static_cast<std::uint16_t>(wd * ht));
        return;
    }
    std::uint16_t bx = wd;
    for (;;) {
        const std::uint8_t op = b(si, 1);
        si.off += 2;
        switch (op) {
        case 0x00:
            return;
        case 0x02:
            break;
        case 0x04:
            add(bx);
            break;
        case 0x06:
        case 0x08:
            ++si.off;
            add(next());
            break;
        case 0x0A:
            ++si.off;
            add(next());
            add(next());
            break;
        case 0x0C:
            si.off += 2;
            add(next());
            break;
        case 0x0E: {
            ++si.off;
            std::uint8_t bh = next();
            do {
                ++si.off;
                add(next());
            } while (--bh);
            bx &= 0xFF;
            break;
        }
        default: // jump through bytes behind the table
            throw std::logic_error("sprite_recolor: invalid opcode (UNVERIFIED path)");
        }
    }
}

} // namespace bifi::engine
