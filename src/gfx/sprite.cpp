// Bi-Fi 2 source port – drawing the game's images (sprites) into an 8-bit surface.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "gfx/sprite.h"

namespace bifi::gfx {

namespace {

// Visible window of one image after clip_compute.
struct Window {
    int x0, x1, y0, y1;
};

class Plotter {
public:
    Plotter(const SpriteTarget& t, const Window& w, int x, int y) : t_(t), w_(w), x_(x), y_(y) {}
    void row(int r) { cy_ = y_ + r, cx_ = x_; }
    void skip(int n) { cx_ += n; }
    void pixel(std::uint8_t v)
    {
        if (cx_ >= w_.x0 && cx_ < w_.x1 && cy_ >= w_.y0 && cy_ < w_.y1) {
            // Linear address like the original (x beyond the pitch continues in the next row).
            long a = static_cast<long>(cy_) * t_.pitch + cx_;
            if (a >= 0 && static_cast<std::size_t>(a) < t_.size)
                t_.pixels[a] = v;
        }
        ++cx_;
    }

private:
    const SpriteTarget& t_;
    Window w_;
    int x_, y_, cx_ = 0, cy_ = 0;
};

// orig: XP01 2EA0:00F0 clip_compute – false if nothing is visible.
bool clip_compute(const SpriteTarget& t, int x, int y, int w, int h, Window& out)
{
    if (x < t.x0) { // left cut; the right edge is not checked (jump to the y test)
        if (x + w - t.x0 <= 0)
            return false;
        out.x0 = t.x0;
        out.x1 = x + w;
    } else {
        int over = t.x1 - x - w;
        out.x0 = x;
        out.x1 = over < 0 ? x + w + over : x + w;
        if (out.x1 - x <= 0)
            return false;
    }
    if (y < t.y0) { // top cut; the bottom edge is not checked (returns directly)
        if (y + h - t.y0 <= 0)
            return false;
        out.y0 = t.y0;
        out.y1 = y + h;
    } else {
        int over = t.y1 - y - h;
        out.y0 = y;
        out.y1 = over < 0 ? y + h + over : y + h;
        if (out.y1 - y <= 0)
            return false;
    }
    return true;
}

} // namespace

// orig: XP01 2EA0:0E5F sprite_draw_clip (clip test 2EA0:00F0 clip_compute)
int sprite_draw_clip(const SpriteTarget& t, int x, int y, std::span<const std::uint8_t> s)
{
    if (s.size() < 8)
        return 1;
    const int w = s[0] | s[1] << 8, h = s[2] | s[3] << 8, type = s[4];
    Window win;
    if (!clip_compute(t, x, y, w, h, win))
        return 1; // CF = 1: "sbb ax, ax; neg ax"
    Plotter p(t, win, x, y);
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
