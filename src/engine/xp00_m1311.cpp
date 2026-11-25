// Bi-Fi 2 source port – XP00 module 1311: intro, main menu and jukebox (docs/modules/xp00.md,
// "Intro, Hauptmenü, Jukebox"), plus the small wrapper 1248:09CD.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp00.h"

namespace bifi::engine {

namespace {
// DGROUP
constexpr std::uint16_t kEvType = 0x109A;    // event type of input_get_event (= XP01 19A6)
constexpr std::uint16_t kAbortMask = 0x141A; // intro: abort mask (AND)
constexpr std::uint16_t kAbort = 0x141C;     // intro: collected events (OR)
constexpr std::uint16_t kTicks = 0x13E4;     // 1/100-s counter in the counter block DS:13D6
constexpr std::uint16_t kBackBuf = 0x1412;   // far: back buffer (header, pixels at +8)
constexpr std::uint16_t kScreen = 0x00AA;    // surface descriptor of the screen
const FarPtr kFadeBuf{0x0A00, core::kScratchSeg}; // intro_fade: palette bp-300h
} // namespace

// orig: XP00 1248:09CD input_restart – keyboard buffer flush (1888:08DD), input_reset
// (1888:14C1), cursor_show.
void Xp00::input_restart()
{
    kbd_flush();
    input_reset();
    cursor_show();
}

// orig: XP00 1311:0002 intro_poll_abort – watchdog and one event; DS:141C collects the event
// type under the mask DS:141A and is the result.
std::uint16_t Xp00::intro_poll_abort()
{
    timer_watchdog();
    input_get_event();
    ds.set16(kAbort, static_cast<std::uint16_t>((ds.u16(kAbort) | ds.u16(kEvType)) & ds.u16(kAbortMask)));
    return ds.u16(kAbort);
}

// orig: XP00 1311:001E intro_fade_step(src, dst, n, level) – the DAC is always written from
// colour 0.
void Xp00::intro_fade_step(FarPtr src, FarPtr dst, std::uint16_t n, std::uint16_t level)
{
    pal_scale(src, dst, n, level);
    vga_wait_vretrace();
    pal_set(dst, 0, n);
}

// orig: XP00 1311:0056 intro_fade(src, n, step, from, to) – levels from…to in steps (signed
// compare); an abort ends the loop; the last step is always "to".
void Xp00::intro_fade(FarPtr src, std::uint16_t n, std::int16_t step, std::int16_t from, std::int16_t to)
{
    const FarPtr buf = kFadeBuf;
    if (step > 0) {
        for (std::int16_t lv = from; lv <= to; lv = static_cast<std::int16_t>(lv + step)) {
            intro_fade_step(src, buf, n, static_cast<std::uint16_t>(lv));
            if (intro_poll_abort())
                break;
        }
    } else if (step < 0) {
        for (std::int16_t lv = from; lv >= to; lv = static_cast<std::int16_t>(lv + step)) {
            intro_fade_step(src, buf, n, static_cast<std::uint16_t>(lv));
            if (intro_poll_abort())
                break;
        }
    }
    intro_fade_step(src, buf, n, static_cast<std::uint16_t>(to));
}

// orig: XP00 1311:00DD intro_fade_dir(pal, n, step) – step > 0: 0 → 100h, < 0: 100h → 0, 0: nothing
void Xp00::intro_fade_dir(FarPtr pal, std::uint16_t n, std::int16_t step)
{
    if (step > 0)
        intro_fade(pal, n, step, 0, 0x100);
    else if (step < 0)
        intro_fade(pal, n, step, 0x100, 0);
}

// orig: XP00 1311:010B intro_wait(ticks) – counter DS:13E4 from 0 up to ticks (unsigned), an
// abort ends early.
void Xp00::intro_wait(std::uint16_t ticks)
{
    ds.set16(kTicks, 0);
    while (ds.u16(kTicks) < ticks) {
        timer_watchdog();
        if (intro_poll_abort())
            break;
    }
}

// orig: XP00 1311:0134 intro_play_frames(tab) – table of far pointers {palette, frames…, 0,
// sizes…}: screen_reset, relocate, palette (count = byte +1, from colour 0, no 0 → 100h),
// video_enable; each frame unpacked into the back buffer and blitted as spans onto the screen
// (at least 5/100 s per frame). No abort check. Then 1/100 s, fade out (−4), surface black.
void Xp00::intro_play_frames(FarPtr tab)
{
    screen_reset();
    std::uint16_t n = static_cast<std::uint16_t>(reloc_offset_list(tab) - 1);
    const FarPtr pal = ptr(tab);
    pal_set(pal + 2, 0, b(pal, 1));
    // 11E8:02A7 video_enable (port: no effect)
    FarPtr sizes = tab + static_cast<std::uint16_t>((wstrlen(tab) + 2) << 2);
    tab.off = static_cast<std::uint16_t>(tab.off + 4);
    while (n-- != 0) {
        ds.set16(kTicks, 0);
        const FarPtr img = ptr(tab);
        tab.off = static_cast<std::uint16_t>(tab.off + 4);
        const std::uint32_t len = d(sizes);
        sizes.off = static_cast<std::uint16_t>(sizes.off + 4);
        unpack_in_memory(img, len, ds.ptr(kBackBuf), 0xFFDC);
        span_image_blit(ds.ptr(kBackBuf), {kScreen, ds.seg()});
        while (ds.u16(kTicks) < 5)
            timer_watchdog();
    }
    ds.set16(kTicks, 0);
    while (ds.u16(kTicks) < 1)
        timer_watchdog();
    intro_fade_dir(pal + 2, b(pal, 1), -4);
    surf_clear(0);
}

// orig: XP00 1311:0243 intro_show_still(img, pal, wait, step) – image at 0,0, fade in, wait,
// fade out; palette count 0 means 100h.
void Xp00::intro_show_still(FarPtr img, FarPtr pal, std::uint16_t wait, std::int16_t step)
{
    surf_put_image(0, 0, img);
    const std::uint16_t n = b(pal, 1) ? b(pal, 1) : 0x100;
    intro_fade_dir(pal + 2, n, step);
    intro_wait(wait);
    intro_fade_dir(pal + 2, n, static_cast<std::int16_t>(-step));
}

// orig: XP00 1311:02C1 intro_show_entry(fg, i, wait, step) – nothing once aborted; else entries
// i (image) and i+1 (palette) of the FGROUP, show_still, both freed (palette first).
void Xp00::intro_show_entry(FarPtr fg, std::uint16_t i, std::uint16_t wait, std::int16_t step)
{
    if (intro_poll_abort())
        return;
    const FarPtr img = fgroup_load(fg, i, {}, 0);
    const FarPtr pal = fgroup_load(fg, static_cast<std::uint16_t>(i + 1), {}, 0);
    intro_show_still(img, pal, wait, step);
    mem_free(pal);
    mem_free(img);
}

} // namespace bifi::engine
