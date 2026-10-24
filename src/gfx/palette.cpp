// Bi-Fi 2 source port – VGA palette (6-bit DAC values) and brightness ramps.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "gfx/palette.h"

#include <algorithm>
#include <vector>

namespace bifi::gfx {

// orig: XP01 12AF:01A0 pal_ramp_build
// Writes 64 values. The value starts at `start` and increases by one each time a
// countdown expires; the countdown is reloaded with i / n (i = entry index), so the steps
// get longer towards the end. Capped at 0x3F.
void Ramps::build(unsigned ramp, unsigned start, unsigned n)
{
    if (ramp > 3 || start > 0x3F || n == 0 || n > 0x40)
        return;
    std::uint8_t al = static_cast<std::uint8_t>(start); // value written
    std::uint8_t bh = al;                                // next value
    std::int8_t ah = 0;                                  // countdown (high byte of AX)
    std::uint16_t dx = 0;
    for (unsigned i = 0; i < 64; ++i) {
        t_[ramp][i] = al;
        if (--ah < 0) { // dec ah; jns
            ++bh;
            ah = static_cast<std::int8_t>(dx / n); // div bl: quotient (dx < 64, fits)
            al = std::min<std::uint8_t>(bh, 0x3F);
        }
        ++dx;
    }
}

// orig: XP01 12AF:01EF pal_ramp_apply
void Ramps::apply0(std::span<const std::uint8_t> src, std::span<std::uint8_t> dst) const
{
    for (std::size_t i = 0; i < src.size() && i < dst.size(); ++i)
        dst[i] = t_[0][src[i] & 63]; // xlat over 64 entries; values are 6-bit
}

// orig: XP01 1104:08D1 pal_set
void Palette::set(std::span<const std::uint8_t> src, unsigned start, unsigned count)
{
    for (unsigned i = 0; i < count * 3 && start * 3 + i < rgb.size() && i < src.size(); ++i)
        rgb[start * 3 + i] = src[i];
}

// orig: XP01 1104:090E pal_load
void Palette::load(std::span<const std::uint8_t> block, const Ramps& ramps)
{
    if (block.size() < 2)
        return;
    unsigned start = block[0];
    unsigned count = block[1] ? block[1] : 0x100;
    auto colours = block.subspan(2);
    set(colours, start, count);
    if (start + count <= 0x80) { // "cmp ax, 0x80; jg skip"
        std::vector<std::uint8_t> dim(count * 3);
        ramps.apply0(colours.first(std::min(colours.size(), dim.size())), dim);
        set(dim, start + 0x80, count);
    }
}

Ramps make_default_ramps(unsigned text_dim)
{
    Ramps r;
    r.build(0, 0, text_dim); // orig: XP01 1104:0093
    r.build(1, 0, 8);        // orig: XP01 1104:00A3
    r.build(2, 1, 0x19);     // orig: XP01 1104:00B1
    r.build(3, 3, 0x1E);     // orig: XP01 1104:00BF
    return r;
}

} // namespace bifi::gfx
