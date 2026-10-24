// Bi-Fi 2 source port – XP01 module 1751: the panel at the bottom (verb buttons, eight
// inventory slots, status line at y 80h). State in DS:0576…0589, inventory DS:1662 (count),
// DS:1663 (first visible), DS:1664… (sorted item numbers); layout data in segment 330B (zones
// à 12h bytes, status text at 330B:0132). Doc: docs/modules/panel.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
// DS:057A redraw mask: bit 8 whole panel, bits 0..7 inventory slots (FFh: all slots),
// bit 9 status line. DS:057C enable mask, 057E dimmed, 0580/0584 pending, 0582 hidden,
// 0586 suspended, 0588 countdown in frames.
constexpr std::uint16_t kRedraw = 0x57A, kEnable = 0x57C, kDim = 0x57E, kDimPend = 0x580, kHidden = 0x582,
                        kHidePend = 0x584, kSuspend = 0x586, kDelay = 0x588;
constexpr std::uint16_t kInvCount = 0x1662, kInvFirst = 0x1663, kInv = 0x1664;

std::uint16_t slot_x(std::uint16_t i) { return static_cast<std::uint16_t>((i & 3) * 0x1E + 0xB5); }
std::uint16_t slot_y(std::uint16_t i) { return static_cast<std::int16_t>(i) < 4 ? 0x91 : 0xAE; }
} // namespace

// orig: XP01 1751:000D panel_init – the 17 panel zones (330B:0000 + 12h·i) to the front of the
// zone list, everything enabled and redrawn.
void Xp01::panel_init()
{
    FarPtr z{0, core::ghidra_seg(0x330B)};
    for (int i = 0; i < 0x11; ++i) {
        zone_remove(z);
        z.off += 0x12;
    }
    ds.set16(kRedraw, 0xFFFF);
    ds.set16(kEnable, 0xFFFF);
    ds.set16(kDim, 0);
    ds.set16(kDimPend, 0);
    ds.set16(kHidden, 0);
    ds.set16(kHidePend, 0);
    ds.set16(kDelay, 0);
}

// The slot loop of panel_draw / panel_draw_dimmed (inlined three times in the original):
// slots 7..0 with the items DS:1663+7 downwards; mask 0 = every slot with an item, else
// only slots whose bit (80h >> i) is set, empty ones restored from the panel image.
void Xp01::panel_items_draw(std::uint16_t mask)
{
    std::int16_t idx = static_cast<std::int16_t>(ds.u8(kInvFirst) + 7);
    for (std::uint16_t i = 8; i-- != 0; --idx) {
        if (mask && !(mask & (0x80 >> i)))
            continue;
        const std::uint16_t x = slot_x(i), y = slot_y(i);
        if (static_cast<std::int16_t>(ds.u8(kInvCount)) > idx) {
            const std::uint16_t item = ds.u8(static_cast<std::uint16_t>(idx + kInv));
            sprite_draw_clip(static_cast<std::int16_t>(x), static_cast<std::int16_t>(y),
                             ds.ptr(static_cast<std::uint16_t>(0x169C + (item << 2))));
        } else if (mask) {
            surf_put_image_part(x, y, ptr(ds.ptr(0x2CEA), 0), x, static_cast<std::uint16_t>(y - 0x8C), 0x18, 0x16);
        }
    }
}

