// Bi-Fi 2 source port – XP01 module 2EA0 / XP00 14EB (assembler): sprite drawing on the emulated
// memory. XP00 14EB is the same code 2 bytes lower (ProgramLayout::sprite_shift); offsets below are XP01's.
// The target state lives where the original keeps it (code segment 2EA0, CS:00D4…00E3), because
// game code changes it through the pointer from sprite_target_state (e.g. XP01 16E3:0209).
// The clip temporaries CS:00C2…00D3 (written by 2EA0:00F0 clip_compute and the row drawers)
// are internal to these routines and not reproduced (docs/ARCHITECTURE.md §4).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/program.h"

#include "gfx/sprite.h"

namespace bifi::engine {

namespace {
constexpr std::uint16_t kFontColour = 0xF6E, kFontSpacing = 0xF6F, kFont = 0xF70; // CS of 2EA0
constexpr std::uint16_t kX0 = 0xD4, kY0 = 0xD6, kX1 = 0xD8, kY1 = 0xDA, kPitch = 0xDC, kUnk = 0xDE,
                        kDst = 0xE0;
} // namespace

FarPtr Program::sprite_state_ptr(std::uint16_t off) const
{
    return {static_cast<std::uint16_t>(off + sprite_shift_), sprite_seg_};
}

gfx::SpriteTarget Program::sprite_target()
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
std::span<const std::uint8_t> Program::sprite_bytes(FarPtr p)
{
    return mem.span(p, 0x10000u - p.off);
}

// orig: XP01 2EA0:0E1E sprite_target_state – pointer to CS:00D4
FarPtr Program::sprite_target_state() const
{
    return sprite_state_ptr(kX0);
}

// orig: XP01 2EA0:0E24 sprite_set_target(cx, cy, cw, ch, pitch, u, dst)
void Program::sprite_set_target(std::int16_t cx, std::int16_t cy, std::int16_t cw, std::int16_t ch,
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

namespace {

// Clip temporaries of 2EA0:00F0 (CS:00C6 left skip, 00C8 top skip, 00CA visible width,
// 00CC visible rows, 00CE clip flags, 00D0/00D2 image size). Kept local (SKIP in the harness).
struct Clip {
    std::uint16_t c6 = 0, c8 = 0, ca = 0, cc = 0, ce = 0, d0 = 0, d2 = 0;
};

std::int32_t s16(std::uint16_t v) { return static_cast<std::int16_t>(v); }

// orig: XP01 2EA0:00F0 clip_compute (AX = x, BX = w, CX = y, DX = h) – 16-bit arithmetic with
// the original's signed jumps; false = CF set (nothing visible). Original quirk: after a cut
// at the left (top) edge the right (bottom) edge is not checked.
bool clip16(const Program& x, FarPtr st, std::uint16_t ax, std::uint16_t bx, std::uint16_t cx, std::uint16_t dx, Clip& c)
{
    const std::uint16_t x0 = x.w(st, 0xD4), y0 = x.w(st, 0xD6), x1 = x.w(st, 0xD8), y1 = x.w(st, 0xDA);
    c.ce = 0;
    c.d0 = bx;
    c.d2 = dx;
    if (s16(ax) < s16(x0)) {
        const auto bp = static_cast<std::uint16_t>(x0 - ax);
        if (s16(bx) - s16(bp) <= 0)
            return false;
        c.c6 = bp;
        c.ca = static_cast<std::uint16_t>(bx - bp);
        c.ce = 8;
    } else {
        const auto bp1 = static_cast<std::uint16_t>(x1 - ax);
        if (s16(bp1) - s16(bx) < 0) {
            const auto bp = static_cast<std::uint16_t>(bp1 - bx);
            if (s16(bx) + s16(bp) <= 0)
                return false;
            c.ca = static_cast<std::uint16_t>(bx + bp);
            c.ce = 0x10;
        } else {
            c.ca = bx;
        }
    }
    if (s16(cx) < s16(y0)) {
        const auto bp = static_cast<std::uint16_t>(y0 - cx);
        if (s16(dx) - s16(bp) <= 0)
            return false;
        c.c8 = bp;
        c.cc = static_cast<std::uint16_t>(dx - bp);
        c.ce = static_cast<std::uint16_t>(c.ce + 2);
        return true;
    }
    const auto bp1 = static_cast<std::uint16_t>(y1 - cx);
    if (s16(bp1) - s16(dx) < 0) {
        const auto bp = static_cast<std::uint16_t>(bp1 - dx);
        if (s16(dx) + s16(bp) <= 0)
            return false;
        c.cc = static_cast<std::uint16_t>(dx + bp);
        c.ce = static_cast<std::uint16_t>(c.ce + 4);
        return true;
    }
    c.cc = dx;
    return true;
}

// DS:SI → ES:DI with 16-bit offsets (wrap inside the segments like lodsb/stosb).
struct Raw {
    core::DosMemory& m;
    std::uint16_t ds, si, es, di;
    std::uint8_t load() { return m.u8(ds, si++); }
    void copy() { m.set8(es, di++, m.u8(ds, si++)); }
    // movsw: a word access at offset FFFFh reaches linear address seg·16 + 10000h with its high
    // byte (as in the emulator and DOSBox; a 286+ would raise #GP). UNVERIFIED on hardware.
    void copy_word()
    {
        const std::uint32_t s = ds * 16u + si, d = es * 16u + di;
        m.b(d) = m.b(s);
        m.b(d + 1) = m.b(s + 1);
        si = static_cast<std::uint16_t>(si + 2);
        di = static_cast<std::uint16_t>(di + 2);
    }
};

// orig: XP01 2EA0:039B blit_rows / 03C3 (with source skip DX per row) – BL bytes (word copy
// plus odd byte) × BH rows, BP added to DI per row. Original quirk: width and rows are bytes
// (w & FFh; rows 0 = 256); width 1 uses CX = BH (0 = 65536 rows).
void blit_rows(Raw& r, std::uint8_t bl, std::uint8_t bh, std::uint16_t bp, bool skip, std::uint16_t dx)
{
    const bool odd = bl & 1;
    const std::uint8_t half = static_cast<std::uint8_t>(bl >> 1);
    if (odd && half == 0) {
        std::uint16_t cx = bh;
        do {
            r.copy();
            r.di = static_cast<std::uint16_t>(r.di + bp);
            if (skip)
                r.si = static_cast<std::uint16_t>(r.si + dx);
        } while (--cx);
        return;
    }
    do {
        for (std::uint16_t n = half; n; --n)
            r.copy_word();
        if (odd)
            r.copy();
        r.di = static_cast<std::uint16_t>(r.di + bp);
        if (skip)
            r.si = static_cast<std::uint16_t>(r.si + dx);
    } while (--bh);
}

// orig: XP01 2EA0:04E1 / 0505 (with source skip) – raw rows, colour 0 transparent. CX = BL per
// row (0 = 65536 pixels), BH rows (0 = 256).
void transparent_rows(Raw& r, std::uint8_t bl, std::uint8_t bh, std::uint16_t bp, bool skip, std::uint16_t dx)
{
    do {
        std::uint16_t cx = bl;
        do {
            const std::uint8_t a = r.load();
            if (a)
                r.m.set8(r.es, r.di, a);
            ++r.di;
        } while (--cx);
        r.di = static_cast<std::uint16_t>(r.di + bp);
        if (skip)
            r.si = static_cast<std::uint16_t>(r.si + dx);
    } while (--bh);
}

// orig: XP01 2EA0 tables CS:0082 (opaque: 02AB…0364) and CS:00A2 (transparent: 03F1…04AA),
// indexed by the clip flags; top cuts advance DI/SI by 037F/04C5 (low words of the products).
void raw_clipped(Raw& r, const Clip& c, std::uint16_t pitch, bool transparent)
{
    std::uint16_t bx = 0, bp = 0, dx = 0;
    std::uint16_t rows = 0;
    bool skip = false;
    auto top = [&] {
        bx = c.d0;
        bp = pitch;
        r.di = static_cast<std::uint16_t>(r.di + static_cast<std::uint16_t>(c.c8 * bp));
        r.si = static_cast<std::uint16_t>(r.si + static_cast<std::uint16_t>(c.c8 * bx));
    };
    switch (c.ce) {
    case 0:
        bx = c.d0;
        bp = static_cast<std::uint16_t>(pitch - bx);
        rows = c.d2;
        break;
    case 2:
        top();
        bp = static_cast<std::uint16_t>(bp - bx);
        rows = c.cc;
        break;
    case 4:
        bx = c.d0;
        bp = static_cast<std::uint16_t>(pitch - bx);
        rows = c.cc;
        break;
    case 8:
    case 12:
        dx = c.c6;
        r.si = static_cast<std::uint16_t>(r.si + dx);
        r.di = static_cast<std::uint16_t>(r.di + dx);
        bx = c.ca;
        bp = static_cast<std::uint16_t>(pitch - bx);
        rows = c.cc;
        skip = true;
        break;
    case 10:
        top();
        dx = c.c6;
        r.si = static_cast<std::uint16_t>(r.si + dx);
        r.di = static_cast<std::uint16_t>(r.di + dx);
        bx = static_cast<std::uint16_t>(bx - dx);
        bp = static_cast<std::uint16_t>(bp - bx);
        rows = c.cc;
        skip = true;
        break;
    case 16:
    case 20:
        bx = c.ca;
        dx = static_cast<std::uint16_t>(c.d0 - bx);
        bp = static_cast<std::uint16_t>(pitch - bx);
        rows = c.cc;
        skip = true;
        break;
    case 18:
        top();
        dx = static_cast<std::uint16_t>(c.d0 - c.ca);
        bx = static_cast<std::uint16_t>(bx - dx);
        bp = static_cast<std::uint16_t>(bp - bx);
        rows = c.cc;
        skip = true;
        break;
    default: // 037E / 04C4: ret
        return;
    }
    const auto bl = static_cast<std::uint8_t>(bx), bh = static_cast<std::uint8_t>(rows);
    if (transparent)
        transparent_rows(r, bl, bh, bp, skip, dx);
    else
        blit_rows(r, bl, bh, bp, skip, dx);
}

// Common entry of 0E5F/0EC3: ES:DI = target + y·pitch + x (16 bit), header w/h/type at +0/+2/+4,
// pixels at +8. False when clip_compute rejects the image.
bool raw_setup(Program& x, FarPtr st, std::int16_t px, std::int16_t py, FarPtr spr, Raw& r, Clip& c, std::uint8_t& type)
{
    const FarPtr dst = x.ptr(st, kDst);
    const std::uint16_t pitch = x.w(st, kPitch);
    r.ds = spr.seg;
    r.si = spr.off;
    r.es = dst.seg;
    r.di = static_cast<std::uint16_t>(dst.off + static_cast<std::uint16_t>(pitch * static_cast<std::uint16_t>(py)) +
                                      static_cast<std::uint16_t>(px));
    const std::uint16_t wd = x.mem.u16(r.ds, r.si), ht = x.mem.u16(r.ds, static_cast<std::uint16_t>(r.si + 2));
    type = x.mem.u8(r.ds, static_cast<std::uint16_t>(r.si + 4));
    r.si = static_cast<std::uint16_t>(r.si + 8);
    return clip16(x, st, static_cast<std::uint16_t>(px), wd, static_cast<std::uint16_t>(py), ht, c);
}

} // namespace

// orig: XP01 2EA0:0E5F sprite_draw_clip(x, y, spr) – type 0 opaque, 1 row-packed (gfx model,
// verified), ≥ 2 raw transparent. Returns 1 (outside, type 0/1) or 0 (type ≥ 2).
std::int16_t Program::sprite_draw_clip(std::int16_t x, std::int16_t y, FarPtr spr)
{
    Raw r{mem, 0, 0, 0, 0};
    Clip c;
    std::uint8_t type = 0;
    if (!raw_setup(*this, sprite_state_ptr(0), x, y, spr, r, c, type))
        return 1;
    if (type == 1)
        return static_cast<std::int16_t>(gfx::sprite_draw_clip(sprite_target(), x, y, sprite_bytes(spr)));
    raw_clipped(r, c, w(sprite_state_ptr(0), kPitch), type != 0);
    return type == 0 ? 1 : 0;
}

// orig: XP01 2EA0:0EC3 sprite_draw_clip_tr(x, y, spr) – type 0 raw transparent (returns 0),
// every other type row-packed (returns 1).
std::int16_t Program::sprite_draw_clip_tr(std::int16_t x, std::int16_t y, FarPtr spr)
{
    Raw r{mem, 0, 0, 0, 0};
    Clip c;
    std::uint8_t type = 0;
    if (!raw_setup(*this, sprite_state_ptr(0), x, y, spr, r, c, type))
        return 1;
    if (type != 0)
        return static_cast<std::int16_t>(gfx::sprite_draw_clip_tr(sprite_target(), x, y, sprite_bytes(spr)));
    raw_clipped(r, c, w(sprite_state_ptr(0), kPitch), true);
    return 0;
}

// orig: XP01 2EA0:0F16 sprite_draw(x, y, spr) – no clipping; type 0 via blit_rows (w & FFh,
// rows h & FFh), every other type row-packed.
void Program::sprite_draw(std::int16_t x, std::int16_t y, FarPtr spr)
{
    if (b(spr, 4) != 0) {
        gfx::sprite_draw(sprite_target(), x, y, sprite_bytes(spr));
        return;
    }
    const FarPtr st = sprite_state_ptr(0);
    const FarPtr dst = ptr(st, kDst);
    const std::uint16_t pitch = w(st, kPitch);
    Raw r{mem, spr.seg, static_cast<std::uint16_t>(spr.off + 8), dst.seg, 0};
    r.di = static_cast<std::uint16_t>(dst.off + static_cast<std::uint16_t>(x) + static_cast<std::uint16_t>(pitch * static_cast<std::uint16_t>(y)));
    const std::uint16_t wd = w(spr, 0), ht = w(spr, 2);
    blit_rows(r, static_cast<std::uint8_t>(wd), static_cast<std::uint8_t>(ht), static_cast<std::uint16_t>(pitch - wd), false, 0);
}

// orig: XP01 2EA0:0F74 text_draw_char(x, y, c) – one-character string (on the stack in the
// original, here scratch D000:0900).
void Program::text_draw_char(std::int16_t x, std::int16_t y, std::uint8_t c)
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
void Program::text_draw(std::int16_t x, std::int16_t y, FarPtr s)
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
std::int16_t Program::text_width(FarPtr s)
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
std::int16_t Program::char_width(std::uint8_t c)
{
    const FarPtr font = ptr(sprite_state_ptr(0), kFont);
    const std::uint16_t i = static_cast<std::uint16_t>(c - w(font, 2));
    if (c < w(font, 2) || i >= w(font, 4))
        return 0;
    return static_cast<std::int16_t>(w(font + 0xC, static_cast<std::uint16_t>(i << 3)));
}

// orig: XP01 2EA0:108C font_state – pointer to CS:0F6A
FarPtr Program::font_state() const
{
    return sprite_state_ptr(0xF6A);
}

// orig: XP01 2EA0:1175 sprite_recolor(spr, delta) / 1143 (near) – adds delta to every pixel
// byte of a sprite. Type 0: w·h bytes; packed: the opcode stream of the row format (jump
// table CS:1092, opcode in the high byte of each word). Opcode 0Eh leaves BH = 0, so a later
// full row (04h) uses only the low byte of the width (as in the original).
void Program::sprite_recolor(FarPtr spr, std::uint8_t delta)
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
