// Bi-Fi 2 source port – XP01 module 1D22: speech bubbles and the choice menu.
// Bubble rectangle {+0 mode, +2 x, +4 y, +6 w, +8 h, +A far colours, +E far text}; menu
// (DS:058A) {+0 lines, +2 selected option, +4 x, +6 y, +8 width, +A line height, +C far
// option number per line, +10 far colours, +14 far text per line}. Doc: docs/modules/dialog.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
std::int16_t lo16(std::uint32_t v) { return static_cast<std::int16_t>(v & 0xFFFF); }
std::int16_t hi16(std::uint32_t v) { return static_cast<std::int16_t>(v >> 16); }
} // namespace

// orig: XP01 1D22:0008 rect_clamp_into(x0, y0, x1, y1, rect) – moves the rectangle (+2/+4,
// size +6/+8) into the bounds (the left/top edge wins).
void Xp01::rect_clamp_into(std::int16_t x0, std::int16_t y0, std::int16_t x1, std::int16_t y1, FarPtr r)
{
    const auto x = static_cast<std::int16_t>(w(r, 2)), y = static_cast<std::int16_t>(w(r, 4));
    const auto rw = static_cast<std::int16_t>(w(r, 6)), rh = static_cast<std::int16_t>(w(r, 8));
    if (x < x0)
        setw(r, 2, static_cast<std::uint16_t>(x0));
    else if (static_cast<std::int16_t>(x + rw) > x1)
        setw(r, 2, static_cast<std::uint16_t>(x1 - rw));
    if (y < y0)
        setw(r, 4, static_cast<std::uint16_t>(y0));
    else if (static_cast<std::int16_t>(y + rh) > y1)
        setw(r, 4, static_cast<std::uint16_t>(y1 - rh));
}

// orig: XP01 1D22:0082 bubble_layout(text, x, y, colours, mode, rect) – lines up to \n;
// size = widest line + 8, lines · line height + 6. Position by mode: 0 below the anchor if
// it does not fit above (counting at least three lines), 1 above, 2 below, 3 centred; x
// centred. Returns the characters (codes 2) plus line breaks − 1.
std::int16_t Xp01::bubble_layout(FarPtr text, std::int16_t x, std::int16_t y, FarPtr colours, std::uint16_t mode,
                                 FarPtr r)
{
    const FarPtr fs = ds.ptr(0x19E0);
    const auto lineh = static_cast<std::int16_t>(w(fs, 2));
    std::int16_t margin = static_cast<std::int16_t>(lineh * 3);
    std::int16_t di = 0;
    setw(r, 6, 0);
    setw(r, 8, 0);
    setptr(r, 0xE, text);
    setptr(r, 0xA, colours);
    for (;;) {
        const std::uint32_t m = text_measure(text, 0xFFFF, static_cast<std::int8_t>(b(ds.ptr(0x19E0), 5)));
        text.off = static_cast<std::uint16_t>(text.off + static_cast<std::uint16_t>(m));
        di = static_cast<std::int16_t>(di + lo16(m));
        setw(r, 8, static_cast<std::uint16_t>(w(r, 8) + w(ds.ptr(0x19E0), 2)));
        if (static_cast<std::int16_t>(w(r, 6)) < hi16(m))
            setw(r, 6, static_cast<std::uint16_t>(hi16(m)));
        ++di;
        if (margin >= lineh)
            margin = static_cast<std::int16_t>(margin - lineh);
        const std::uint8_t c = b(text);
        text.off = static_cast<std::uint16_t>(text.off + 1);
        if (c != 0x0A)
            break;
    }
    setw(r, 6, static_cast<std::uint16_t>(w(r, 6) + 8));
    setw(r, 8, static_cast<std::uint16_t>(w(r, 8) + 6));
    setw(r, 0, mode);
    const auto h = static_cast<std::int16_t>(w(r, 8));
    switch (mode) {
    case 0:
        if (static_cast<std::int16_t>(h + margin) > y)
            setw(r, 4, static_cast<std::uint16_t>(y + 10));
        else
            setw(r, 4, static_cast<std::uint16_t>(y - h - 10));
        break;
    case 1:
        setw(r, 4, static_cast<std::uint16_t>(y - h - 10));
        break;
    case 2:
        setw(r, 4, static_cast<std::uint16_t>(y + 10));
        break;
    case 3:
        setw(r, 4, static_cast<std::uint16_t>(y - (h >> 1)));
        break;
    default:
        break;
    }
    setw(r, 2, static_cast<std::uint16_t>(x - (static_cast<std::int16_t>(w(r, 6)) >> 1)));
    return static_cast<std::int16_t>(di - 1);
}