// orig: XP01 1751:0067 panel_draw – called every frame (game_frame). Applies pending dim/hide
// changes when the countdown expires, then draws the parts in DS:057A (& 057C) into the
// engine buffer, marks them dirty, dims y 80h..C7h if DS:057E and clears the mask.
void Xp01::panel_draw()
{
    if (ds.u16(kSuspend) != 0)
        return;
    if (ds.u16(kDelay) != 0) {
        ds.set16(kDelay, static_cast<std::uint16_t>(ds.u16(kDelay) - 1));
        if (ds.u16(kDelay) == 0) {
            if (ds.u16(kHidePend) != 0) {
                ds.set16(kHidden, ds.u16(kHidden) & ~ds.u16(kHidePend));
                ds.set16(kHidePend, 0);
            }
            ds.set16(kDim, ds.u16(kDim) & ~ds.u16(kDimPend));
            ds.set16(kDimPend, 0);
            if (ds.u16(kHidden) == 0)
                ds.set16(kEnable, 0xFFFF);
            ds.set16(kRedraw, 0xFFFF);
        }
    }
    if ((ds.u16(kRedraw) & ds.u16(kEnable)) == 0)
        return;
    engine_buffer_reset();
    setw(ds.ptr(0x2CEE), 6, 0xC8);
    const std::uint16_t m = ds.u16(kRedraw);
    if (m & 0x100) {
        surf_put_image(0, 0x8C, ptr(ds.ptr(0x2CEA), 0));
        panel_items_draw(0);
    } else if (m & 0xFF) {
        if ((m & 0xFF) == 0xFF) {
            surf_put_image_part(0xB5, 0x91, ptr(ds.ptr(0x2CEA), 0), 0xB5, 5, 0x72, 0x33);
            panel_items_draw(0);
        } else {
            panel_items_draw(m);
        }
    }
    if (ds.u16(kRedraw) & 0x200) {
        surf_fill_rect(0, 0x80, 0x140, 0xC, 0);
        const FarPtr text{0x132, core::ghidra_seg(0x330B)};
        if (b(text) != 0) {
            FarPtr f = ds.ptr(0x19E0);
            const std::int16_t spacing = static_cast<std::int8_t>(b(f, 5));
            std::int16_t x = static_cast<std::int16_t>(ds.u16(0x578));
            setb(f, 4, 0x74);
            for (std::uint16_t i = 0;; ++i) {
                const std::uint8_t c = b(text, i);
                if (c == 0)
                    break;
                if (c == 9) // colour codes: TAB, LF, CR
                    setb(ds.ptr(0x19E0), 4, 0x7A);
                else if (c == 0xA)
                    setb(ds.ptr(0x19E0), 4, 0x7C);
                else if (c == 0xD)
                    setb(ds.ptr(0x19E0), 4, 0x74);
                else if (std::int16_t cw = char_width(c); cw != 0) {
                    text_draw_char(x, 0x80, c);
                    x = static_cast<std::int16_t>(x + spacing + cw);
                }
            }
        }
    }
    const std::uint16_t r = ds.u16(kRedraw);
    if (r & 0x100) {
        dirty_mark(0, 0x8C, 0x140, 0x3C);
    } else if (r & 0xFF) {
        if ((r & 0xFF) == 0xFF) {
            dirty_mark(0xB5, 0x91, 0x72, 0x33);
        } else {
            for (std::uint16_t i = 8; i-- != 0;)
                if (r & (0x80 >> i))
                    dirty_mark(static_cast<std::int16_t>(slot_x(i)), static_cast<std::int16_t>(slot_y(i)), 0x18, 0x16);
        }
    }
    if (ds.u16(kRedraw) & 0x200)
        dirty_mark(0, 0x80, 0x140, 0xC);
    if (ds.u16(kDim) != 0)
        rect_set_bit7(0, 0x80, 0x140, 0x48, ds.ptr(0x1D24));
    ds.set16(kRedraw, 0);
}

// orig: XP01 1751:04A2 panel_draw_dimmed – whole panel with items, status line black, area
// y 80h..C7h dimmed; everything marked for redraw (not dirty).
void Xp01::panel_draw_dimmed()
{
    engine_buffer_reset();
    setw(ds.ptr(0x2CEE), 6, 0xC8);
    surf_put_image(0, 0x8C, ptr(ds.ptr(0x2CEA), 0));
    panel_items_draw(0);
    surf_fill_rect(0, 0x80, 0x140, 0xC, 0);
    rect_set_bit7(0, 0x80, 0x140, 0x48, ds.ptr(0x1D24));
    ds.set16(kRedraw, 0xFFFF);
}

// orig: XP01 1751:057D panel_mode_set(m) – dims the parts m (normal palette variant).
void Xp01::panel_mode_set(std::uint16_t m)
{
    panels_palette(0);
    ds.set16(kDimPend, ds.u16(kDimPend) & ~m);
    ds.set16(kDim, ds.u16(kDim) | m);
    if (ds.u16(kHidden) != 0) {
        ds.set16(kHidePend, ds.u16(kHidePend) | m);
        ds.set16(kDelay, 3);
    } else if (ds.u16(kSuspend) & m) {
        ds.set16(kSuspend, ds.u16(kSuspend) & ~m);
        ds.set16(kDelay, 3);
        ds.set16(kRedraw, 0xFFFF);
    } else {
        ds.set16(kRedraw, 0xFFFF);
        ds.set16(kDelay, 0);
    }
}

