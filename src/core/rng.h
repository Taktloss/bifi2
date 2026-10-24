// Bi-Fi 2 source port – the two pseudo random generators of XP01 (docs/GAMELOGIC.md §6).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace bifi::core {

// Game RNG: 32-bit state at 303D:0002 (initially 0).
class GameRng {
public:
    // orig: XP01 303D:0006 rnd_seed – sets the state, returns the previous one.
    std::uint32_t seed(std::uint32_t s)
    {
        std::uint32_t old = state_;
        state_ = s;
        return old;
    }
    std::uint32_t state() const { return state_; }

    // orig: XP01 303D:0024 rnd_range(lo, hi) – unsigned compare: lo >= hi returns lo and keeps
    // the state. Otherwise s = s * 0x0019660D + 0x36191149, result lo + (s >> 16) % (hi - lo + 1).
    // Original bug kept as is: lo = 0, hi = 0xFFFF divides by zero in the original (DOS
    // "divide overflow" abort); the port returns lo in that case (no caller does this).
    std::uint16_t range(std::uint16_t lo, std::uint16_t hi);

private:
    std::uint32_t state_ = 0;
};

// Cursor animation RNG (orig: XP01 2819:1198 cursor_anim_random, state DS:19BC):
// s = low16(0x3E5 * s) + 0x3F1 + high16(0x3E5 * s) (+ carry); result base + s % range.
class CursorRng {
public:
    std::uint16_t next(std::uint16_t range, std::uint16_t base);
    std::uint16_t state = 0;
};

} // namespace bifi::core
