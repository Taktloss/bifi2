// Bi-Fi 2 source port – edge-smoothing enlargement of the game picture (not original, display
// only). Docs: docs/modules/settings.md (Darstellung).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace bifi::platform {

// Enlarges a palette picture four times and rounds stair-step edges: for each corner of a pixel
// the colour differences along both diagonals decide whether an edge runs through it (idea:
// Hyllian's xBR); the part behind the edge gets the neighbour's colour.
class Smoother {
public:
    static constexpr int kScale = 4;

    Smoother();
    // pixels: w*h palette indices, palette: XRGB8888. Result: (w*4)*(h*4) XRGB8888.
    const std::vector<std::uint32_t>& run(std::span<const std::uint8_t> pixels, int w, int h,
                                          const std::array<std::uint32_t, 256>& palette);

private:
    using Weights = std::array<std::uint16_t, kScale * kScale>; // share of the neighbour, 0–256

    bool have_palette_ = false;
    std::array<std::uint32_t, 256> palette_{};
    std::vector<std::uint16_t> dist_; // 256*256 colour differences
    std::array<std::array<Weights, 4>, 4> cover_{}; // [rotation][shallow + 2 * steep]
    std::vector<std::uint8_t> padded_;
    std::vector<std::uint32_t> out_;
};

} // namespace bifi::platform