// orig: XP01 1751:05D6 panel_reset(m) – dims and suspends the parts m (palette variant 1).
void Xp01::panel_reset(std::uint16_t m)
{
    panels_palette(1);
    ds.set16(kDimPend, ds.u16(kDimPend) & ~m);
    ds.set16(kDim, ds.u16(kDim) | m);
    ds.set16(kSuspend, ds.u16(kSuspend) | m);
    if (ds.u16(kHidden) != 0) {
        if (ds.u16(kHidden) & ~m) {
            ds.set16(kHidePend, ds.u16(kHidePend) | m);
            ds.set16(kDelay, 1);
        } else {
            ds.set16(kHidden, 0);
            ds.set16(kEnable, 0xFFFF);
            ds.set16(kRedraw, 0xFFFF);
        }
    } else {
        ds.set16(kRedraw, 0xFFFF);
        ds.set16(kDelay, 0);
    }
}

// orig: XP01 1751:0635 panel_hide(m)
void Xp01::panel_hide(std::uint16_t m)
{
    ds.set16(kHidden, ds.u16(kHidden) | m);
    ds.set16(kHidePend, ds.u16(kHidePend) & ~m);
    ds.set16(kEnable, 0);
    ds.set16(kDelay, 0);
}

// orig: XP01 1751:0655 panel_show(m) – undimmed and shown again after 3 frames.
void Xp01::panel_show(std::uint16_t m)
{
    ds.set16(kSuspend, ds.u16(kSuspend) & ~m);
    ds.set16(kHidePend, ds.u16(kHidePend) | m);
    ds.set16(kDimPend, ds.u16(kDimPend) | m);
    ds.set16(kDelay, 3);
}

// orig: XP01 1751:0673 panel_hit – maps the current event (DS:19A6 type, DS:19AA code) onto
// the panel. Mouse events 5..7 with a zone code: 100h..113h → the code; 11Eh..125h → item in
// the slot; 115h/116h scroll the slots. Key events (−1) move the pointer to a panel zone
// (keys '0'…'9', B/Q/W, 106h; table CS:0845). A consumed event is cleared; −1 = nothing.
std::uint16_t Xp01::panel_hit()
{
    std::uint16_t res = 0xFFFF;
    if ((ds.u16(kDim) | ds.u16(kHidden)) != 0)
        return res;
    const FarPtr zones{0, core::ghidra_seg(0x330B)};
    std::int16_t si = static_cast<std::int16_t>(ds.u16(0x19AA));
    std::int16_t di = 0;
    const std::uint16_t type = static_cast<std::uint16_t>(ds.u16(0x19A6) + 1);
    if (type == 0) { // key event
        FarPtr z = ds.ptr(0x19B8);
        if (z.off == 0 && z.seg == 0) {
            si = 0;
        } else {
            for (si = 0x11; --si != 0;)
                if (w(zones, static_cast<std::uint16_t>(si * 0x12 + 0x10)) == w(z, 0x10))
                    break;
        }
        switch (ds.u16(0x19AA)) {
        case '0': case 'Q': case 'q':
            di = 7;
            break;
        case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8':
            di = static_cast<std::int16_t>(ds.u16(0x19AA) - 0x28);
            break;
        case '9': case 'W': case 'w':
            di = 8;
            break;
        case 'B': case 'b':
            di = static_cast<std::int16_t>(si + 1);
            if (di >= 7)
                di = 1;
            break;
        case 0x106:
            if (si >= 9)
                si = 0;
            di = si < 1 ? 1 : si < 7 ? 7 : si < 8 ? 8 : 9;
            break;
        default:
            break;
        }
        if (di != 0) {
            const std::uint16_t o = static_cast<std::uint16_t>(di * 0x12);
            cursor_set_pos(static_cast<std::int16_t>(w(zones, o + 8) + (w(zones, o + 0xC) >> 1)),
                           static_cast<std::int16_t>(w(zones, o + 0xA) + (w(zones, o + 0xE) >> 1)));
            res = 0xFFFE;
        }
    } else if (type >= 6 && type <= 8 && si >= 0x100 && si <= 0x125) { // mouse events 5..7
        if (si < 0x114) {
            res = static_cast<std::uint16_t>(si);
        } else if (si >= 0x11E) {
            si = static_cast<std::int16_t>(si + ds.u8(kInvFirst) - 0x11E);
            res = static_cast<std::int16_t>(ds.u8(kInvCount)) > si ? ds.u8(static_cast<std::uint16_t>(si + kInv))
                                                                   : 0xFFFE;
        } else {
            res = 0xFFFE;
            if (si == 0x115 && ds.u8(kInvFirst) != 0) {
                ds.set8(kInvFirst, static_cast<std::uint8_t>(ds.u8(kInvFirst) - 4));
                ds.set16(kRedraw, ds.u16(kRedraw) | 0xFF);
            } else if (si == 0x116 && ds.u8(kInvFirst) + 8 < ds.u8(kInvCount)) {
                ds.set8(kInvFirst, static_cast<std::uint8_t>(ds.u8(kInvFirst) + 4));
                ds.set16(kRedraw, ds.u16(kRedraw) | 0xFF);
            }
        }
    }
    if (res != 0xFFFF) {
        if (static_cast<std::int16_t>(res) < -1)
            ++res;
        ds.set16(0x19A6, 0);
        ds.set16(0x19AA, 0);
    }
    return res;
}

