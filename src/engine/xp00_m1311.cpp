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
constexpr std::uint16_t kFont = 0x10CE;      // far: font state (+2 height, +4 colour)
constexpr std::uint16_t kHaveSave = 0x10BC;  // byte: SAVEGAME.SAV exists
constexpr std::uint16_t kMenuText = 0x09C8;  // 3 far pointers: menu texts
constexpr std::uint16_t kEvKey = 0x109E;     // event key code (0100h = ESC)
constexpr std::uint16_t kEvZone = 0x10AC;    // far: zone hit by the event (id at +10h)
const FarPtr kFadeBuf{0x0A00, core::kScratchSeg}; // intro_fade: palette bp-300h
const FarPtr kMenuZones{0x0D00, core::kScratchSeg}; // main_menu: 3 zones of 12h bytes (bp-3Eh);
                                                    // jukebox: 13 zones (bp-0F4h)
constexpr std::uint16_t kJukeText = 0x0994;  // jukebox: 13 far pointers (song titles, last = back)
constexpr std::uint16_t kJukeTitle = 0x0977; // jukebox: heading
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

// orig: XP00 1311:059D intro_sequence – INTROS.DAT (DS:07EE): frame sequence (entry 8), title
// music (P2L song 0, repeating), the two logos 0/2 (150/100 s each, any event skips the rest),
// title picture 4/5 faded in (+2), main menu, picture again (menu texts gone), music faded out
// (7D0h), picture faded out (−8); everything freed. Result = menu result.
std::uint16_t Xp00::intro_sequence()
{
    cursor_hide();
    const FarPtr fg = fgroup_open({0x07EE, ds.seg()}, {});
    const FarPtr frames = fgroup_load(fg, 8, {}, 0);
    intro_play_frames(frames);
    mem_free(frames);
    const FarPtr song = p2l_get_song(0, {}, 0);
    snd_play_music(song, -1);
    cursor_unfreeze();
    kbd_flush(); // 1888:08DD
    ds.set16(kAbort, 0);
    ds.set16(kAbortMask, 0xFFFF);
    intro_show_entry(fg, 0, 0x96, 4);
    intro_show_entry(fg, 2, 0x96, 4);
    ds.set16(kAbort, 0);
    ds.set16(kAbortMask, 0);
    const FarPtr img = fgroup_load(fg, 4, {}, 0);
    const FarPtr pal = fgroup_load(fg, 5, {}, 0);
    surf_put_image(0, 0, img);
    const std::uint16_t n = b(pal, 1) ? b(pal, 1) : 0x100;
    intro_fade_dir(pal + 2, n, 2);
    const std::uint16_t res = main_menu(); // the original passes (img, pal), unused
    surf_put_image(0, 0, img);
    snd_fade_music(0x7D0);
    intro_fade_dir(pal + 2, n, -8);
    mem_free(pal);
    mem_free(img);
    snd_stop_music();
    snd_stop_sfx();
    p2l_free(song);
    fgroup_close_file(fg);
    mem_free(fg);
    return res;
}

