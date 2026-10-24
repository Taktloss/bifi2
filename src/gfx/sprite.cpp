// Bi-Fi 2 source port – drawing the game's images (sprites) into an 8-bit surface.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "gfx/sprite.h"

namespace bifi::gfx {

namespace {

class Plotter {
public:
    Plotter(const SpriteTarget& t, int x, int y) : t_(t), x_(x), y_(y) {}
    void row(int r) { cy_ = y_ + r, cx_ = x_; }
    void skip(int n) { cx_ += n; }
    void pixel(std::uint8_t v)
    {
        if (cx_ >= t_.x0 && cx_ < t_.x1 && cy_ >= t_.y0 && cy_ < t_.y1)
            t_.pixels[cy_ * t_.pitch + cx_] = v;
        ++cx_;
    }

private:
    const SpriteTarget& t_;
    int x_, y_, cx_ = 0, cy_ = 0;
};

} // namespace

// orig: XP01 2EA0:0E5F sprite_draw_clip (clip test 2EA0:00F0 clip_compute)
int sprite_draw_clip(const SpriteTarget& t, int x, int y, std::span<const std::uint8_t> s)
{
    if (s.size() < 8)
        return 1;
    const int w = s[0] | s[1] << 8, h = s[2] | s[3] << 8, type = s[4];
    // clip_compute: CF = 1 if nothing is visible.
    if (w <= 0 || h <= 0 || x + w <= t.x0 || x >= t.x1 || y + h <= t.y0 || y >= t.y1)
        return 1;
    Plotter p(t, x, y);
    std::size_t pos = 8;
    auto byte = [&]() -> std::uint8_t { return pos < s.size() ? s[pos++] : 0; };
    auto pixels = [&](int n) {
        while (n-- > 0)
            p.pixel(byte());
    };

    if (type != 1) { // raw rows; type >= 2: colour 0 transparent
        for (int r = 0; r < h; ++r) {
            p.row(r);
            for (int c = 0; c < w; ++c) {
                std::uint8_t v = byte();
                if (type == 0 || v != 0)
                    p.pixel(v);
                else
                    p.skip(1);
            }
        }
        return type == 0 ? 1 : 0;
    }

    // Row-packed: each row starts with (len, op); see docs/formats/sprite.md.
    for (int r = 0;; ++r) {
        byte(); // len (only used for vertical clipping in the original)
        std::uint8_t op = byte();
        p.row(r);
        switch (op) {
        case 0x00:
            return 1;
        case 0x02: // empty row
            break;
        case 0x04: // full row
            pixels(w);
            break;
        case 0x06: { // pixels, rest transparent
            byte(); // gap (not needed for drawing)
            pixels(byte());
            break;
        }
        case 0x08: { // gap, pixels
            int gap = byte();
            int n = byte();
            p.skip(gap);
            pixels(n);
            break;
        }
        case 0x0A: { // pixels, gap, pixels
            int gap = byte();
            int n = byte();
            pixels(n);
            p.skip(gap);
            pixels(byte());
            break;
        }
        case 0x0C: { // gap, pixels, gap
            int gap1 = byte();
            byte(); // gap2 (trailing)
            int n = byte();
            p.skip(gap1);
            pixels(n);
            break;
        }
        case 0x0E: { // gap, then k × (pixels, gap)
            int gap = byte();
            int k = byte();
            p.skip(gap);
            while (k-- > 0) {
                int gap_after = byte();
                int n = byte();
                pixels(n);
                p.skip(gap_after);
            }
            break;
        }
        default:
            return 1; // UNVERIFIED: unknown opcode – the original would jump through its table
        }
    }
}

} // namespace bifi::gfx