// orig: XP01 1751:089B inv_hit – item under the mouse zone DS:19B8 (zone code +10h: 101h..113h
// verb/slot codes → ~(code − 100h); 11Eh..125h slots → item; otherwise 0). −1 while dimmed
// or hidden.
std::uint16_t Xp01::inv_hit()
{
    if ((ds.u16(kDim) | ds.u16(kHidden)) != 0)
        return 0xFFFF;
    FarPtr z = ds.ptr(0x19B8);
    if (z.off == 0 && z.seg == 0)
        return 0;
    std::int16_t si = static_cast<std::int16_t>(w(z, 0x10));
    if (si <= 0x100 || si > 0x125)
        return 0;
    if (si >= 0x11E) {
        si = static_cast<std::int16_t>(ds.u8(kInvFirst) + si - 0x11E);
        if (static_cast<std::int16_t>(ds.u8(kInvCount)) <= si)
            return 0;
        return ds.u8(static_cast<std::uint16_t>(si + kInv));
    }
    if (si >= 0x114)
        return 0;
    return static_cast<std::uint16_t>(~static_cast<std::uint16_t>(si - 0x100));
}

// orig: XP01 1751:090E inv_add(item) – sorted insert; scrolls so the new item is visible and
// redraws the changed slots. 0 if already present, else 1.
std::uint16_t Xp01::inv_add(std::uint16_t item)
{
    if (inv_has(item) == 1)
        return 0;
    std::int16_t dx = ds.u8(kInvCount);
    for (;;) {
        const std::int16_t ax = dx--;
        if (ax == 0)
            break;
        const std::uint16_t cx = ds.u8(static_cast<std::uint16_t>(dx + kInv));
        if (static_cast<std::int16_t>(cx) < static_cast<std::int16_t>(item))
            break;
        ds.set8(static_cast<std::uint16_t>(dx + kInv + 1), static_cast<std::uint8_t>(cx));
    }
    ++dx;
    ds.set8(static_cast<std::uint16_t>(dx + kInv), static_cast<std::uint8_t>(item));
    ds.set8(kInvCount, static_cast<std::uint8_t>(ds.u8(kInvCount) + 1));
    const std::int16_t first = ds.u8(kInvFirst);
    if (first > dx || first + 7 < dx) {
        if (dx < 4)
            ds.set8(kInvFirst, 0);
        else
            ds.set8(kInvFirst, static_cast<std::uint8_t>((dx - 4) & 0xFC));
        ds.set16(kRedraw, ds.u16(kRedraw) | 0xFF);
    } else {
        const std::uint8_t cl = static_cast<std::uint8_t>(dx - ds.u8(kInvFirst));
        ds.set16(kRedraw, ds.u16(kRedraw) | static_cast<std::uint16_t>((0x100 >> (cl & 0x1F)) - 1));
    }
    return 1;
}

