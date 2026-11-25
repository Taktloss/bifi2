// Bi-Fi 2 source port – XP01 module 1DE4 (assembler): image effects for transitions
// (grey mapping, mosaic, interlaced bands, rectangle helpers). Doc: docs/modules/frameloop.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {

// orig: XP01 1DE4:0022 lerp8 – a + (b − a)·t/256, rounded over bit 7 of the product
// (bits 8..23 of the 32-bit product, 16-bit result); t = 0 gives a.
std::uint16_t lerp8(std::uint16_t a, std::uint16_t bv, std::uint16_t t)
{
    if (t == 0)
        return a;
    auto scaled = [t](std::uint16_t diff) {
        std::uint32_t prod = static_cast<std::uint32_t>(diff) * t;
        return static_cast<std::uint16_t>((prod >> 8) + ((prod >> 7) & 1));
    };
    if (a > bv)
        return static_cast<std::uint16_t>(a - scaled(static_cast<std::uint16_t>(a - bv)));
    return static_cast<std::uint16_t>(a + scaled(static_cast<std::uint16_t>(bv - a)));
}

// orig: XP01 1DE4:001C lerp8_clamp – t >= 256 gives b.
std::uint16_t lerp8_clamp(std::uint16_t a, std::uint16_t bv, std::uint16_t t)
{
    return t >= 0x100 ? bv : lerp8(a, bv, t);
}

} // namespace

// orig: XP01 1DE4:004E rect_lerp(r, t) – +10/+12 = lerp(+0→+6, +2→+8); s = lerp(+4→+A);
// +14/+16 = lerp(0→+C, s), lerp(0→+E, s) without clamping; returns +14 if +16 != 0, else 0.
std::uint16_t Program::rect_lerp(FarPtr r, std::uint16_t t)
{
    setw(r, 0x10, lerp8_clamp(w(r, 0), w(r, 6), t));
    setw(r, 0x12, lerp8_clamp(w(r, 2), w(r, 8), t));
    std::uint16_t s = lerp8_clamp(w(r, 4), w(r, 0xA), t);
    std::uint16_t a = lerp8(0, w(r, 0xC), s);
    setw(r, 0x14, a);
    std::uint16_t c = lerp8(0, w(r, 0xE), s);
    setw(r, 0x16, c);
    return c ? a : 0;
}

// orig: XP01 1DE4:00A0 / XP00 1215:009E span_image_blit(img, surf) – after the retrace: img+4 = {skip0,
// count, count × {byte skip, byte length, pixels}} onto the surface pixels (desc +4).
void Program::span_image_blit(FarPtr img, FarPtr surf)
{
    vga_wait_vretrace();
    FarPtr di = ptr(surf, 4);
    FarPtr si = img + 4;
    di.off += w(si);
    std::uint16_t n = w(si, 2);
    si.off += 4;
    while (n) {
        std::uint16_t v = w(si);
        si.off += 2;
        rep_movs(si, di, v >> 8);
        di.off += v & 0xFF;
        --n;
    }
}

// orig: XP01 1DE4:00D7 checker_fill(x, y, w, h, surf) – colour 0 on every second pixel,
// rows alternate between even and odd columns. Width 0/1 still writes (row A) or skips
// (row B) one pixel, as the original's "shr cx,1 / je" path does.
void Xp01::checker_fill(std::uint16_t x, std::uint16_t y, std::uint16_t wd, std::uint16_t ht, FarPtr surf)
{
    std::uint16_t pitch = w(surf);
    FarPtr di = ptr(surf, 4) + static_cast<std::uint16_t>(x + y * pitch);
    std::uint16_t skip = static_cast<std::uint16_t>(pitch - wd);
    std::uint16_t half = wd >> 1;
    bool odd = wd & 1;
    for (;;) {
        // row A: pixels 0, 2, 4, …
        if (half == 0) {
            setb(di, 0, 0);
            ++di.off;
        } else {
            for (std::uint16_t i = 0; i < half; ++i) {
                setb(di, 0, 0);
                di.off += 2;
            }
            if (odd) {
                setb(di, 0, 0);
                ++di.off;
            }
        }
        di.off += skip;
        if (--ht == 0)
            return;
        // row B: pixels 1, 3, 5, …
        if (half == 0) {
            ++di.off;
        } else {
            for (std::uint16_t i = 0; i < half; ++i) {
                setb(di, 1, 0);
                di.off += 2;
            }
            if (odd)
                ++di.off;
        }
        di.off += skip;
        if (--ht == 0)
            return;
    }
}

// orig: XP01 1DE4:0123 rect_set_bit7(x, y, w, h, surf) – pixels |= 80h (upper, dimmed half
// of the palette).
void Xp01::rect_set_bit7(std::uint16_t x, std::uint16_t y, std::uint16_t wd, std::uint16_t ht, FarPtr surf)
{
    std::uint16_t pitch = w(surf);
    FarPtr di = ptr(surf, 4) + static_cast<std::uint16_t>(x + y * pitch);
    std::uint16_t skip = static_cast<std::uint16_t>(pitch - wd);
    do {
        std::uint16_t cx = wd;
        do {
            setb(di, 0, b(di) | 0x80);
            ++di.off;
        } while (--cx);
        di.off += skip;
    } while (--ht);
}

