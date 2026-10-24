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
    static constexpr std::size_t kSpansOff = 0x0FA0, kSpansSize = 0x1000;

    // Standalone (own storage) or on the emulated memory: `cs` = start of the 2C3C code segment,
    // flags at CS:0000, span list at CS:0FA0 (as in the original).
    DirtyMap() : flags(own_flags_), spans(own_spans_), seg_(own_flags_) {}
    explicit DirtyMap(std::uint8_t* cs)
        : flags(std::span<std::uint8_t, kCols * kRows>(cs, kCols * kRows)),
          spans(std::span<std::uint8_t, kSpansSize>(cs + kSpansOff, kSpansSize)), seg_(cs, 0x10000),
          result_(cs + 0x23BF)
    {
    }
    DirtyMap(const DirtyMap&) = delete;
    DirtyMap& operator=(const DirtyMap&) = delete;

    std::span<std::uint8_t, kCols * kRows> flags; // orig: 2C3C CS:0000

    void clear_all();                                       // orig: 2C3C:1FA4 dirty_clear_all
    void age();                                             // orig: 2C3C:1FB5 dirty_age
    void mark_all();                                        // orig: 2C3C:1FC4 dirty_mark_all
    void mark(int x, int y, int w, int h);                  // orig: 2C3C:2036 dirty_mark (= 1)
    void mark_or(int x, int y, int w, int h);               // orig: 2C3C:2063 dirty_mark_or (|= 1)
    void mark3(int x, int y, int w, int h);                 // orig: 2C3C:2094 dirty_mark3 (= 3)
    // orig: 2C3C:20C1 dirty_test – 0 if clean, else the number of block rows from the first
    // dirty one to the end of the rectangle ("or ax, dx").
    int test(int x, int y, int w, int h) const;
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
    // from the block flags; returns the byte CS:23BF (sign-extended; != 0 if any tile is
    // dirty). As in the original only 16-pixel-wide tiles in 20 columns are handled; `tile_w`
    // is not used. More rows than the screen read on past the flags (memory mode: the rest of
    // the segment, i.e. the span list) like the original.
    int to_tilemap(std::span<std::uint8_t> map, int tile_w, int tile_h, int cols, int rows) const;

    // Span list (orig: 2C3C CS:0FA0), filled by build_spans.
    std::span<std::uint8_t, kSpansSize> spans;

private:
    std::array<std::uint8_t, kCols * kRows> own_flags_{};
    std::array<std::uint8_t, kSpansSize> own_spans_{};
    std::span<std::uint8_t> seg_;       // what to_tilemap scans (16-bit offsets)
    std::uint8_t* result_ = nullptr;    // CS:23BF in memory mode
    struct Blocks {
        int x0, y0, w, h; // in blocks
    };
    static bool rect_blocks(int x, int y, int w, int h, Blocks& b); // orig: 2C3C:1FD6
};

} // namespace bifi::gfx
