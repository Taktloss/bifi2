// Bi-Fi 2 source port – XP01 module 2C3C (assembler): dirty blocks. The algorithms are in
// gfx::DirtyMap (verified by tests/re/test_dirty_vs_original.py); here they work on the
// original's state in the emulated memory and on far-pointer screens (320 × 200, pitch 320).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
constexpr std::size_t kScreen = 320 * 200;
} // namespace

// Screens are addressed linearly from the far pointer. UNVERIFIED: a buffer whose offset
// is not 0 would wrap inside its segment in the original; all buffers of the game start at
// offset 0 (heap blocks, A000:0000).
std::uint8_t* Xp01::screen_ptr(FarPtr p)
{
    return mem.span(p, kScreen).data();
}

// orig: XP01 2C3C:2036 dirty_mark
void Xp01::dirty_mark(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h) { dirty.mark(x, y, w, h); }
// orig: XP01 2C3C:2063 dirty_mark_or
void Xp01::dirty_mark_or(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h) { dirty.mark_or(x, y, w, h); }
// orig: XP01 2C3C:2094 dirty_mark3
void Xp01::dirty_mark3(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h) { dirty.mark3(x, y, w, h); }

// orig: XP01 2C3C:20C1 dirty_test
std::int16_t Xp01::dirty_test(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h)
{
    return static_cast<std::int16_t>(dirty.test(x, y, w, h));
}

// orig: XP01 2C3C:20F2 dirty_test_spread
std::int16_t Xp01::dirty_test_spread(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h)
{
    return dirty.test_spread(x, y, w, h) ? 1 : 0;
}

// orig: XP01 2C3C:2134 dirty_test_spread_or
std::int16_t Xp01::dirty_test_spread_or(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h)
{
    return dirty.test_spread_or(x, y, w, h) ? 1 : 0;
}

// orig: XP01 2C3C:217A dirty_copy_blocks
void Xp01::dirty_copy_blocks(FarPtr src, FarPtr dst) { dirty.copy_blocks(screen_ptr(src), screen_ptr(dst)); }
// orig: XP01 2C3C:226E dirty_copy_spans
void Xp01::dirty_copy_spans(FarPtr src, FarPtr dst) { dirty.copy_spans(screen_ptr(src), screen_ptr(dst)); }
// orig: XP01 2C3C:22B6 dirty_copy_age
void Xp01::dirty_copy_age(FarPtr src, FarPtr dst) { dirty.copy_age(screen_ptr(src), screen_ptr(dst)); }

// orig: XP01 2C3C:2326 copy_rect_mark
void Xp01::copy_rect_mark(FarPtr src, FarPtr dst, std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h)
{
    dirty.copy_rect_mark(screen_ptr(src), screen_ptr(dst), x, y, w, h);
}

// orig: XP01 2C3C:23C0 dirty_to_tilemap(map, tw, th, cols, rows)
std::int16_t Xp01::dirty_to_tilemap(FarPtr map, std::int16_t tw, std::int16_t th, std::int16_t cols, std::int16_t rows)
{
    // The map may be written beyond cols × rows inside its segment (rows narrower than 20 tiles).
    return static_cast<std::int16_t>(dirty.to_tilemap(mem.span(map, 0x10000u - map.off), tw, th, cols, rows));
}

} // namespace bifi::engine