// orig: XP00 1311:0342 main_menu – three entries (texts DS:09C8) centred at x = A0h, y = 9Ah +
// 0Fh·i, each with a zone {+0 link, +4 active 1, +6/+7 shapes 0, +8 x = (320 − w)/2, +A y − 1,
// +C w = text width + 2, +E font height + 2, +10 id i + 1} hung in front of the zone list
// (1888:0150). Without a saved game the second zone is inactive and its text drawn in 70h.
// Loop: the entry under the pointer (zone id − 1) is redrawn in 74h, the previous one in 7Eh
// (cursor hidden in the rectangle); a click (5/6) on a zone gives its id, ESC gives 3. Then
// cursor_hide and the three zones off the list (1888:0173).
std::uint16_t Xp00::main_menu()
{
    setb(ds.ptr(kFont), 4, 0x7E);
    std::uint8_t mark[3] = {0, 0, 0}; // bp-8 (mem_set 3 bytes)
    auto zone = [](std::uint16_t i) { return kMenuZones + static_cast<std::uint16_t>(i * 0x12); };
    auto text = [this](std::uint16_t i) { return ds.ptr(static_cast<std::uint16_t>(kMenuText + 4 * i)); };
    std::uint16_t y = 0x9A;
    for (std::uint16_t i = 0; i < 3; ++i) {
        const auto wd = static_cast<std::int16_t>(text_width(text(i)) + 2);
        const FarPtr z = zone(i);
        setw(z, 4, 1);
        setb(z, 6, 0);
        setb(z, 7, 0);
        setw(z, 8, static_cast<std::uint16_t>(static_cast<std::int16_t>(0x140 - wd) >> 1));
        setw(z, 0xA, static_cast<std::uint16_t>(y - 1));
        setw(z, 0xC, static_cast<std::uint16_t>(wd));
        setw(z, 0xE, static_cast<std::uint16_t>(w(ds.ptr(kFont), 2) + 2));
        setw(z, 0x10, static_cast<std::uint16_t>(i + 1));
        zone_remove(z); // 1888:0150: hangs the zone in front of the list
        text_draw_centered(0xA0, static_cast<std::int16_t>(y), text(i));
        y = static_cast<std::uint16_t>(y + 0x0F);
    }
    if (ds.u8(kHaveSave) == 0) {
        setb(ds.ptr(kFont), 4, 0x70);
        setw(zone(1), 4, 0);
        text_draw_centered(0xA0, 0xA9, text(1));
    }
    input_restart();
    std::int16_t last = -1; // bp-4
    std::uint16_t result = 0;
    while (result == 0) {
        timer_watchdog();
        input_get_event();
        const FarPtr hz = ds.ptr(kEvZone);
        const auto si = static_cast<std::int16_t>((hz.null() ? 0 : w(hz, 0x10)) - 1);
        if (si != last) {
            for (std::int16_t i = 2; i >= 0; --i) {
                const auto u = static_cast<std::uint16_t>(i);
                if (i != si && mark[u]) {
                    setb(ds.ptr(kFont), 4, 0x7E);
                    mark[u] = 0;
                } else if (i == si && !mark[u]) {
                    setb(ds.ptr(kFont), 4, 0x74);
                    mark[u] = 1;
                } else {
                    continue;
                }
                const FarPtr z = zone(u);
                cursor_hide_in_rect(w(z, 8), w(z, 0xA), w(z, 0xC), w(z, 0xE));
                text_draw_centered(0xA0, static_cast<std::int16_t>(w(z, 0xA) + 1), text(u));
                cursor_show();
            }
            last = si;
        }
        const std::uint16_t type = ds.u16(kEvType);
        if (type == 0xFFFF) {
            if (ds.u16(kEvKey) == 0x0100)
                result = 3;
        } else if (type == 5 || type == 6) {
            if (!ds.ptr(kEvZone).null())
                result = w(ds.ptr(kEvZone), 0x10);
        }
    }
    cursor_hide();
    zone_drop_first(3);
    return result;
}

