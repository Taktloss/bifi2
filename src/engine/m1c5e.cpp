// Bi-Fi 2 source port – XP01 module 1C5E: options menu (docs/modules/options.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"
#include "engine/framereplay.h"

namespace bifi::engine {

namespace {
// stack locals (bp-relative in the original), here in scratch memory that is only used by
// game_init_resources at start-up
const FarPtr kGfxState{0x0500, core::kScratchSeg};    // options_menu bp-2Eh (20h bytes)
const FarPtr kMenuZones{0x0520, core::kScratchSeg};   // options_menu bp-BEh (8 × 12h)
const FarPtr kAskZones{0x05B0, core::kScratchSeg};    // options_confirm bp-3Eh (3 × 12h)
constexpr std::uint16_t kZoneSize = 0x12;
} // namespace

// Zone record as the original fills it: +4 = 1, +6/+7 = 0, +8 x, +0A y, +0C w, +0E h, +10 id.
static void zone_fill(Xp01& x, FarPtr z, std::uint16_t zx, std::uint16_t zy, std::uint16_t zw, std::uint16_t zh,
                      std::uint16_t id)
{
    x.setw(z, 4, 1);
    x.setb(z, 7, 0);
    x.setb(z, 6, 0);
    x.setw(z, 8, zx);
    x.setw(z, 0x0A, zy);
    x.setw(z, 0x0C, zw);
    x.setw(z, 0x0E, zh);
    x.setw(z, 0x10, id);
}

FarPtr Xp01::options_item(std::uint16_t i) const { return ds.ptr(static_cast<std::uint16_t>(0x1506 + 4 * i)); }

// text of the current choice of a menu item: list (+6)[choice (+4)]
FarPtr Xp01::options_item_text(FarPtr item) const { return ptr(ptr(item, 6), 4 * w(item, 4)); }

// zone id under the pointer (*DS:19B8 + 10h), 0 without a zone
std::uint16_t Xp01::options_hover_id() const
{
    const FarPtr z = ds.ptr(0x19B8);
    return z.null() ? 0 : w(z, 0x10);
}

// orig: XP01 1C5E:0009 options_draw_frame
void Xp01::options_draw_frame()
{
    surf_fill_rect(0, 0, 0x140, 0x80, 0x51);
    surf_fill_rect(0, 0x0F, 0x140, 0x62, 0x50);
    setb(ds.ptr(0x19E0), 4, 0x74);
    text_draw_centered(0xA0, 2, {0x0F0A, ds.seg()});
    for (std::uint16_t i = 0; !options_item(i).null(); ++i) {
        const FarPtr it = options_item(i);
        setb(ds.ptr(0x19E0), 4, b(it, 0));
        text_draw_centered(0xA0, static_cast<std::int16_t>(w(it, 2)), options_item_text(it));
    }
}

// orig: XP01 1C5E:00BD options_confirm(texts) – texts = {question, yes, no}; 1 = yes
std::uint16_t Xp01::options_confirm(FarPtr texts)
{
    options_draw_frame();
    dirty_mark(0, 0, 0x140, 0x80);
    std::int16_t width = text_width(ptr(texts, 0));
    for (int k = 1; k < 3; ++k) {
        const std::int16_t t = text_width(ptr(texts, 4 * k));
        if (t > width)
            width = t;
    }
    width = static_cast<std::int16_t>(width + 0x10);
    const std::int16_t height = 0x3C;
    const auto x = static_cast<std::int16_t>(static_cast<std::int16_t>(0x140 - width) >> 1);
    const auto y = static_cast<std::int16_t>(static_cast<std::int16_t>(0x80 - height) >> 1);
    auto zone = [&](int i) { return kAskZones + static_cast<std::uint16_t>(i * kZoneSize); };
    zone_fill(*this, zone(0), 0, 0, 0x140, 0xC8, 0);
    zone_remove(zone(0)); // links it in at the front (sic, see input.md)
    for (std::uint16_t i = 1; i < 3; ++i) {
        zone_fill(*this, zone(i), static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y + i * 0x14),
                  static_cast<std::uint16_t>(width), 0x14, i);
        zone_remove(zone(i));
    }
    rect_set_bit7(0, 0, 0x140, 0x80, ds.ptr(0x1D24));
    const auto ux = static_cast<std::uint16_t>(x), uy = static_cast<std::uint16_t>(y),
               uw = static_cast<std::uint16_t>(width);
    surf_fill_rect(static_cast<std::uint16_t>(ux - 2), static_cast<std::uint16_t>(uy - 2), static_cast<std::uint16_t>(uw + 4),
                   height + 4, 0x7E);
    surf_fill_rect(static_cast<std::uint16_t>(ux - 1), static_cast<std::uint16_t>(uy - 1), static_cast<std::uint16_t>(uw + 2),
                   height + 2, 0x7F);
    surf_fill_rect(ux, uy, uw, 0x14, 0x51);
    setb(ds.ptr(0x19E0), 4, 0x7E);
    text_draw_centered_xy(0xA0, static_cast<std::int16_t>(y + 0x0A), ptr(texts, 0));
    std::uint16_t last = 0xFFFF;
    std::uint16_t done = 0;
    do {
        timer_watchdog();
        input_get_event();
        const std::uint16_t id = options_hover_id();
        if (id != last) {
            surf_fill_rect(ux, static_cast<std::uint16_t>(uy + 0x14), uw, 0x28, 0x50);
            last = id;
            if (id == 1)
                surf_frame_rect(static_cast<std::uint16_t>(ux + 3), static_cast<std::uint16_t>(uy + 0x17),
                                static_cast<std::uint16_t>(uw - 6), 0x0E, 0x6E);
            else if (id == 2)
                surf_frame_rect(static_cast<std::uint16_t>(ux + 3), static_cast<std::uint16_t>(uy + 0x2B),
                                static_cast<std::uint16_t>(uw - 6), 0x0E, 0x6E);
            setb(ds.ptr(0x19E0), 4, 0x78);
            text_draw_centered_xy(0xA0, static_cast<std::int16_t>(y + 0x1E), ptr(texts, 4));
            setb(ds.ptr(0x19E0), 4, 0x7A);
            text_draw_centered_xy(0xA0, static_cast<std::int16_t>(y + 0x32), ptr(texts, 8));
            dirty_mark(x, y, width, height);
            screen_present();
            dirty_clear_all();
        }
        done = 0;
        const std::uint16_t ev = ds.u16(0x19A6);
        if (ev == 5 || ev == 6 || ev == 7) { // jump table 1C5E:0424: clicks
            done = last;
        } else if (ev == 0xFFFF && ds.u16(0x19AA) == 0x105) { // key: to the other answer
            const FarPtr z = zone(last == 1 ? 2 : 1);
            cursor_set_pos(0xA0, static_cast<std::int16_t>(w(z, 0x0A) + (w(z, 0x0E) >> 1)));
        }
    } while (done == 0);
    options_draw_frame();
    dirty_mark(0, 0, 0x140, 0x80);
    zone_drop_first(3);
    // Deviation (docs/modules/options.md): the hit zone DS:19B8 keeps pointing at an answer
    // zone until the next zone test. In the original these zones are on the stack, so the
    // menu then reads leftover stack words as the item number (and draws through wild
    // pointers). Not reproducible without the original stack; the port reads "no zone".
    for (int i = 1; i < 3; ++i)
        setw(zone(i), 0x10, 0);
    return last == 1 ? 1 : 0;
}

