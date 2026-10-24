// Bi-Fi 2 source port – the two pseudo random generators of XP01.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/rng.h"

namespace bifi::core {

// orig: XP01 303D:0024 rnd_range
std::uint16_t GameRng::range(std::uint16_t lo, std::uint16_t hi)
{
    if (lo >= hi)
        return lo;
    state_ = state_ * 0x0019660Du + 0x36191149u;
    std::uint32_t span = static_cast<std::uint32_t>(hi - lo) + 1u;
    if (span > 0xFFFF)
        return lo; // UNVERIFIED deviation: divide-by-zero abort in the original
    return static_cast<std::uint16_t>(lo + (state_ >> 16) % span);
}

// orig: XP01 2819:1198 cursor_anim_random
std::uint16_t CursorRng::next(std::uint16_t range, std::uint16_t base)
{
    std::uint32_t p = 0x3E5u * state;               // mul: DX:AX
    std::uint32_t ax = (p & 0xFFFF) + 0x3F1u;       // add ax, 0x3F1
    ax = (ax & 0xFFFF) + (p >> 16) + (ax >> 16);    // adc ax, dx
    state = static_cast<std::uint16_t>(ax);
    // UNVERIFIED: range 0 would be a divide error in the original.
    return static_cast<std::uint16_t>(base + (range ? state % range : 0));
}

} // namespace bifi::core