// orig: XP01 1DE4:0158 image_to_grey(rgb, base, src, dst) – table over 256 colours:
// base + ((20r + 36g + 8b) >> 8) with sign-extended components (cbw), then every pixel of
// the image {w, h, pixels} through it ("xlat ss:"; w·h of 0 runs 65536 times).
void Xp01::image_to_grey(FarPtr rgb, std::uint16_t base, FarPtr src, FarPtr dst)
{
    std::uint8_t table[256];
    for (int i = 0; i < 256; ++i) {
        auto c = [&](int k) { return static_cast<std::uint16_t>(static_cast<std::int8_t>(b(rgb, i * 3 + k))); };
        std::uint16_t v = static_cast<std::uint16_t>((5 * c(0) + 9 * c(1) + 2 * c(2)) << 2);
        table[i] = static_cast<std::uint8_t>((v >> 8) + base);
    }
    std::uint16_t wd = w(src), ht = w(src, 2);
    setw(dst, 0, wd);
    setw(dst, 2, ht);
    std::uint16_t cx = static_cast<std::uint16_t>(wd * ht);
    std::uint16_t i = 4;
    do {
        setb(dst, i, table[b(src, i)]);
        ++i;
    } while (--cx);
}

// orig: XP01 1DE4:01B7 image_mosaic(src, dst, bw, bh) – every bw×bh block (clipped at the
// right and bottom edges) becomes the mean of its pixel indices (32-bit sum / count).
void Xp01::image_mosaic(FarPtr src, FarPtr dst, std::uint16_t bw, std::uint16_t bh)
{
    const std::uint16_t width = w(src), height = w(src, 2);
    setw(dst, 0, width);
    setw(dst, 2, height);
    FarPtr si = src + 4, di = dst + 4;
    std::uint16_t remw = width, remh = height;
    const std::uint16_t rowstep = static_cast<std::uint16_t>((bh - 1) * width); // [bp-8]
    for (;;) {
        std::uint16_t cw = bw < remw ? bw : remw;
        std::uint16_t ch = bh < remh ? bh : remh;
        const std::uint16_t skip = static_cast<std::uint16_t>(width - cw);
        const std::uint16_t count = static_cast<std::uint16_t>(cw * ch);
        std::uint32_t sum = 0;
        FarPtr s = si;
        std::uint16_t rows = ch;
        do {
            std::uint16_t cx = cw;
            do {
                sum += b(s);
                ++s.off;
            } while (--cx);
            s.off += skip;
        } while (--rows);
        if (count == 0)
            throw std::logic_error("image_mosaic: division by zero (UNVERIFIED path)");
        auto mean = static_cast<std::uint8_t>(sum / count);
        FarPtr d = di;
        rows = ch;
        do {
            rep_stos(d, mean, cw);
            d.off += skip;
        } while (--rows);
        di.off += cw;
        si.off += cw;
        remw = static_cast<std::uint16_t>(remw - cw);
        if (remw != 0) // "sub; ja" (cw <= remw, so no borrow)
            continue;
        remw = width;
        di.off += rowstep;
        si.off += rowstep;
        std::uint16_t old = remh;
        remh = static_cast<std::uint16_t>(remh - bh);
        if (old > bh)
            continue;
        return;
    }
}

// orig: XP01 1DE4:0258 image_add_rect(img, x, y, w, h, delta) – adds delta to the pixel
// indices of a rectangle in an image {w, h, pixels}.
void Xp01::image_add_rect(FarPtr img, std::uint16_t x, std::uint16_t y, std::uint16_t wd, std::uint16_t ht,
                          std::uint8_t delta)
{
    std::uint16_t width = w(img);
    FarPtr si = img + static_cast<std::uint16_t>(4 + width * y + x);
    std::uint16_t skip = static_cast<std::uint16_t>(width - wd);
    do {
        std::uint16_t cx = wd;
        do {
            setb(si, 0, static_cast<std::uint8_t>(b(si) + delta));
            ++si.off;
        } while (--cx);
        si.off += skip;
    } while (--ht);
}

// orig: XP01 1DE4:0289 copy_band_interlaced(src, dst, w) – after the retrace, 64 rows of w
// bytes with a stride of 640 (every second line). An odd, equally aligned source copies
// its first byte separately (w = 0 then copies 65536 bytes per row, as the original).
void Xp01::copy_band_interlaced(FarPtr src, FarPtr dst, std::uint16_t wd)
{
    const std::uint16_t stride = static_cast<std::uint16_t>(0x280 - wd);
    vga_wait_vretrace();
    const bool same_parity = ((src.off ^ dst.off) & 1) == 0;
    for (int row = 0; row < 0x40; ++row) {
        if (same_parity && (src.off & 1)) {
            rep_movs(src, dst, 1);
            rep_movs(src, dst, static_cast<std::uint16_t>(wd - 1)); // "dec bx" once: w 0 → 1 + 0xFFFF
        } else {
            rep_movs(src, dst, wd);
        }
        src.off += stride;
        dst.off += stride;
    }
}

// orig: XP01 1DE4:02EA clear_band_interlaced(dst, w) – like copy_band_interlaced with 0.
void Xp01::clear_band_interlaced(FarPtr dst, std::uint16_t wd)
{
    const std::uint16_t stride = static_cast<std::uint16_t>(0x280 - wd);
    vga_wait_vretrace();
    const bool odd = dst.off & 1;
    for (int row = 0; row < 0x40; ++row) {
        if (odd) {
            rep_stos(dst, 0, 1);
            rep_stos(dst, 0, static_cast<std::uint16_t>(wd - 1));
        } else {
            rep_stos(dst, 0, wd);
        }
        dst.off += stride;
    }
}

} // namespace bifi::engine
