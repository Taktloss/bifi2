// Bi-Fi 2 source port – XP01 module 1284: scrolling text of room 26 (docs/modules/textroll.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include <array>

namespace bifi::engine {

// Line table DS:1D2E (base) / DS:1D2A (current line): entries {int x, int y, char far *text}.

// orig: XP01 1284:0001 roll_seek(pos) – advance the current line; returns the summed pauses
std::uint16_t Xp01::roll_seek(std::int16_t pos)
{
    std::uint16_t pause = 0;
    if (static_cast<std::int16_t>(w(ds.ptr(0x1D2A), 2)) > pos) {
        ds.set_ptr(0x1D2A, ds.ptr(0x1D2E)); // restart at the table start
    } else {
        for (;;) {
            const FarPtr cur = ds.ptr(0x1D2A);
            if (w(cur, 4) == 0 && w(cur, 6) == 0)
                break;
            if (static_cast<std::int16_t>(w(cur, 0x0A)) > pos)
                break;
            const FarPtr text = ptr(cur, 4);
            switch (b(text)) {
            case '-': pause = static_cast<std::uint16_t>(pause + 0x14); break;
            case '+': pause = static_cast<std::uint16_t>(pause + 0x28); break;
            case '*': pause = static_cast<std::uint16_t>(pause + 0x50); break;
            default: break;
            }
            ds.set16(0x1D2A, static_cast<std::uint16_t>(ds.u16(0x1D2A) + 8));
        }
    }
    ds.set16(0x1D28, static_cast<std::uint16_t>(pos));
    return pause;
}

// orig: XP01 1284:0079 roll_draw – visible lines into the window x 67h…D9h, y 11h…46h
void Xp01::roll_draw()
{
    std::array<std::uint8_t, 0x10> saved{}; // clip rectangle DS:19E4 (copied to the stack in the original)
    const FarPtr clip = ds.ptr(0x19E4);
    for (int i = 0; i < 0x10; ++i)
        saved[static_cast<std::size_t>(i)] = b(clip, i);
    setw(clip, 0, 0x67);
    setw(clip, 2, 0x11);
    setw(clip, 4, 0xD9);
    setw(clip, 6, 0x46);
    FarPtr line = ds.ptr(0x1D2A);
    while (w(line, 4) != 0 || w(line, 6) != 0) {
        const auto y = static_cast<std::int16_t>(w(line, 2) - ds.u16(0x1D28) + 0x11);
        if (y >= 0x46)
            break;
        if (static_cast<std::int16_t>(w(line, 0)) >= 0) {
            const FarPtr text = ptr(line, 4);
            const FarPtr font = ds.ptr(0x19E0);
            switch (b(text)) {
            case 'n': setb(font, 4, 0x76); break;
            case 'p': setb(font, 4, 0x74); break;
            case 'c': setb(font, 4, 0x66); break;
            default: break;
            }
            text_draw(static_cast<std::int16_t>(w(line, 0)), y,
                      {static_cast<std::uint16_t>(text.off + 1), text.seg});
        }
        line.off = static_cast<std::uint16_t>(line.off + 8);
    }
    for (int i = 0; i < 0x10; ++i)
        setb(clip, i, saved[static_cast<std::size_t>(i)]);
}

// orig: XP01 1284:015E roll_build – line table from the text table DS:0BCE; returns the height
std::int16_t Xp01::roll_build()
{
    const std::uint16_t n = wstrlen({0x0BCE, ds.seg()});
    const FarPtr table = xalloc(static_cast<std::uint32_t>(static_cast<std::uint16_t>((n + 1) << 3)));
    ds.set_ptr(0x1D2E, table);
    ds.set_ptr(0x1D2A, table);
    std::int16_t y = 0x35;
    for (std::uint16_t i = 0; i < n; ++i) {
        const FarPtr cur = ds.ptr(0x1D2A);
        setw(cur, 2, static_cast<std::uint16_t>(y));
        const FarPtr text = ds.ptr(static_cast<std::uint16_t>(0x0BCE + i * 4));
        setptr(cur, 4, text);
        int adv = -1;     // advance for centred lines
        int skip = 0x10;  // advance for invisible lines
        switch (b(text)) { // table 1284:027A
        case '*': case '+': case '-': skip = 0; break;
        case '.': skip = 4; break;
        case '/': skip = 8; break;
        case 'c': adv = 0x0E; break;
        case 'n': adv = 0x10; break;
        case 'p': adv = 0x14; break;
        default: break;
        }
        if (adv >= 0) {
            y = static_cast<std::int16_t>(y + adv);
            const FarPtr c = ds.ptr(0x1D2A);
            const std::int16_t wdt = text_width({static_cast<std::uint16_t>(w(c, 4) + 1), w(c, 6)});
            setw(c, 0, static_cast<std::uint16_t>(((0x72 - wdt) >> 1) + 0x67));
        } else {
            y = static_cast<std::int16_t>(y + skip);
            setw(ds.ptr(0x1D2A), 0, 0xFFFF);
        }
        ds.set16(0x1D2A, static_cast<std::uint16_t>(ds.u16(0x1D2A) + 8));
    }
    const FarPtr end = ds.ptr(0x1D2A);
    setw(end, 2, static_cast<std::uint16_t>(y));
    setw(end, 0, 0xFFFF);
    setw(end, 6, 0);
    setw(end, 4, 0);
    ds.set_ptr(0x1D2A, ds.ptr(0x1D2E));
    return y;
}

// orig: XP01 1284:029A roll_free
void Xp01::roll_free()
{
    mem_free(ds.ptr(0x1D2E));
}

} // namespace bifi::engine