// orig: XP00 1311:0789 jukebox(img, pal) – arguments unused. 13 entries (DS:0994) centred at
// x = A0h from y = 1Ch in steps of 0Ch (one extra step before the last), zones as in main_menu
// (id i + 1); entries 0–11 in 7Eh, the last one ("back") and the heading DS:0977 (y = 10) in 7Ch.
// Hover: 74h (70h for the entry that is playing); leaving: 7Eh / 70h, the last entry 7Ch. A
// click on entry 1–12 plays P2L song id − 1 (repeating) and marks it 70h; the song before is
// faded out (FE0Ch), stopped and freed, its entry drawn in 7Eh again. ESC or the last entry ends:
// cursor_hide, 13 zones off the list, the running song stopped and freed as above. A click on
// the song that is already playing does nothing. Any other non-zero zone id (signed < 1 or
// > 12) ends the loop as well.
void Xp00::jukebox()
{
    setb(ds.ptr(kFont), 4, 0x7E);
    std::uint8_t mark[13] = {}; // bp-102h (mem_set 0Dh bytes)
    auto zone = [](std::int16_t i) { return kMenuZones + static_cast<std::uint16_t>(i * 0x12); };
    auto text = [this](std::int16_t i) { return ds.ptr(static_cast<std::uint16_t>(kJukeText + 4 * i)); };
    auto redraw = [&](std::int16_t i) {
        const FarPtr z = zone(i);
        cursor_hide_in_rect(w(z, 8), w(z, 0xA), w(z, 0xC), w(z, 0xE));
        text_draw_centered(0xA0, static_cast<std::int16_t>(w(z, 0xA) + 1), text(i));
        cursor_show();
    };
    std::uint16_t y = 0x1C; // bp-2
    for (std::int16_t i = 0; i < 13; ++i) {
        const auto wd = static_cast<std::int16_t>(text_width(text(i)) + 2);
        const FarPtr z = zone(i);
        setw(z, 4, 1);
        setb(z, 6, 0);
        setb(z, 7, 0);
        setw(z, 8, static_cast<std::uint16_t>(static_cast<std::int16_t>(0x140 - wd) >> 1));
        setw(z, 0xA, static_cast<std::uint16_t>(y - 1));
        setw(z, 0xC, static_cast<std::uint16_t>(wd));
        setw(z, 0xE, static_cast<std::uint16_t>(w(ds.ptr(kFont), 2) + 2));
        setw(z, 0x10, static_cast<std::uint16_t>(i + 1));
        zone_remove(z); // 1888:0150: hangs the zone in front of the list
        text_draw_centered(0xA0, static_cast<std::int16_t>(y), text(i));
        y = static_cast<std::uint16_t>(y + 0x0C);
        if (i == 11) {
            setb(ds.ptr(kFont), 4, 0x7C);
            y = static_cast<std::uint16_t>(y + 0x0C);
        }
    }
    text_draw_centered(0xA0, 10, {kJukeTitle, ds.seg()});
    FarPtr song{};          // bp-0Ah/-8
    std::int16_t playing = -1; // si
    input_restart();
    std::int16_t last = -1; // bp-6
    auto stop_song = [&] {
        snd_fade_music(-500); // FE0Ch
        snd_stop_music();
        snd_stop_sfx();
        mem_free(song);
    };
    std::int16_t r = 0; // di
    while (r == 0) {
        timer_watchdog();
        input_get_event();
        const FarPtr hz = ds.ptr(kEvZone);
        const auto hover = static_cast<std::int16_t>((hz.null() ? 0 : w(hz, 0x10)) - 1); // bp-4
        if (hover != last) {
            for (std::int16_t i = 12; i >= 0; --i) {
                if (i != hover && mark[i]) {
                    setb(ds.ptr(kFont), 4, i == 12 ? 0x7C : (playing == i ? 0x70 : 0x7E));
                    mark[i] = 0;
                } else if (i == hover && !mark[i]) {
                    setb(ds.ptr(kFont), 4, playing == i ? 0x70 : 0x74);
                    mark[i] = 1;
                } else {
                    continue;
                }
                redraw(i);
            }
            r = 0;
            last = hover;
        }
        const std::uint16_t type = ds.u16(kEvType);
        if (type == 0xFFFF) {
            if (ds.u16(kEvKey) == 0x0100)
                r = 13;
        } else if (type == 5 || type == 6) {
            if (!ds.ptr(kEvZone).null())
                r = static_cast<std::int16_t>(w(ds.ptr(kEvZone), 0x10));
        }
        if (r <= 0 || r >= 13)
            continue; // r ≠ 0 ends the loop
        const auto sel = static_cast<std::int16_t>(r - 1);
        if (sel != playing) {
            if (!song.null()) {
                stop_song();
                setb(ds.ptr(kFont), 4, 0x7E);
                mark[playing] = 0;
                redraw(playing);
            }
            playing = sel;
            song = p2l_get_song(playing, {}, 0);
            snd_play_music(song, -1);
            setb(ds.ptr(kFont), 4, 0x70);
            mark[playing] = 1;
            redraw(playing);
        }
        r = 0;
    }
    cursor_hide();
    zone_drop_first(13);
    if (!song.null())
        stop_song();
}

// orig: XP00 1311:0BB5 jukebox_run – background: title picture of INTROS.DAT (entries 4/5)
// scaled to 300×150 into the screen at (10, 25) (A000:1F4Ah), screen saved back into the
// picture, palette faded to level 68h (+2); jukebox; picture again (texts gone), faded out
// (−8, 68h → 0); everything freed.
void Xp00::jukebox_run()
{
    cursor_hide();
    cursor_unfreeze();
    kbd_flush();
    screen_reset();
    const FarPtr fg = fgroup_open({0x07EE, ds.seg()}, {});
    // 11E8:02A7 video_enable (port: no effect)
    ds.set16(kAbort, 0);
    ds.set16(kAbortMask, 0);
    const FarPtr img = fgroup_load(fg, 4, {}, 0);
    const FarPtr pal = fgroup_load(fg, 5, {}, 0);
    scale_block(img + 4, {0x1F4A, 0xA000}, 0x140, 200, 0x140, 0x12C, 0x96, 0x140);
    surf_get_image(0, 0, 0x140, 200, img);
    const std::uint16_t n = b(pal, 1) ? b(pal, 1) : 0x100;
    intro_fade(pal + 2, n, 2, 0, 0x68);
    jukebox(); // the original passes (img, pal), unused
    surf_put_image(0, 0, img);
    intro_fade(pal + 2, n, -8, 0x68, 0);
    mem_free(pal);
    mem_free(img);
    fgroup_close_file(fg);
    mem_free(fg);
}

} // namespace bifi::engine
