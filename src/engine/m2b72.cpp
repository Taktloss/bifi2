// Bi-Fi 2 source port – XP01 module 2B72 / XP00 19D4 (assembler): drawing surface primitives on the
// memory image. The current surface lives in the code segment as in the original
// (CS:02EE far pixels, CS:02F2 width = pitch, CS:02F4 height). No clipping; offsets wrap
// inside the surface segment. Doc: docs/formats/sprite.md (Zeichenfläche).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/program.h"

namespace bifi::engine {

namespace {
constexpr std::uint16_t kPix = 0x02EE, kW = 0x02F2, kH = 0x02F4;
}

FarPtr Program::surf_state() const { return {surf_shift_, surf_seg_}; } // XP00: CS:027E… (−70h)

// "shr cx,1; rep movsw; adc cx,cx; rep movsb" – n bytes, offsets advance and wrap.
void Program::rep_movs(FarPtr& src, FarPtr& dst, std::uint16_t n)
{
    for (std::uint16_t i = 0; i < n; ++i) {
        setb(dst, 0, b(src));
        ++src.off;
        ++dst.off;
    }
}

void Program::rep_stos(FarPtr& dst, std::uint8_t v, std::uint16_t n)
{
    for (std::uint16_t i = 0; i < n; ++i) {
        setb(dst, 0, v);
        ++dst.off;
    }
}

FarPtr Program::surf_at(std::uint16_t x, std::uint16_t y) const
{
    FarPtr s = surf_state();
    FarPtr p = ptr(s, kPix);
    return p + static_cast<std::uint16_t>(y * w(s, kW) + x);
}

// orig: XP01 2B72:0008 surf_get_image(x, y, w, h, dst) – writes w, h and the pixels.
void Program::surf_get_image(std::uint16_t x, std::uint16_t y, std::uint16_t wd, std::uint16_t ht, FarPtr dst)
{
    std::uint16_t skip = static_cast<std::uint16_t>(w(surf_state(), kW) - wd);
    FarPtr si = surf_at(x, y);
    setw(dst, 0, wd);
    setw(dst, 2, ht);
    dst.off += 4;
    do {
        rep_movs(si, dst, wd);
        si.off += skip;
    } while (--ht);
}

// orig: XP01 2B72:0048 surf_put_image(x, y, img) – opaque.
void Program::surf_put_image(std::uint16_t x, std::uint16_t y, FarPtr img)
{
    std::uint16_t wd = w(img), ht = w(img, 2);
    std::uint16_t skip = static_cast<std::uint16_t>(w(surf_state(), kW) - wd);
    FarPtr di = surf_at(x, y);
    img.off += 4;
    do {
        rep_movs(img, di, wd);
        di.off += skip;
    } while (--ht);
}

// orig: XP01 2B72:0082 surf_put_image_part(x, y, img, sx, sy, w, h)
void Program::surf_put_image_part(std::uint16_t x, std::uint16_t y, FarPtr img, std::uint16_t sx, std::uint16_t sy,
                               std::uint16_t wd, std::uint16_t ht)
{
    std::uint16_t iw = w(img);
    FarPtr si = img + static_cast<std::uint16_t>(4 + sx + sy * iw);
    std::uint16_t skip = static_cast<std::uint16_t>(w(surf_state(), kW) - wd);
    std::uint16_t sskip = static_cast<std::uint16_t>(iw - wd);
    FarPtr di = surf_at(x, y);
    do {
        rep_movs(si, di, wd);
        di.off += skip;
        si.off += sskip;
    } while (--ht);
}

// orig: XP01 2B72:00D2 surf_fill_rect(x, y, w, h, color)
void Program::surf_fill_rect(std::uint16_t x, std::uint16_t y, std::uint16_t wd, std::uint16_t ht, std::uint8_t c)
{
    std::uint16_t skip = static_cast<std::uint16_t>(w(surf_state(), kW) - wd);
    FarPtr di = surf_at(x, y);
    do {
        rep_stos(di, c, wd);
        di.off += skip;
    } while (--ht);
}

// orig: XP01 2B72:010A surf_clear(color) – h·w bytes (16 bit) from the surface start.
void Program::surf_clear(std::uint8_t c)
{
    FarPtr s = surf_state();
    FarPtr di = ptr(s, kPix);
    rep_stos(di, c, static_cast<std::uint16_t>(w(s, kH) * w(s, kW)));
}

// orig: XP01 2B72:0130 vga_wait_vretrace – end of the current retrace, then its start.
void Program::vga_wait_vretrace()
{
    if (hw_vretrace)
        hw_vretrace();
}

// orig: XP01 2B72:0140 surf_hline(x, y, len, color)
void Program::surf_hline(std::uint16_t x, std::uint16_t y, std::uint16_t len, std::uint8_t c)
{
    FarPtr di = surf_at(x, y);
    rep_stos(di, c, len);
}

// orig: XP01 2B72:0170 surf_vline(x, y, len, color) – "loop": len 0 draws 65536 pixels.
void Program::surf_vline(std::uint16_t x, std::uint16_t y, std::uint16_t len, std::uint8_t c)
{
    std::uint16_t pitch = w(surf_state(), kW);
    FarPtr di = surf_at(x, y);
    do {
        setb(di, 0, c);
        di.off += pitch;
    } while (--len);
}

// orig: XP01 2B72:019A surf_get(desc) – {w, h, far pixels}.
void Program::surf_get(FarPtr desc)
{
    FarPtr s = surf_state();
    setw(desc, 0, w(s, kW));
    setw(desc, 2, w(s, kH));
    setw(desc, 4, w(s, kPix));
    setw(desc, 6, w(s, kPix + 2));
}

// orig: XP01 2B72:01BA surf_blit_to_screen(sx, sy, w, h, dx, dy) – to A000 with pitch 320;
// the destination row uses only the low byte of dy (ah = dy, di = ah·256 + ah·64).
void Program::surf_blit_to_screen(std::uint16_t sx, std::uint16_t sy, std::uint16_t wd, std::uint16_t ht,
                               std::uint16_t dx, std::uint16_t dy)
{
    std::uint16_t skip = static_cast<std::uint16_t>(w(surf_state(), kW) - wd);
    FarPtr si = surf_at(sx, sy);
    std::uint16_t row = static_cast<std::uint16_t>((dy & 0xFF) << 8);
    FarPtr di{static_cast<std::uint16_t>(row + (row >> 2) + dx), 0xA000};
    std::uint16_t dskip = static_cast<std::uint16_t>(320 - wd);
    do {
        rep_movs(si, di, wd);
        di.off += dskip;
        si.off += skip;
    } while (--ht);
}

// orig: XP01 2B72:0224 surf_set(desc) – NULL selects the screen (A000:0000, 320×200).
void Program::surf_set(FarPtr desc)
{
    FarPtr s = surf_state();
    if (desc.null()) {
        setw(s, kW, 0x140);
        setw(s, kH, 0xC8);
        setptr(s, kPix, {0, 0xA000});
        return;
    }
    setw(s, kW, w(desc));
    setw(s, kH, w(desc, 2));
    setptr(s, kPix, ptr(desc, 4));
}

// orig: XP01 2B72:026A surf_frame_rect(x, y, w, h, color) – w or h of 2 lets the "dec
// bp / jne" side loop run 65536 times as in the original.
void Program::surf_frame_rect(std::uint16_t x, std::uint16_t y, std::uint16_t wd, std::uint16_t ht, std::uint8_t c)
{
    std::uint16_t skip = static_cast<std::uint16_t>(w(surf_state(), kW) - wd);
    FarPtr di = surf_at(x, y);
    std::uint16_t inner = static_cast<std::uint16_t>(wd - 2);
    std::uint16_t rows = static_cast<std::uint16_t>(ht - 2);
    setb(di, 0, c);
    ++di.off;
    rep_stos(di, c, inner);
    setb(di, 0, c);
    ++di.off;
    di.off += skip;
    do {
        setb(di, 0, c);
        di.off += static_cast<std::uint16_t>(inner + 1);
        setb(di, 0, c);
        di.off += static_cast<std::uint16_t>(skip + 1);
    } while (--rows);
    setb(di, 0, c);
    ++di.off;
    rep_stos(di, c, inner);
    setb(di, 0, c);
    ++di.off;
}

} // namespace bifi::engine
