// Bi-Fi 2 source port – XP01 module 1B7E: screen output, transitions and fade-in effects.
// Engine buffer: far pointer DS:1D24 to a descriptor {w, h, far pixels} followed by the
// pixels (+8); DS:02C4 = far pointer to the screen. Doc: docs/modules/frameloop.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
const FarPtr kTransPal{0x0880, core::kScratchSeg};    // room_transition: bp-3Ah (16 colours)
const FarPtr kTransScaled{0x08B0, core::kScratchSeg}; // room_transition: bp-6Ah
} // namespace

// The engine buffer descriptor gets its normal shape back: 320×200, pixels at +8, selected
// as the drawing surface (end of room_transition and screen_curtain_in).
void Xp01::engine_buffer_reset()
{
    FarPtr d = ds.ptr(0x1D24);
    setw(d, 0, 0x140);
    setw(d, 2, 0xC8);
    setptr(d, 4, d + 8);
    surf_set(d);
}

// orig: XP01 1B7E:000E screen_present – dirty spans from the engine buffer to A000. With a
// visible cursor over a dirty area the cursor is drawn into the buffer for the copy (its
// background saved in the current cursor buffer first) and removed again; no retrace wait.
void Xp01::screen_present()
{
    dirty_build_spans();
    const FarPtr scr{0, 0xA000};
    if (!(ds.u16(0x3B6) & 1)) {
        dirty_copy_spans(ptr(ds.ptr(0x1D24), 4), scr);
        return;
    }
    cursor_freeze();
    FarPtr f = ds.ptr(0x3CC);
    if (dirty_test(static_cast<std::int16_t>(ds.u16(0x48E)), static_cast<std::int16_t>(ds.u16(0x490)),
                   static_cast<std::int16_t>(w(f)), static_cast<std::int16_t>(w(f, 2)))) {
        FarPtr bg = ds.ptr(static_cast<std::uint16_t>(ds.u16(0x458) + 0x45A));
        cursor_save_bg_from(bg, ptr(ds.ptr(0x1D24), 4));
        cursor_draw_to(ds.ptr(0x3CC), ptr(ds.ptr(0x1D24), 4));
        dirty_copy_spans(ptr(ds.ptr(0x1D24), 4), scr);
        bg = ds.ptr(static_cast<std::uint16_t>(ds.u16(0x458) + 0x45A));
        cursor_draw_to(bg, ptr(ds.ptr(0x1D24), 4));
    } else {
        dirty_copy_spans(ptr(ds.ptr(0x1D24), 4), scr);
    }
    cursor_unfreeze();
}

// orig: XP01 1B7E:00F0 gfx_state_save(buf) – 32 bytes: surface (surf_get), engine buffer
// descriptor (*DS:1D24, 8 bytes), clip block (*DS:19E4, 16 bytes).
void Xp01::gfx_state_save(FarPtr buf)
{
    surf_get(buf);
    mem_copy(ds.ptr(0x1D24), buf + 8, 8);
    mem_copy(ds.ptr(0x19E4), buf + 0x10, 0x10);
}

// orig: XP01 1B7E:013B gfx_state_restore(buf)
void Xp01::gfx_state_restore(FarPtr buf)
{
    surf_set(buf);
    mem_copy(buf + 8, ds.ptr(0x1D24), 8);
    mem_copy(buf + 0x10, ds.ptr(0x19E4), 0x10);
}

// orig: XP01 1B7E:0186 draw_frame_bars(img, x, y, w, h, bw, bh) – four bars of the image at
// the edges of the rectangle: top (height bh), left (width bw), bottom, right.
void Xp01::draw_frame_bars(FarPtr img, std::uint16_t x, std::uint16_t y, std::uint16_t wd, std::uint16_t ht,
                           std::uint16_t bw, std::uint16_t bh)
{
    surf_put_image_part(x, y, img, x, y, wd, bh);
    surf_put_image_part(x, y, img, x, y, bw, ht);
    std::uint16_t yb = static_cast<std::uint16_t>(y + ht - bh);
    surf_put_image_part(x, yb, img, x, yb, wd, bh);
    std::uint16_t xr = static_cast<std::uint16_t>(x + wd - bw);
    surf_put_image_part(xr, y, img, xr, y, bw, ht);
}

