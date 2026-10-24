// Bi-Fi 2 source port – drawing surface primitives (XP01 2B72). Literal ports; verified by
// emulation (tests/re/test_surface_vs_original.py).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "gfx/surface.h"

namespace bifi::gfx {

namespace {
inline std::uint16_t u16(int v) { return static_cast<std::uint16_t>(v); }
} // namespace

void Surfaces::put(std::uint16_t off, std::uint8_t v)
{
    if (off < cur_.size)
        cur_.pixels[off] = v;
}

std::uint8_t Surfaces::at(std::uint16_t off) const
{
    return off < cur_.size ? cur_.pixels[off] : 0;
}

template <typename Src>
void Surfaces::store_run(std::uint16_t& di, std::uint16_t n, Src&& src)
{
    for (std::uint16_t i = 0; i < n / 2; ++i) {
        std::uint8_t b0 = src(), b1 = src();
        put(di, b0);
        if (di != 0xFFFF)
            put(static_cast<std::uint16_t>(di + 1), b1); // else: beyond the segment
        di = static_cast<std::uint16_t>(di + 2);
    }
    if (n & 1)
        put(di++, src());
}

// orig: XP01 2B72:0224 surf_set
void Surfaces::set(const Surface* s)
{
    if (s)
        cur_ = *s;
    else
        cur_ = Surface{vga_.data(), vga_.size(), 320, 200};
}

// orig: XP01 2B72:0008 surf_get_image – writes w, h, then h rows of w pixels.
void Surfaces::get_image(int x, int y, int w, int h, std::span<std::uint8_t> dst) const
{
    std::uint16_t si = offset(x, y);
    std::size_t di = 0;
    auto out = [&](std::uint8_t v) {
        if (di < dst.size())
            dst[di] = v;
        ++di;
    };
    out(static_cast<std::uint8_t>(w)), out(static_cast<std::uint8_t>(u16(w) >> 8));
    out(static_cast<std::uint8_t>(h)), out(static_cast<std::uint8_t>(u16(h) >> 8));
    const std::uint16_t skip = u16(cur_.w - w);
    std::uint16_t rows = u16(h);
    do {
        for (std::uint16_t i = 0; i < u16(w) / 2; ++i) { // movsw: word read at 0xFFFF does not wrap
            out(at(si));
            out(si != 0xFFFF ? at(u16(si + 1)) : 0);
            si = u16(si + 2);
        }
        if (u16(w) & 1)
            out(at(si++));
        si = u16(si + skip);
    } while (--rows); // dec ax; jne (h = 0 runs 65536 times, as in the original)
}

// orig: XP01 2B72:0048 surf_put_image – opaque, image = {w, h, pixels} (no type byte).
void Surfaces::put_image(int x, int y, std::span<const std::uint8_t> img)
{
    if (img.size() < 4)
        return;
    std::uint16_t di = offset(x, y);
    std::uint16_t w = u16(img[0] | img[1] << 8), rows = u16(img[2] | img[3] << 8);
    std::size_t si = 4;
    const std::uint16_t skip = u16(cur_.w - w);
    do {
        store_run(di, w, [&] { return si < img.size() ? img[si++] : std::uint8_t{0}; });
        di = u16(di + skip);
    } while (--rows);
}

// orig: XP01 2B72:0082 surf_put_image_part – copies a w×h part at (sx, sy) of the image.
void Surfaces::put_image_part(int x, int y, std::span<const std::uint8_t> img, int sx, int sy, int w, int h)
{
    if (img.size() < 4)
        return;
    std::uint16_t di = offset(x, y);
    std::uint16_t iw = u16(img[0] | img[1] << 8);
    std::uint16_t si = u16(4 + sx + static_cast<std::uint16_t>(u16(sy) * iw));
    const std::uint16_t dskip = u16(cur_.w - w), sskip = u16(iw - w);
    std::uint16_t rows = u16(h);
    do {
        store_run(di, u16(w), [&] {
            std::uint8_t v = si < img.size() ? img[si] : 0;
            si = u16(si + 1);
            return v;
        });
        di = u16(di + dskip);
        si = u16(si + sskip);
    } while (--rows);
}

// orig: XP01 2B72:00D2 surf_fill_rect
void Surfaces::fill_rect(int x, int y, int w, int h, int color)
{
    std::uint16_t di = offset(x, y);
    const std::uint16_t skip = u16(cur_.w - w);
    std::uint16_t rows = u16(h);
    const auto c = static_cast<std::uint8_t>(color);
    do {
        store_run(di, u16(w), [c] { return c; });
        di = u16(di + skip);
    } while (--rows);
}

// orig: XP01 2B72:010A surf_clear – w·h bytes (16-bit product).
void Surfaces::clear(int color)
{
    std::uint16_t di = 0;
    const auto c = static_cast<std::uint8_t>(color);
    store_run(di, u16(cur_.w * cur_.h), [c] { return c; });
}

// orig: XP01 2B72:0140 surf_hline
void Surfaces::hline(int x, int y, int len, int color)
{
    std::uint16_t di = offset(x, y);
    const auto c = static_cast<std::uint8_t>(color);
    store_run(di, u16(len), [c] { return c; });
}

// orig: XP01 2B72:0170 surf_vline – "loop": len 0 draws 65536 pixels, as in the original.
void Surfaces::vline(int x, int y, int len, int color)
{
    std::uint16_t di = offset(x, y);
    std::uint16_t cx = u16(len);
    do {
        put(di, static_cast<std::uint8_t>(color));
        di = u16(di + cur_.w);
    } while (--cx);
}

// orig: XP01 2B72:01BA surf_blit_to_screen – destination is the VGA screen (pitch 320); only
// the low byte of dy is used.
void Surfaces::blit_to_screen(int sx, int sy, int w, int h, int dx, int dy)
{
    std::uint16_t si = offset(sx, sy);
    std::uint16_t di = u16((dy & 0xFF) * 320 + dx);
    const std::uint16_t sskip = u16(cur_.w - w), dskip = u16(320 - w);
    std::uint16_t rows = u16(h);
    // UNVERIFIED corner: word accesses at 0xFFFF are treated byte-wise here.
    do {
        for (std::uint16_t i = 0; i < u16(w); ++i)
            vga_[di++] = at(si++);
        di = u16(di + dskip);
        si = u16(si + sskip);
    } while (--rows);
}

// orig: XP01 2B72:026A surf_frame_rect – outline; w, h counted with 2 subtracted (as in the
// original: w or h < 2 underflows).
void Surfaces::frame_rect(int x, int y, int w, int h, int color)
{
    auto c = static_cast<std::uint8_t>(color);
    std::uint16_t di = offset(x, y);
    const std::uint16_t skip = u16(cur_.w - w);
    const std::uint16_t inner = u16(w - 2);
    std::uint16_t rows = u16(h - 2);
    auto line = [&] {
        put(di++, c);
        for (std::uint16_t i = 0; i < inner; ++i)
            put(di++, c);
        put(di++, c);
    };
    line();
    di = u16(di + skip);
    do {
        put(di++, c);
        di = u16(di + inner);
        put(di++, c);
        di = u16(di + skip);
    } while (--rows);
    line();
}

} // namespace bifi::gfx
