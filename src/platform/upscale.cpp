// Bi-Fi 2 source port – edge-smoothing enlargement of the game picture (not original).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/upscale.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace bifi::platform {

namespace {

constexpr int kPad = 2;           // neighbours reach two pixels far
constexpr int kSame = 60;         // differences below this count as the same colour
constexpr int S = Smoother::kScale;

int channel(std::uint32_t c, int shift) { return static_cast<int>((c >> shift) & 255); }

// Mixes w/256 of b into a.
std::uint32_t mix(std::uint32_t a, std::uint32_t b, unsigned w)
{
    const std::uint32_t rb = ((a & 0xFF00FF) * (256 - w) + (b & 0xFF00FF) * w) >> 8 & 0xFF00FF;
    const std::uint32_t g = ((a & 0x00FF00) * (256 - w) + (b & 0x00FF00) * w) >> 8 & 0x00FF00;
    return rb | g;
}

} // namespace

Smoother::Smoother() : dist_(256 * 256)
{
    // Covered share of each target pixel behind the edge, bottom right corner, 8*8 samples.
    constexpr int kSub = 8;
    for (std::size_t shape = 0; shape < 4; ++shape) {
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                int n = 0;
                for (int j = 0; j < kSub; ++j) {
                    for (int i = 0; i < kSub; ++i) {
                        const double fx = (x + (i + 0.5) / kSub) / S, fy = (y + (j + 0.5) / kSub) / S;
                        n += fx + fy > 1.5 || ((shape & 1) && fy + 0.5 * fx > 1.0) ||
                             ((shape & 2) && fx + 0.5 * fy > 1.0);
                    }
                }
                int rx = x, ry = y;
                for (std::size_t rot = 0; rot < 4; ++rot) {
                    cover_[rot][shape][static_cast<std::size_t>(ry * S + rx)] =
                        static_cast<std::uint16_t>(n * 256 / (kSub * kSub));
                    const int t = rx; // quarter turn: (x, y) -> (-y, x)
                    rx = S - 1 - ry;
                    ry = t;
                }
            }
        }
    }
}

const std::vector<std::uint32_t>& Smoother::run(std::span<const std::uint8_t> pixels, int w, int h,
                                                const std::array<std::uint32_t, 256>& palette)
{
    if (!have_palette_ || palette != palette_) {
        have_palette_ = true;
        palette_ = palette;
        std::array<std::array<int, 3>, 256> yuv;
        for (std::size_t i = 0; i < 256; ++i) {
            const int r = channel(palette[i], 16), g = channel(palette[i], 8), b = channel(palette[i], 0);
            const int y = (299 * r + 587 * g + 114 * b) / 1000;
            yuv[i] = {y, (b - y) / 2, (r - y) / 2};
        }
        for (std::size_t a = 0; a < 256; ++a)
            for (std::size_t b = 0; b < 256; ++b)
                dist_[a << 8 | b] = static_cast<std::uint16_t>(std::abs(yuv[a][0] - yuv[b][0]) +
                                                               std::abs(yuv[a][1] - yuv[b][1]) +
                                                               std::abs(yuv[a][2] - yuv[b][2]));
    }

    // Border repeated, so that every pixel has all neighbours.
    const int pw = w + 2 * kPad, ph = h + 2 * kPad;
    padded_.resize(static_cast<std::size_t>(pw * ph));
    for (int y = 0; y < ph; ++y) {
        const std::uint8_t* src = pixels.data() + std::clamp(y - kPad, 0, h - 1) * w;
        std::uint8_t* dst = padded_.data() + y * pw;
        for (int x = 0; x < pw; ++x)
            dst[x] = src[std::clamp(x - kPad, 0, w - 1)];
    }
    out_.resize(static_cast<std::size_t>(w * h * S * S));

    // Neighbour offsets per rotation; x to the right, y down for rotation 0.
    struct Around {
        std::ptrdiff_t b, c, d, f, g, h, i, f4, i4, h5, i5;
    };
    std::array<Around, 4> around;
    int ax = 1, ay = 0; // image direction of "right"; "down" is a quarter turn further
    for (auto& n : around) {
        auto at = [&](int x, int y) { return static_cast<std::ptrdiff_t>((x * ay + y * ax) * pw + x * ax - y * ay); };
        n = {at(0, -1), at(1, -1), at(-1, 0), at(1, 0), at(-1, 1), at(0, 1),
             at(1, 1),  at(2, 0),  at(2, 1),  at(0, 2), at(1, 2)};
        const int t = ax;
        ax = -ay;
        ay = t;
    }
    auto d = [this](std::uint8_t a, std::uint8_t b) {
        return static_cast<int>(dist_[static_cast<std::size_t>(a) << 8 | b]);
    };
    auto same = [&](std::uint8_t a, std::uint8_t b) { return d(a, b) < kSame; };

    const int ow = w * S;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const std::uint8_t* p = padded_.data() + (y + kPad) * pw + x + kPad;
            const std::uint8_t E = *p;
            std::array<std::uint32_t, S * S> cell;
            cell.fill(palette_[E]);
            for (std::size_t rot = 0; rot < 4; ++rot) {
                const Around& n = around[rot];
                const std::uint8_t F = p[n.f], H = p[n.h];
                if (d(E, F) == 0 || d(E, H) == 0)
                    continue;
                const std::uint8_t B = p[n.b], C = p[n.c], D = p[n.d], G = p[n.g], I = p[n.i];
                const std::uint8_t F4 = p[n.f4], I4 = p[n.i4], H5 = p[n.h5], I5 = p[n.i5];
                const int along = d(E, C) + d(E, G) + d(I, F4) + d(I, H5) + 4 * d(H, F);
                const int across = d(H, D) + d(H, I5) + d(F, I4) + d(F, B) + 4 * d(E, I);
                if (along >= across)
                    continue;
                const bool edge = (!same(F, B) && !same(F, C)) || (!same(H, D) && !same(H, G)) ||
                                  (same(E, I) && ((!same(F, F4) && !same(F, I4)) || (!same(H, H5) && !same(H, I5)))) ||
                                  same(E, G) || same(E, C);
                if (!edge)
                    continue;
                const int fg = d(F, G), hc = d(H, C);
                const bool shallow = 2 * fg <= hc && d(E, G) && d(D, G);
                const bool steep = fg >= 2 * hc && d(E, C) && d(B, C);
                const std::uint32_t colour = palette_[d(E, F) <= d(E, H) ? F : H];
                const Weights& cover = cover_[rot][static_cast<std::size_t>(shallow) + 2 * static_cast<std::size_t>(steep)];
                for (std::size_t k = 0; k < cell.size(); ++k)
                    if (cover[k])
                        cell[k] = mix(cell[k], colour, cover[k]);
            }
            for (int j = 0; j < S; ++j)
                std::copy_n(cell.begin() + j * S, S, out_.begin() + (y * S + j) * ow + x * S);
        }
    }
    return out_;
}

} // namespace bifi::platform
