// Bi-Fi 2 source port – dirty-block bookkeeping (XP01 2C3C). Literal ports of the assembler
// routines; verified by emulation (tests/re/test_dirty_vs_original.py).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "gfx/dirty.h"

#include <algorithm>

#include <cstring>

namespace bifi::gfx {

namespace {
constexpr int kPitch = 320;
}

// orig: XP01 2C3C:1FD6 dirty_rect_blocks (SI = x, DI = y, AX = w, DX = h)
bool DirtyMap::rect_blocks(int x, int y, int w, int h, Blocks& b)
{
    auto i16 = [](int v) { return static_cast<int>(static_cast<std::int16_t>(v)); };
    int ax = i16(w + x);
    if (ax < 0)
        return false;
    int dx = i16(h + y);
    if (dx < 0)
        return false;
    int si = i16(x) >> 2;
    if (si < 0)
        si = 0;
    int di = i16(y) >> 2;
    if (di < 0)
        di = 0;
    if (static_cast<unsigned>(ax) > 0x140)
        ax = 0x140;
    if (--ax < 0)
        return false;
    ax = (ax >> 2) + 1 - si;
    if (ax <= 0)
        return false;
    if (static_cast<unsigned>(dx) > 0xC8)
        dx = 0xC8;
    if (--dx < 0)
        return false;
    dx = (dx >> 2) + 1 - di;
    if (dx <= 0)
        return false;
    b = {si, di, ax, dx};
    return true;
}

void DirtyMap::clear_all() { std::fill(flags.begin(), flags.end(), std::uint8_t{0}); }

void DirtyMap::age()
{
    for (auto& f : flags)
        f = static_cast<std::uint8_t>(f >> 1);
}

void DirtyMap::mark_all() { std::fill(flags.begin(), flags.end(), std::uint8_t{1}); }

void DirtyMap::mark(int x, int y, int w, int h)
{
    Blocks b;
    if (!rect_blocks(x, y, w, h, b))
        return;
    for (int r = 0; r < b.h; ++r)
        std::memset(&flags[static_cast<std::size_t>((b.y0 + r) * kCols + b.x0)], 1, static_cast<std::size_t>(b.w));
}

void DirtyMap::mark_or(int x, int y, int w, int h)
{
    Blocks b;
    if (!rect_blocks(x, y, w, h, b))
        return;
    for (int r = 0; r < b.h; ++r)
        for (int c = 0; c < b.w; ++c)
            flags[static_cast<std::size_t>((b.y0 + r) * kCols + b.x0 + c)] |= 1;
}

void DirtyMap::mark3(int x, int y, int w, int h)
{
    Blocks b;
    if (!rect_blocks(x, y, w, h, b))
        return;
    for (int r = 0; r < b.h; ++r)
        std::memset(&flags[static_cast<std::size_t>((b.y0 + r) * kCols + b.x0)], 3, static_cast<std::size_t>(b.w));
}

int DirtyMap::test(int x, int y, int w, int h) const
{
    Blocks b;
    if (!rect_blocks(x, y, w, h, b))
        return 0;
    for (int r = 0; r < b.h; ++r)
        for (int c = 0; c < b.w; ++c)
            if (flags[static_cast<std::size_t>((b.y0 + r) * kCols + b.x0 + c)])
                return b.h - r;
    return 0;
}

bool DirtyMap::test_spread(int x, int y, int w, int h)
{
    if (!test(x, y, w, h))
        return false;
    mark(x, y, w, h);
    return true;
}

bool DirtyMap::test_spread_or(int x, int y, int w, int h)
{
    if (!test(x, y, w, h))
        return false;
    mark_or(x, y, w, h);
    return true;
}

namespace {
void copy_block(const std::uint8_t* src, std::uint8_t* dst, int bx, int by)
{
    for (int r = 0; r < 4; ++r) {
        std::size_t o = static_cast<std::size_t>((by * 4 + r) * kPitch + bx * 4);
        std::memcpy(dst + o, src + o, 4);
    }
}
} // namespace

void DirtyMap::copy_blocks(const std::uint8_t* src, std::uint8_t* dst) const
{
    for (int by = 0; by < kRows; ++by)
        for (int bx = 0; bx < kCols; ++bx)
            if (flags[static_cast<std::size_t>(by * kCols + bx)])
                copy_block(src, dst, bx, by);
}

void DirtyMap::copy_age(const std::uint8_t* src, std::uint8_t* dst)
{
    // "shr flag, 1; jne copy": copied when the flag is still non-zero after the shift.
    for (int by = 0; by < kRows; ++by)
        for (int bx = 0; bx < kCols; ++bx) {
            auto& f = flags[static_cast<std::size_t>(by * kCols + bx)];
            f = static_cast<std::uint8_t>(f >> 1);
            if (f)
                copy_block(src, dst, bx, by);
        }
}

// orig: XP01 2C3C:21EA dirty_build_spans. Per block row: [count][skip][len]…[skip]; skip in
// pixels (blocks · 4, runs ≥ 64 blocks split with a (0xFC, 0) pair), len in words (blocks · 2).
void DirtyMap::build_spans()
{
    std::size_t di = 0;      // position in flags
    std::size_t bx = 0;      // record start in spans
    for (int dl = kRows; dl > 0; --dl) {
        std::size_t si = bx;
        unsigned cx = kCols;
        spans[bx] = 0;
        spans[bx + 1] = 0;
        ++si;
        for (;;) {
            unsigned dh = cx;
            // repe scasb (skip clean blocks)
            bool found = false;
            while (cx) {
                --cx;
                if (flags[di++] != 0) {
                    found = true;
                    break;
                }
            }
            if (!found) { // rest of the row is clean: final skip
                if (dh >= 0x40) {
                    ++spans[bx];
                    spans[si] = 0xFC;
                    spans[si + 1] = 0;
                    si += 2;
                    dh -= 0x3F;
                }
                spans[si++] = static_cast<std::uint8_t>(dh << 2);
                bx = si;
                break;
            }
            ++cx;
            --di;
            dh = (dh - cx) & 0xFF;
            if (dh >= 0x40) {
                ++spans[bx];
                spans[si] = 0xFC;
                spans[si + 1] = 0;
                si += 2;
                dh -= 0x3F;
            }
            spans[si++] = static_cast<std::uint8_t>(dh << 2);
            dh = cx;
            // repne scasb (dirty run)
            bool zero = false;
            while (cx) {
                --cx;
                if (flags[di++] == 0) {
                    zero = true;
                    break;
                }
            }
            ++spans[bx];
            if (!zero) { // run reaches the end of the row
                spans[si++] = static_cast<std::uint8_t>(dh << 1);
                spans[si++] = 0;
                bx = si;
                break;
            }
            ++cx;
            --di;
            dh = (dh - cx) & 0xFF;
            spans[si++] = static_cast<std::uint8_t>(dh << 1);
        }
    }
}

// orig: XP01 2C3C:226E dirty_copy_spans – four pixel lines per block row.
void DirtyMap::copy_spans(const std::uint8_t* src, std::uint8_t* dst) const
{
    std::size_t pos = 0, rec = 0;
    for (int dl = kRows; dl > 0; --dl) {
        std::size_t bx = rec;
        for (int line = 4; line > 0; --line) {
            bx = rec;
            unsigned count = spans[bx];
            if (count == 0)
                return; // "or dh, [bx]; je end" – never happens with build_spans output
            ++bx;
            pos += spans[bx++];
            while (count--) {
                std::size_t n = static_cast<std::size_t>(spans[bx++]) * 2;
                std::memcpy(dst + pos, src + pos, n);
                pos += n;
                pos += spans[bx++];
            }
        }
        rec = bx;
    }
}

// orig: XP01 2C3C:2326 copy_rect_mark. Original bug kept: each "row" copies w bytes without
// moving on to the next screen line, i.e. w·h contiguous bytes from y·320 + x are copied.
void DirtyMap::copy_rect_mark(const std::uint8_t* src, std::uint8_t* dst, int x, int y, int w, int h)
{
    auto i16 = [](int v) { return static_cast<int>(static_cast<std::int16_t>(v)); };
    x = i16(x), y = i16(y), w = i16(w), h = i16(h);
    if (y < 0) {
        h = i16(h + y);
        y = 0;
    }
    if (static_cast<unsigned>(y) >= 200)
        return;
    if (i16(y + h) <= y)
        return;
    if (static_cast<unsigned>(y + h) > 200)
        h -= y + h - 200;
    if (x < 0) {
        w = i16(w + x);
        x = 0;
    }
    if (static_cast<unsigned>(x) >= 320)
        return;
    if (i16(x + w) <= x)
        return;
    if (static_cast<unsigned>(x + w) > 320)
        w -= x + w - 320;
    std::size_t o = static_cast<std::size_t>(y * 320 + x);
    std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    if (o + n > 320 * 200)
        n = 320 * 200 - o; // UNVERIFIED: the original would run past the screen buffer
    std::memcpy(dst + o, src + o, n);
    mark(x, y, w, h);
}

// orig: XP01 2C3C:23C0 dirty_to_tilemap and 2C3C:23F8 dirty_to_tilemap_row (word scans).
int DirtyMap::to_tilemap(std::span<std::uint8_t> map, int /*tile_w*/, int tile_h, int cols, int rows) const
{
    std::size_t n = static_cast<std::size_t>(cols) * static_cast<std::size_t>(rows);
    std::memset(map.data(), 0, std::min(n, map.size()));
    std::uint8_t result = 0; // CS:23BF
    std::size_t di = 0;      // byte offset into flags (word steps)
    auto word_nz = [&](std::size_t off) {
        if (seg_.size() == 0x10000) // memory mode: 16-bit offsets inside the segment
            return (seg_[off & 0xFFFF] | seg_[(off + 1) & 0xFFFF]) != 0;
        return off + 1 < seg_.size() ? (seg_[off] | seg_[off + 1]) != 0 : false;
    };
    auto fill = [&](std::size_t at, unsigned count) {
        for (unsigned i = 0; i < count && at + i < map.size(); ++i)
            map[at + i] = 0xFF;
    };
    std::size_t si = 0; // tile map row
    for (int r = rows; r > 0; --r, si += static_cast<std::size_t>(cols)) {
        auto dl = static_cast<std::int8_t>(tile_h);
        unsigned cx = 0, dh = 0;
        enum { L23FD, L2400, Ret } state = L23FD;
        while (state != Ret) {
            if (state == L23FD)
                cx = 0x28;
            // L2400: bx = cx; repe scasw
            unsigned bx = cx;
            bool mismatch = false;
            while (cx) {
                --cx;
                bool nz = word_nz(di);
                di += 2;
                if (nz) {
                    mismatch = true;
                    break;
                }
            }
            if (!mismatch) {
                dl = static_cast<std::int8_t>(dl - 4);
                state = dl > 0 ? L23FD : Ret;
                continue;
            }
            // L2437: start of a dirty run
            dh = cx;
            result = static_cast<std::uint8_t>(bx);
            for (;;) {
                while (cx) { // repne scasw: up to the next clean word
                    --cx;
                    bool nz = word_nz(di);
                    di += 2;
                    if (!nz)
                        break;
                }
                if (cx == 0)
                    break;              // L240C: run to the end of the row
                if (word_nz(di))
                    continue;           // a single clean word does not end the run
                if (cx & 1) {
                    di -= 2;
                    ++cx;
                }
                unsigned start = ((0x27 - dh) & 0xFF) >> 1;
                unsigned len = (dh - cx) & 0xFF;
                fill(si + start, (len >> 1) + 1);
                // "xchg dh, cl … mov cl, dh": scanning continues with the remaining count.
                state = L2400;
                goto next;
            }
            {
                // L240C
                unsigned count = (dh >> 1) + 1;
                unsigned start = 0x14 - count;
                fill(si + start, count);
                if (start == 0) { // L2431: whole tile row dirty, skip its remaining block rows
                    for (;;) {
                        dl = static_cast<std::int8_t>(dl - 4);
                        if (dl <= 0)
                            break;
                        di += 0x50;
                    }
                    state = Ret;
                } else { // L2428
                    dl = static_cast<std::int8_t>(dl - 4);
                    state = dl > 0 ? L23FD : Ret;
                }
            }
        next:;
        }
    }
    if (result_)
        *result_ = result;
    return static_cast<std::int8_t>(result);
}

} // namespace bifi::gfx