// orig: XP01 1C5E:0436 options_menu – returns 1
std::uint16_t Xp01::options_menu()
{
    cursor_hide();
    gfx_state_save(kGfxState);
    zone_remove({0x0000, core::ghidra_seg(0x3334)}); // background zone in front (sic, see input.md)
    panel_draw();
    panel_reset(2);
    dirty_mark_all();
    rect_set_bit7(0, 0, 0x140, 0x80, ds.ptr(0x1D24));
    screen_present();
    pal_load({0x152A, ds.seg()});
    ds.set16(0x14C4, ds.u16(0x17CE));
    {
        const auto t = static_cast<std::int16_t>(ds.u16(0x175C)), normal = static_cast<std::int16_t>(ds.u16(0x153A));
        ds.set16(0x14CE, t < normal ? 2 : t > normal ? 0 : 1);
        const std::uint8_t m = ds.u8(0x1782);
        ds.set16(0x14D8, m < 0x0B ? 2 : m > 0x0B ? 0 : 1);
    }
    const FarPtr back = ds.ptr(0x1D24);
    setw(back, 0, 0x140);
    setw(back, 2, 0xC8);
    setptr(back, 4, back + 8);
    surf_set(back);
    setptr(ds.ptr(0x19E4), 0x0C, ptr(back, 4));
    auto zone = [](std::uint16_t i) { return kMenuZones + static_cast<std::uint16_t>(i * kZoneSize); };
    const auto font_h = [&] { return w(ds.ptr(0x19E0), 2); };
    for (std::uint16_t i = 0; !options_item(i).null(); ++i) {
        const FarPtr it = options_item(i);
        if (static_cast<std::int16_t>(wstrlen(ptr(it, 6))) <= static_cast<std::int16_t>(w(it, 4)))
            setw(it, 4, 0);
        zone_fill(*this, zone(i), 0, w(it, 2), 0x140, font_h(), static_cast<std::uint16_t>(i + 1));
        zone_remove(zone(i));
    }
    options_draw_frame();

    // dissolve the menu in, then the whole picture
    const FarPtr buf = ptr(ds.ptr(0x1D24), 4);
    const FarPtr scr = ds.ptr(0x02C4);
    ds.set16(0x1CF6, 0);
    do {
        const std::uint16_t r = rnd_range(0, 0x5000);
        setb(scr, r, b(buf, r));
        const auto r2 = static_cast<std::uint16_t>(0x9FFF - r);
        setb(scr, r2, b(buf, r2));
        timer_watchdog();
    } while (ds.u16(0x1CF6) < 0x64);
    if (replay) // frame comparison: the number of draws above depends on the CPU speed
        replay->sync_rng(*this);
    mem_copy(buf, scr, 0xA000);

    std::uint16_t hover = 0;
    cursor_show();
    const std::uint16_t old_select = cursor_set_select(2);
    mouse_speed_apply();
    kbd_flush();
    // draws item `idx` (0-based) with its current choice in colour c and marks it dirty
    auto redraw = [&](FarPtr it, std::uint8_t c) {
        setb(ds.ptr(0x19E0), 4, c);
        const FarPtr txt = options_item_text(it);
        text_draw_centered(0xA0, static_cast<std::int16_t>(w(it, 2)), txt);
        const auto tw = static_cast<std::int16_t>(text_width(txt) + 2);
        dirty_mark(static_cast<std::int16_t>(static_cast<std::int16_t>(0x140 - tw) >> 1),
                   static_cast<std::int16_t>(w(it, 2)), tw, static_cast<std::int16_t>(font_h()));
    };
    std::uint16_t done = 0;
    do {
        timer_watchdog();
        input_get_event();
        std::uint16_t id = options_hover_id();
        if (id != hover) {
            if (static_cast<std::int16_t>(hover) > 0) {
                --hover;
                const FarPtr it = options_item(hover);
                redraw(it, b(it, 0));
            }
            hover = id;
            if (hover != 0)
                redraw(options_item(static_cast<std::uint16_t>(hover - 1)), 0x7E);
        }
        if (id != 0) {
            std::uint16_t sel = 0;
            done = 0;
            const std::uint16_t ev = ds.u16(0x19A6);
            if (ev == 5 || ev == 6 || ev == 7) { // jump table 1C5E:0C36: clicks
                sel = w(ds.ptr(0x19B8), 0x10);
                switch (sel) { // jump table 1C5E:0C28
                case 1: // music on/off
                    ds.set16(0x2B2, ds.u16(0x2B2) ^ 1);
                    if (ds.u16(0x2B2) == 0) {
                        if (!ds.ptr(0x2B6).null() && ds.u16(0x2AC) != 0) {
                            snd_stub(0x0253, {});
                            if (ds.u16(0x2B0) != 0)
                                snd_stub(0x0445, {0, 0, 0, 0});
                        }
                    } else if (!ds.ptr(0x2B6).null()) {
                        snd_play_music(ds.ptr(0x2B6), static_cast<std::int16_t>(ds.u16(0x2B4)));
                    }
                    break;
                case 2:
                case 3: // mouse, text: write the options file at the end
                    ds.set16(0x1F2E, 1);
                    break;
                case 4: // player movement: the fourth choice only with the debug bit
                    if (ds.u16(0x14D8) == 2 && !(ds.u16(0x1F38) & 0x10))
                        ds.set16(0x14D8, static_cast<std::uint16_t>(ds.u16(0x14D8) + 1));
                    break;
                case 5:
                    sel = 0;
                    hover = 0;
                    if (options_confirm({0x1486, ds.seg()})) {
                        savegame_save();
                        done = 1;
                    }
                    break;
                case 6:
                    hover = 0;
                    if (options_confirm({0x1492, ds.seg()})) {
                        savegame_goto_loaded();
                        done = 1;
                    }
                    sel = 0;
                    break;
                case 7:
                    hover = 0;
                    if (options_confirm({0x149E, ds.seg()})) {
                        if (options_confirm({0x14AA, ds.seg()}))
                            savegame_save();
                        ds.set16(0x200C, 0xFFFE);
                        ds.set16(0x200A, 0xFFFF);
                        done = 1;
                        sel = 1;
                    }
                    break;
                default:
                    done = 1;
                    sel = 0;
                    break;
                }
            } else if (ev == 0xFFFF) { // key
                const std::uint16_t key = ds.u16(0x19AA);
                if (key == 0x100) {
                    done = 1;
                } else if (key == 0x105) { // pointer to the middle of the next item
                    auto n = static_cast<std::int16_t>(w(ds.ptr(0x19B8), 0x10));
                    if (n < 0 || n >= 8)
                        n = 0;
                    const FarPtr z = zone(static_cast<std::uint16_t>(n));
                    cursor_set_pos(0xA0, static_cast<std::int16_t>(w(z, 0x0A) + (w(z, 0x0E) >> 1)));
                }
            }
            if (done == 0 && sel != 0) { // step the item's choice
                const FarPtr shown = options_item(static_cast<std::uint16_t>(sel - 1));
                setb(ds.ptr(0x19E0), 4, hover == sel ? 0x7E : b(shown, 0));
                --sel;
                const FarPtr it = options_item(sel);
                surf_fill_rect(0, w(it, 2), 0x140, font_h(), b(it, 1));
                setw(it, 4, static_cast<std::uint16_t>(w(it, 4) + 1));
                if (options_item_text(it).null())
                    setw(it, 4, 0);
                text_draw_centered(0xA0, static_cast<std::int16_t>(w(it, 2)), options_item_text(it));
                dirty_mark(0, static_cast<std::int16_t>(w(it, 2)), 0x140, static_cast<std::int16_t>(font_h()));
                if (ds.u16(0x17CE) != ds.u16(0x14C4)) {
                    ds.set16(0x17CE, ds.u16(0x14C4));
                    mouse_speed_apply();
                }
            }
        } else if (ds.u16(0x19A6) == 0xFFFF) { // key without a zone
            const std::uint16_t key = ds.u16(0x19AA);
            if (key == 0x100) {
                done = 1;
            } else if (key == 0x105) { // to the last item
                const FarPtr z = zone(7);
                cursor_set_pos(0xA0, static_cast<std::int16_t>(w(z, 0x0A) + (w(z, 0x0E) >> 1)));
            }
        }
        screen_present();
        dirty_clear_all();
    } while (done == 0);

    const std::uint16_t t = static_cast<std::uint16_t>(ds.u16(0x14CE) << 2);
    for (std::uint16_t k = 0; k < 4; ++k)
        ds.set16(static_cast<std::uint16_t>(0x175C + 2 * k), ds.u16(static_cast<std::uint16_t>(0x1532 + 2 * (t + k))));
    ds.set8(0x1782, ds.u8(static_cast<std::uint16_t>(0x154A + ds.u16(0x14D8))));
    input_get_event();
    zone_drop_first(9);
    gfx_state_restore(kGfxState);
    dirty_mark_all();
    panel_show(2);
    cursor_set_select(old_select);
    return 1;
}

} // namespace bifi::engine