// orig: XP01 1B7E:0215 room_transition(colormask) – the room image (upper 128 lines of the
// engine buffer) is mapped to a 16-step ramp in palette entries 50h..5Fh (mask bits 0/1/2 =
// red/green/blue, 0 = all), turned into a 4×4 mosaic and faded out in 32 steps while bars
// grow from the edges; every step waits for the retrace and at least 3/100 s.
void Xp01::room_transition(std::uint16_t mask)
{
    FarPtr img = ds.ptr(0x1D24) + 4; // descriptor fields +4/+6 become the image header
    setw(img, 0, 0x140);
    setw(img, 2, 0x80);
    if (mask == 0)
        mask = 7;
    mem_set(kTransPal, 0, 0x30);
    for (std::uint16_t i = 0, v = 0; i < 0x10; ++i, v = static_cast<std::uint16_t>(v + 4)) {
        if (mask & 1)
            setb(kTransPal, i * 3, static_cast<std::uint8_t>(v));
        if (mask & 2)
            setb(kTransPal, i * 3 + 1, static_cast<std::uint8_t>(v));
        if (mask & 4)
            setb(kTransPal, i * 3 + 2, static_cast<std::uint8_t>(v));
    }
    pal_set(kTransPal, 0x50, 0x10);
    image_to_grey({0x19E8, ds.seg()}, 0x50, img, img);
    image_mosaic(img, img, 4, 4);
    std::int16_t x = 0x9B;
    std::uint16_t y = 0x3E, wd = 0x0A, ht = 4, factor = 0xFC;
    surf_set({});
    while (x >= 0) {
        ds.set16(0x1CF6, 0);
        pal_scale(kTransPal, kTransScaled, 0x10, factor);
        vga_wait_vretrace();
        pal_set(kTransScaled, 0x50, 0x10);
        draw_frame_bars(img, static_cast<std::uint16_t>(x), y, wd, ht, 5, 2);
        x = static_cast<std::int16_t>(x - 5);
        y = static_cast<std::uint16_t>(y - 2);
        wd = static_cast<std::uint16_t>(wd + 0x0A);
        ht = static_cast<std::uint16_t>(ht + 4);
        factor = static_cast<std::uint16_t>(factor - 4);
        while (ds.u16(0x1CF6) < 3)
            timer_watchdog();
    }
    engine_buffer_reset();
}

// orig: XP01 1B7E:039F screen_curtain_in – 24 steps (start line −40h, +8 per step up to
// 80h); per step up to 8 bands of 8 lines from the engine buffer to A000, with black lines
// (centred, widths 2·w, w, w/2) at the band edges; at least 4/100 s per step.
void Xp01::screen_curtain_in()
{
    surf_set({});
    std::int16_t start = -0x40;
    do {
        ds.set16(0x1CF6, 0);
        std::int16_t si = 9;
        std::int16_t di = 0xA0;
        std::uint16_t n = 0xA00;
        std::int16_t line = start;
        std::uint16_t off = static_cast<std::uint16_t>(start * 0x140);
        while (si-- != 0) {
            if (line >= 0x80)
                break;
            if (line >= 0) {
                if (si < 8) {
                    surf_hline(static_cast<std::uint16_t>(0xA0 - di), static_cast<std::uint16_t>(line + si),
                               static_cast<std::uint16_t>(di << 1), 0);
                    if (si < 7) {
                        surf_hline(static_cast<std::uint16_t>(0xA0 - (di >> 1)),
                                   static_cast<std::uint16_t>(line + si + 1), static_cast<std::uint16_t>(di), 0);
                        if (si < 6)
                            surf_hline(static_cast<std::uint16_t>(0xA0 - (di >> 2)),
                                       static_cast<std::uint16_t>(line + si + 1),
                                       static_cast<std::uint16_t>(di >> 1), 0);
                    }
                }
                if (si != 0) {
                    FarPtr buf = ptr(ds.ptr(0x1D24), 4);
                    mem_copy(buf + static_cast<std::uint16_t>(off + 0xA00 - n), {off, 0xA000}, n);
                }
            }
            di = static_cast<std::int16_t>(di - 0x14);
            n = static_cast<std::uint16_t>(n - 0x140);
            line = static_cast<std::int16_t>(line + 8);
            off = static_cast<std::uint16_t>(off + 0xA00);
        }
        while (ds.u16(0x1CF6) < 4)
            timer_watchdog();
        start = static_cast<std::int16_t>(start + 8);
    } while (start < 0x80);
    engine_buffer_reset();
}

// orig: XP01 1B7E:04E2 / XP00 1248:039F screen_reset – screen off, surface back to the
// screen and black, DAC black, then the CMBMOU palette *DS:19DC and clip_reset_full.
void Program::screen_reset()
{
    const FarPtr black{0x0700, core::kScratchSeg}; // bp-300h (dead before pal_load uses 0700 too)
    // 10D7:02BB / 11E8:02B7 video_disable (port: no effect)
    surf_set({});
    surf_clear(0);
    mem_set(black, 0, 0x300);
    pal_set(black, 0, 0x100);
    pal_load(ds.ptr(cmb(0x19DC)));
    clip_reset_full();
}

