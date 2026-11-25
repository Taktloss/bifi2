// Bi-Fi 2 source port – XP01 module 1D84: closing sequence after the final scene
// (docs/modules/outro.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
// stack locals of 1D84:0008 (bp-relative in the original)
const FarPtr kPalSrc{0x0E00, core::kScratchSeg};  // bp-E4h: 20h colours copied from DS:1BC8
const FarPtr kPalWork{0x0E60, core::kScratchSeg}; // bp-84h: scaled palette
const FarPtr kRectPos{0x0EC0, core::kScratchSeg}; // bp-FCh: rect_lerp block, position
const FarPtr kRectSize{0x0ED8, core::kScratchSeg}; // bp-114h: rect_lerp block, size
const FarPtr kPicDesc{0x0EF0, core::kScratchSeg}; // bp-20h: surface descriptor of the picture
} // namespace

// orig: XP01 1D84:0008 outro_play
void Xp01::outro_play()
{
    surf_set({0x02C0, ds.seg()});
    clip_reset_full();
    cursor_hide();
    const FarPtr song = p2l_get_song(0x0B, {}, 0);
    const FarPtr img = ds.ptr(0x1D24); // engine buffer, used as image {w, h, pixels}

    // 1. the panel (y 8Ch…C7h) closes from both sides towards the middle
    surf_fill_rect(0, 0x80, 0x140, 0x0C, 0);
    surf_get_image(0, 0x8C, 0x140, 0x3C, img);
    mem_copy({0x1BC8, ds.seg()}, kPalSrc, 0x60);
    FarPtr sfx = p2l_get_a(0, {}, 0);
    snd_play_sfx(sfx, 0, 4);
    for (std::int16_t di = 0xA0; di > 0;) {
        ds.set16(0x1CF6, 0);
        pal_scale(kPalSrc, kPalWork, 0x20, static_cast<std::uint16_t>(di + 0x60));
        vga_wait_vretrace();
        pal_set(kPalWork, 0xA0, 0x20);
        vga_wait_vretrace();
        surf_vline(static_cast<std::uint16_t>(0xA0 - di), 0x8C, 0x3C, 0);
        surf_vline(static_cast<std::uint16_t>(di + 0x9F), 0x8C, 0x3C, 0);
        --di;
        if (di > 0) {
            const auto w = static_cast<std::uint16_t>(di);
            surf_put_image_part(static_cast<std::uint16_t>(0xA0 - di), 0x8C, img, 0, 0, w, 0x3C);
            surf_put_image_part(0xA0, 0x8C, img, static_cast<std::uint16_t>(0x140 - di), 0, w, 0x3C);
        }
        while (ds.u16(0x1CF6) < 2)
            timer_watchdog();
    }
    surf_fill_rect(0, 0x8C, 0x140, 0x3C, 0);
    snd_stop_sfx();
    p2l_free(sfx);

    // 2. the room picture (320×128) shrinks into the frame at (67h, 11h), 72h×35h
    sfx = p2l_get_a(1, {}, 0);
    const std::uint16_t pos[8] = {0, 0, 0x100, 0x67, 0x11, 0, 0, 0};
    const std::uint16_t size[8] = {0x140, 0x80, 0x100, 0x72, 0x35, 0, 0, 0};
    for (std::uint16_t i = 0; i < 8; ++i) {
        setw(kRectPos, static_cast<std::uint16_t>(i * 2), pos[i]);
        setw(kRectSize, static_cast<std::uint16_t>(i * 2), size[i]);
    }
    snd_play_sfx(sfx, 0, 0);
    FarPtr pic = xalloc(0xFFDC);
    surf_get_image(0, 0, 0x140, 0x80, pic);
    setw(img, 0, w(pic, 0));
    setw(img, 2, w(pic, 2));
    bool sounded = false;
    ds.set16(0x1CF6, 0);
    std::int16_t t;
    do {
        timer_watchdog();
        t = static_cast<std::int16_t>(ds.u16(0x1CF6) << 2);
        if (t > 0x100)
            t = 0x100;
        if (t >= 0x20 && !sounded) {
            snd_play_sfx(sfx, 0, 0);
            sounded = true;
        }
        rect_lerp(kRectPos, static_cast<std::uint16_t>(t));
        rect_lerp(kRectSize, static_cast<std::uint16_t>(t));
        mem_set(img + 4, 0, static_cast<std::uint16_t>(w(img, 0) * w(img, 2)));
        const auto dst = static_cast<std::uint16_t>(img.off + w(kRectPos, 0x10) + w(img, 0) * w(kRectPos, 0x12) + 4);
        scale_block(pic + 4, {dst, img.seg}, w(pic, 0), w(pic, 2), w(pic, 0),
                    static_cast<std::int16_t>(w(kRectSize, 0x10)), static_cast<std::int16_t>(w(kRectSize, 0x12)),
                    w(img, 0));
        vga_wait_vretrace();
        surf_put_image(0, 0, img);
    } while (t < 0x100);
    snd_stop_sfx();
    mem_free(pic);
    p2l_free(sfx);

    // 3. closing picture (file group DS:0B7E, entries 6/7) with the shrunken room pasted in, fade-in
    snd_play_music(song, -1);
    const FarPtr fg = fgroup_open({0x0B7E, ds.seg()}, {});
    pic = fgroup_load(fg, 6, {}, 0);
    const FarPtr pal = fgroup_load(fg, 7, {}, 0);
    surf_get_image(0x67, 0x11, 0x72, 0x35, img);
    setw(kPicDesc, 0, w(pic, 0));
    setw(kPicDesc, 2, w(pic, 2));
    setw(kPicDesc, 4, static_cast<std::uint16_t>(pic.off + 4));
    setw(kPicDesc, 6, pic.seg);
    surf_set(kPicDesc);
    surf_put_image(0x67, 0x11, img);
    surf_set({0x02C0, ds.seg()});
    mem_set(kPalWork, 0, 0x60);
    pal_set(kPalWork, b(pal, 0), 0x20);
    surf_put_image(0, 0, pic);
    for (std::uint16_t f = 0; f <= 0x100; ++f) {
        pal_scale(pal + 2, kPalWork, 0x20, f);
        vga_wait_vretrace();
        pal_set(kPalWork, b(pal, 0), 0x20);
    }

    // 4. scrolling text in the frame until a key/click
    setw(img, 0, 0x140);
    setw(img, 2, 0xC8);
    setw(img, 4, static_cast<std::uint16_t>(img.off + 8));
    setw(img, 6, img.seg);
    surf_set(img);
    {
        const FarPtr clip = ds.ptr(0x19E4);
        setw(clip, 0x0E, w(img, 6));
        setw(clip, 0x0C, w(img, 4));
    }
    const std::int16_t lines = roll_build();
    cursor_unfreeze();
    kbd_flush();
    std::int16_t line = 0;
    std::uint16_t si;
    do {
        ds.set16(0x1CF6, 0);
        const auto pause = static_cast<std::uint16_t>(roll_seek(line) << 2);
        do {
            timer_watchdog();
            input_get_event();
            si = ds.u16(0x19A6);
        } while (ds.u16(0x1CF6) < pause && si == 0);
        ds.set16(0x1CF6, 0);
        surf_put_image_part(0x67, 0x11, pic, 0x67, 0x11, 0x72, 0x35);
        roll_draw();
        surf_blit_to_screen(0x67, 0x11, 0x72, 0x35, 0x67, 0x11);
        while (si == 0) {
            timer_watchdog();
            input_get_event();
            si = ds.u16(0x19A6);
            if (ds.u16(0x1CF6) >= 4)
                break;
        }
        if (++line >= lines)
            line = 0;
    } while (si == 0);

    cursor_hide();
    roll_free();
    snd_fade_music(0x7D0);
    palette_fade_out();
    snd_stop_music();
    snd_stop_sfx();
    fgroup_close_file(fg);
    mem_free(pal);
    mem_free(pic);
    mem_free(fg);
    p2l_free(song);
}

} // namespace bifi::engine
