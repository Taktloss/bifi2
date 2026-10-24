// Bi-Fi 2 source port – VGA palette (6-bit DAC values) and brightness ramps.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace bifi::gfx {

// Four 64-entry ramps that map a 6-bit colour component to another (dimming).
// orig: XP01 12AF:00A0 (table), filled by 12AF:01A0 pal_ramp_build
class Ramps {
public:
    // orig: XP01 12AF:01A0 pal_ramp_build(ramp, start, n); invalid arguments are ignored.
    void build(unsigned ramp, unsigned start, unsigned n);
    // orig: XP01 12AF:01EF pal_ramp_apply – every component through ramp 0.
    void apply0(std::span<const std::uint8_t> src, std::span<std::uint8_t> dst) const;
    std::uint8_t at(unsigned ramp, unsigned v) const { return t_[ramp][v & 63]; }

private:
    std::array<std::array<std::uint8_t, 64>, 4> t_{};
};

// Shadow palette (DS:19E8, 256 × RGB with 6-bit components) = what the DAC shows.
struct Palette {
    std::array<std::uint8_t, 256 * 3> rgb{};

    // orig: XP01 1104:08D1 pal_set(rgb, start, count) – DAC and shadow copy.
    void set(std::span<const std::uint8_t> src, unsigned start, unsigned count);
    // orig: XP01 1104:090E pal_load – {start, count (0 = 256), rgb[count]}; colours that lie
    // completely in 0..0x7F are also written, dimmed through ramp 0, to start + 0x80.
    void load(std::span<const std::uint8_t> block, const Ramps& ramps);
};

// sys_init: ramps 0..3 (orig: XP01 1104:0093…00C5). `text_dim` = DS:02BA, default 20,
// command-line option "/TEXT:n" accepts 8..24 (orig: XP01 1060:0010…0043).
Ramps make_default_ramps(unsigned text_dim = 20);

} // namespace bifi::gfx