// orig: XP01 1B7E:053C / XP00 1248:03F9 clip_reset_full – clip block *DS:19E4 = 0, 0, 320, 200,
// pitch 320, height 200, target A000:0000.
void Program::clip_reset_full()
{
    FarPtr c = ds.ptr(cmb(0x19E4));
    setw(c, 0, 0);
    setw(c, 2, 0);
    setw(c, 4, 0x140);
    setw(c, 6, 0xC8);
    setw(c, 8, 0x140);
    setw(c, 0xA, 0xC8);
    setw(c, 0xE, 0xA000);
    setw(c, 0xC, 0);
}

// orig: XP01 1B7E:0C80 screen_bands_in – 32 steps: even lines slide in from the right edge
// of the engine buffer to the left of the screen, odd lines the other way (bands of
// 10 + 10·i pixels, copy_band_interlaced); at least 2/100 s per step; then the upper 128
// lines in full.
void Xp01::screen_bands_in()
{
    FarPtr buf = ptr(ds.ptr(0x1D24), 4);
    FarPtr scr = ds.ptr(0x02C4);
    FarPtr src_l = buf + 0x136, src_r = buf + 0x140;
    FarPtr dst_l = scr, dst_r = scr + 0x276;
    std::uint16_t width = 0x0A;
    for (std::int16_t i = 0x20; i > 0; --i) {
        ds.set16(0x1CF6, 0);
        copy_band_interlaced(src_l, dst_l, width);
        copy_band_interlaced(src_r, dst_r, width);
        src_l.off -= 0x0A;
        dst_r.off -= 0x0A;
        while (ds.u16(0x1CF6) < 2)
            timer_watchdog();
        width = static_cast<std::uint16_t>(width + 0x0A);
    }
    mem_copy(buf, ds.ptr(0x02C4), 0xA000);
}

// orig: XP01 1B7E:0D39 screen_bands_out – counterpart: clears bands; not called in XP01.
void Xp01::screen_bands_out()
{
    FarPtr scr = ds.ptr(0x02C4);
    FarPtr l = scr, r = scr + 0x276;
    std::uint16_t width = 0x0A;
    for (std::int16_t i = 0x20; i > 0; --i) {
        ds.set16(0x1CF6, 0);
        clear_band_interlaced(l, width);
        clear_band_interlaced(r, width);
        r.off -= 0x0A;
        while (ds.u16(0x1CF6) < 2)
            timer_watchdog();
        width = static_cast<std::uint16_t>(width + 0x0A);
    }
    mem_set(ds.ptr(0x02C4), 0, 0xA000);
}

// orig: XP01 1B7E:0A70 palette_fade_out – 32 steps: shadow palette DS:19E8 scaled in place by
// di/256 (di = 100h, FCh … 84h; the factors multiply up), four blocks of 40h colours each after a
// retrace; then black with the screen switched off (10D7:02BB/02AB, no effect in the port).
void Xp01::palette_fade_out()
{
    const FarPtr pal{0x19E8, ds.seg()};
    for (std::int16_t di = 0x100; di > 0x80; di = static_cast<std::int16_t>(di - 4)) {
        input_get_event();
        pal_scale(pal, pal, 0x100, static_cast<std::uint16_t>(di));
        for (std::uint16_t si = 0; si < 0x100; si = static_cast<std::uint16_t>(si + 0x40)) {
            vga_wait_vretrace();
            pal_set(pal + static_cast<std::uint16_t>(si * 3), si, 0x40);
        }
    }
    pal_scale(pal, pal, 0x100, 0);
    pal_set(pal, 0, 0x100);
}

// orig: XP01 1B7E:0570 / XP00 1248:042D text_draw_centered(x, y, s) – horizontally centred on x
void Program::text_draw_centered(std::int16_t x, std::int16_t y, FarPtr s)
{
    text_draw(static_cast<std::int16_t>(x - (text_width(s) >> 1)), y, s);
}

// orig: XP01 1B7E:059C / XP00 1248:0459 text_draw_centered_xy(x, y, s) – also vertically (font
// height / 2)
void Program::text_draw_centered_xy(std::int16_t x, std::int16_t y, FarPtr s)
{
    const auto top = static_cast<std::int16_t>(y - (w(ds.ptr(cmb(0x19E0)), 2) >> 1));
    text_draw(static_cast<std::int16_t>(x - (text_width(s) >> 1)), top, s);
}

} // namespace bifi::engine