// orig: XP01 1D22:01AF bubble_draw(rect) – background (bit 7 set in the engine buffer), then
// the lines centred; colour colours[0] at the start (not per line: the line loop jumps to
// 0224, behind it), 01 n switches to colours[n]; 03 x skipped.
// Returns characters + line breaks − 1 (like bubble_layout).
std::int16_t Xp01::bubble_draw(FarPtr r)
{
    FarPtr text = ptr(r, 0xE);
    auto x = static_cast<std::int16_t>(w(r, 2));
    auto y = static_cast<std::int16_t>(w(r, 4));
    auto bw = static_cast<std::int16_t>(w(r, 6));
    const auto spacing = static_cast<std::int16_t>(static_cast<std::int8_t>(b(ds.ptr(0x19E0), 5)));
    std::int16_t count = 0;
    rect_set_bit7(static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y), static_cast<std::uint16_t>(bw), w(r, 8),
                  ds.ptr(0x1D24));
    x = static_cast<std::int16_t>(x + 4);
    y = static_cast<std::int16_t>(y + 3);
    bw = static_cast<std::int16_t>(bw - 8);
    setb(ds.ptr(0x19E0), 4, b(ptr(r, 0xA))); // once: a colour change carries over to the next lines
    for (;;) {
        const std::uint32_t m = text_measure(text, 0xFFFF, spacing);
        std::int16_t cx = static_cast<std::int16_t>(x + (static_cast<std::int16_t>(bw - hi16(m)) >> 1));
        std::int16_t si = lo16(m);
        count = static_cast<std::int16_t>(count + si);
        while (si-- > 0) {
            const std::uint8_t c = b(text);
            if (c >= 0x20) {
                text_draw_char(cx, y, c);
                const std::int16_t cw = char_width(c);
                if (cw != 0)
                    cx = static_cast<std::int16_t>(cx + spacing + cw);
            } else if (c == 1) {
                --si;
                text.off = static_cast<std::uint16_t>(text.off + 1);
                setb(ds.ptr(0x19E0), 4, b(ptr(r, 0xA) + b(text)));
            } else if (c == 3) {
                --si;
                text.off = static_cast<std::uint16_t>(text.off + 1);
            } else {
                text.off = static_cast<std::uint16_t>(text.off + si);
                break;
            }
            text.off = static_cast<std::uint16_t>(text.off + 1);
        }
        y = static_cast<std::int16_t>(y + w(ds.ptr(0x19E0), 2));
        ++count;
        const std::uint8_t c = b(text);
        text.off = static_cast<std::uint16_t>(text.off + 1);
        if (c != 0x0A)
            break;
    }
    return static_cast<std::int16_t>(count - 1);
}

// orig: XP01 1D22:0303 menu_clear(menu) – no selection, line tables emptied.
void Xp01::menu_clear(FarPtr m)
{
    setw(m, 2, 0);
    mem_set(ptr(m, 0xC), 0, static_cast<std::uint16_t>(w(m) << 1));
    mem_set(ptr(m, 0x14), 0, static_cast<std::uint16_t>(w(m) << 2));
}

