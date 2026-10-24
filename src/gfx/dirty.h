// Bi-Fi 2 source port – dirty-block bookkeeping of the original (XP01 2C3C): one flag byte
// per 4×4-pixel block of the 320×200 screen (80 × 50), plus a span list for copying.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace bifi::gfx {

class DirtyMap {
public:
    static constexpr int kCols = 80, kRows = 50;

    std::array<std::uint8_t, kCols * kRows> flags{}; // orig: 2C3C CS:0000

    void clear_all();                                       // orig: 2C3C:1FA4 dirty_clear_all
    void age();                                             // orig: 2C3C:1FB5 dirty_age
    void mark_all();                                        // orig: 2C3C:1FC4 dirty_mark_all
    void mark(int x, int y, int w, int h);                  // orig: 2C3C:2036 dirty_mark (= 1)
    void mark_or(int x, int y, int w, int h);               // orig: 2C3C:2063 dirty_mark_or (|= 1)
    void mark3(int x, int y, int w, int h);                 // orig: 2C3C:2094 dirty_mark3 (= 3)
    bool test(int x, int y, int w, int h) const;            // orig: 2C3C:20C1 dirty_test
    bool test_spread(int x, int y, int w, int h);           // orig: 2C3C:20F2 dirty_test_spread
    bool test_spread_or(int x, int y, int w, int h);        // orig: 2C3C:2134 dirty_test_spread_or
    // Screens are 320×200 bytes, pitch 320.
    void copy_blocks(const std::uint8_t* src, std::uint8_t* dst) const; // orig: 2C3C:217A
    void build_spans();                                     // orig: 2C3C:21EA dirty_build_spans
    void copy_spans(const std::uint8_t* src, std::uint8_t* dst) const;  // orig: 2C3C:226E
    void copy_age(const std::uint8_t* src, std::uint8_t* dst);          // orig: 2C3C:22B6
    // orig: 2C3C:2326 copy_rect_mark – copy a pixel rectangle (clipped to the screen), mark = 1.
    void copy_rect_mark(const std::uint8_t* src, std::uint8_t* dst, int x, int y, int w, int h);
    // orig: 2C3C:23C0 dirty_to_tilemap – fills `map` (cols × rows bytes, 0xFF = dirty tile)
    // from the block flags; returns != 0 if any tile is dirty. As in the original only
    // 16-pixel-wide tiles in 20 columns are handled; `tile_w` is not used.
    int to_tilemap(std::span<std::uint8_t> map, int tile_w, int tile_h, int cols, int rows) const;

    // Span list (orig: 2C3C CS:0FA0), filled by build_spans.
    std::array<std::uint8_t, 0x1000> spans{};

private:
    struct Blocks {
        int x0, y0, w, h; // in blocks
    };
    static bool rect_blocks(int x, int y, int w, int h, Blocks& b); // orig: 2C3C:1FD6
};

} // namespace bifi::gfx