// orig: XP01 1751:099D inv_remove(item) – 0 if not present. Note: the items are shifted
// down from the end until the removed one; the vacated last byte becomes 0.
std::uint16_t Xp01::inv_remove(std::uint16_t item)
{
    if (inv_has(item) == 0)
        return 0;
    std::int16_t dx = ds.u8(kInvCount);
    ds.set8(kInvCount, static_cast<std::uint8_t>(ds.u8(kInvCount) - 1));
    std::uint16_t carry = 0;
    for (;;) {
        const std::int16_t ax = dx--;
        if (ax == 0)
            break;
        const std::uint16_t cx = ds.u8(static_cast<std::uint16_t>(dx + kInv));
        ds.set8(static_cast<std::uint16_t>(dx + kInv), static_cast<std::uint8_t>(carry));
        if (cx == item)
            break;
        carry = cx;
    }
    if (static_cast<std::int16_t>(ds.u8(kInvFirst) + 8) <= dx)
        return 1;
    if (static_cast<std::int16_t>(ds.u8(kInvCount)) == dx) {
        ds.set16(kRedraw, ds.u16(kRedraw) | 0xFF);
    } else {
        const std::uint8_t cl = static_cast<std::uint8_t>(dx - ds.u8(kInvFirst));
        ds.set16(kRedraw, ds.u16(kRedraw) | static_cast<std::uint16_t>((0x100 >> (cl & 0x1F)) - 1));
    }
    if (ds.u8(kInvFirst) != 0 &&
        static_cast<std::int16_t>(ds.u8(kInvFirst) + 4) > static_cast<std::int16_t>(ds.u8(kInvCount) & 0xFFFC)) {
        ds.set8(kInvFirst, static_cast<std::uint8_t>(ds.u8(kInvFirst) - 4));
        ds.set16(kRedraw, ds.u16(kRedraw) | 0xFF);
    }
    return 1;
}

// orig: XP01 1751:0A43 inv_replace(old, neu)
void Xp01::inv_replace(std::uint16_t old, std::uint16_t neu)
{
    inv_remove(old);
    inv_add(neu);
}

// orig: XP01 1751:0A58 inv_scroll(item) – scrolls the slots so the item is visible; 0 if not
// present.
std::uint16_t Xp01::inv_scroll(std::uint16_t item)
{
    std::int16_t cx = ds.u8(kInvCount);
    for (;;) {
        const std::int16_t ax = cx--;
        if (ax == 0 || static_cast<std::int16_t>(ds.u8(static_cast<std::uint16_t>(cx + kInv))) <=
                           static_cast<std::int16_t>(item))
            break;
    }
    if (cx < 0 || ds.u8(static_cast<std::uint16_t>(cx + kInv)) != item)
        return 0;
    const std::int16_t first = ds.u8(kInvFirst);
    if (first <= cx) {
        if (first + 7 >= cx)
            return 1;
        if (static_cast<std::int16_t>(ds.u8(kInvCount)) < cx + 7)
            cx = static_cast<std::int16_t>(ds.u8(kInvCount) - 4);
    }
    ds.set8(kInvFirst, static_cast<std::uint8_t>(cx & 0xFC));
    ds.set16(kRedraw, ds.u16(kRedraw) | 0xFF);
    return 1;
}

// orig: XP01 1751:0ACD inv_has(item)
std::uint16_t Xp01::inv_has(std::uint16_t item)
{
    std::int16_t si = ds.u8(kInvCount);
    for (;;) {
        const std::int16_t ax = si--;
        if (ax == 0 || static_cast<std::int16_t>(ds.u8(static_cast<std::uint16_t>(si + kInv))) <=
                           static_cast<std::int16_t>(item))
            break;
    }
    return si >= 0 && ds.u8(static_cast<std::uint16_t>(si + kInv)) == item ? 1 : 0;
}

// orig: XP01 1751:0B06 panel_text(s, align) – status line 330B:0132 (at most FFh bytes),
// shortened from the end until it fits 320 pixels (characters below 20h do not count);
// align 0 left, 2 right, otherwise centred. Empty text: x = 0. Returns the buffer.
FarPtr Xp01::panel_text(FarPtr s, std::uint16_t align)
{
    const FarPtr text{0x132, core::ghidra_seg(0x330B)};
    str_copy_n(s, text, 0xFF);
    std::uint16_t si = str_len(text);
    std::uint16_t x = 0;
    if (si != 0) {
        std::int16_t di = text_width(text);
        while (di > 0x140) {
            --si;
            const std::uint8_t c = b(text, si);
            if (c >= 0x20)
                di = static_cast<std::int16_t>(di - char_width(c));
        }
        setb(text, si, 0);
        if (align == 2)
            x = static_cast<std::uint16_t>(0x140 - di);
        else if (align != 0)
            x = static_cast<std::uint16_t>(static_cast<std::int16_t>(0x140 - di) >> 1);
    }
    ds.set16(0x578, x);
    ds.set16(kRedraw, ds.u16(kRedraw) | 0x200);
    return text;
}

} // namespace bifi::engine