// orig: XP01 1D22:0345 menu_draw(menu) – one line per entry until the option number is 0; a
// new option takes colour colours[0] (selected: colours[3]); 01 n switches to the option's
// colours[n]; any other control code ends the line.
void Xp01::menu_draw(FarPtr m)
{
    const std::uint16_t sel = w(m, 2);
    auto y = static_cast<std::int16_t>(w(m, 6));
    const auto lineh = static_cast<std::int16_t>(w(m, 0xA));
    FarPtr num = ptr(m, 0xC);
    FarPtr lines = ptr(m, 0x14);
    std::uint16_t prev = 0;
    FarPtr col;
    const auto spacing = static_cast<std::int16_t>(static_cast<std::int8_t>(b(ds.ptr(0x19E0), 5)));
    for (auto n = static_cast<std::int16_t>(w(m)); n > 0 && w(num) != 0; --n) {
        FarPtr s = ptr(lines, 0);
        lines.off = static_cast<std::uint16_t>(lines.off + 4);
        auto x = static_cast<std::int16_t>(w(m, 4));
        if (w(num) != prev) {
            prev = w(num);
            col = ptr(m, 0x10);
            if (prev == sel)
                col.off = static_cast<std::uint16_t>(col.off + 3);
            setb(ds.ptr(0x19E0), 4, b(col));
        }
        for (;;) {
            const std::uint8_t c = b(s);
            s.off = static_cast<std::uint16_t>(s.off + 1);
            if (c == 0)
                break;
            if (c >= 0x20) {
                text_draw_char(x, y, c);
                x = static_cast<std::int16_t>(x + char_width(c) + spacing);
            } else if (c == 1) {
                setb(ds.ptr(0x19E0), 4, b(col + b(s)));
                s.off = static_cast<std::uint16_t>(s.off + 1);
            } else {
                break;
            }
        }
        y = static_cast<std::int16_t>(y + lineh);
        num.off = static_cast<std::uint16_t>(num.off + 2);
    }
}

// orig: XP01 1D22:048B menu_add_option(menu, text) – flattens the text in place and wraps
// it into the free lines (text_wrap_len); the lines are split by writing \0 over the space.
// All lines get the next option number. 0 if the menu is full (also when the text did not
// fit completely).
std::uint16_t Xp01::menu_add_option(FarPtr m, FarPtr text)
{
    const std::uint16_t width = w(m, 8);
    FarPtr num = ptr(m, 0xC);
    FarPtr lines = ptr(m, 0x14);
    std::uint16_t di = 1;
    auto si = static_cast<std::int16_t>(w(m));
    while (si > 0 && w(num) != 0) {
        --si;
        num.off = static_cast<std::uint16_t>(num.off + 2);
        lines.off = static_cast<std::uint16_t>(lines.off + 4);
    }
    if (si == 0)
        return 0;
    if (static_cast<std::int16_t>(w(m)) > si)
        di = static_cast<std::uint16_t>(w(num + 0xFFFE) + 1);
    text_flatten(text);
    for (;;) {
        const std::uint16_t n = text_wrap_len(text, width);
        setptr(lines, 0, text);
        lines.off = static_cast<std::uint16_t>(lines.off + 4);
        setw(num, 0, di);
        num.off = static_cast<std::uint16_t>(num.off + 2);
        text.off = static_cast<std::uint16_t>(text.off + n);
        if (b(text) != 0) {
            setb(text, 0, 0);
            text.off = static_cast<std::uint16_t>(text.off + 1);
        }
        if (b(text) == 0)
            return 1;
        if (--si <= 0)
            return 0;
    }
}

// orig: XP01 1D22:0558 text_wrap_len(text, width) – bytes of the words (with the spaces
// between them) that fit into width; a trailing space is not counted. The word buffer is on
// the stack in the original (here scratch D000:0A00, 200 bytes).
std::uint16_t Xp01::text_wrap_len(FarPtr text, std::int16_t width)
{
    const FarPtr buf{0x0A00, core::kScratchSeg};
    std::int16_t di = width;
    std::uint16_t si = 0;
    bool space = false;
    const auto spacing = static_cast<std::int16_t>(static_cast<std::int8_t>(b(ds.ptr(0x19E0), 5)));
    const auto space_w = static_cast<std::int16_t>(char_width(0x20) + spacing);
    FarPtr cur = text;
    for (;;) {
        const std::uint32_t c = text_copy_word(cur, buf, 0xC8);
        const auto bytes = static_cast<std::uint16_t>(c >> 16);
        setb(buf + bytes, 0, 0);
        FarPtr next = cur;
        next.off = static_cast<std::uint16_t>(next.off + static_cast<std::uint16_t>(c));
        const std::int16_t ww = hi16(text_measure(buf, 0xFFFF, spacing));
        di = static_cast<std::int16_t>(di - ww);
        if (di <= 0)
            break;
        cur = next;
        si = static_cast<std::uint16_t>(si + bytes);
        if (b(cur) != 0x20) {
            space = false;
            break;
        }
        cur.off = static_cast<std::uint16_t>(cur.off + 1);
        ++si;
        space = true;
        di = static_cast<std::int16_t>(di - space_w);
        if (di <= 0)
            break;
    }
    if (space)
        --si;
    return si;
}

} // namespace bifi::engine
