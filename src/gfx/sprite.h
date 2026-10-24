// Bi-Fi 2 source port – drawing the game's images (sprites) into an 8-bit surface.
// Format: docs/formats/sprite.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>

namespace bifi::gfx {

// Drawing target and clip rectangle (orig: XP01 2EA0 CS:00D4…00E2, set by
// 2EA0:0E24 sprite_set_target). Clip is [x0, x1) × [y0, y1).
struct SpriteTarget {
    std::uint8_t* pixels = nullptr;
    int pitch = 320;
    int x0 = 0, y0 = 0, x1 = 320, y1 = 200;
    std::size_t size = 320 * 200; // bytes available at `pixels`
};

// orig: XP01 2EA0:0E5F sprite_draw_clip(x, y, sprite) – type 0 raw opaque, type 1 row-packed,
// type >= 2 raw with colour 0 transparent. Returns the original's AX: 1 for types 0/1 or
// when the image lies completely outside the clip rectangle, 0 for types >= 2.
// Original quirk of the clip test (2EA0:00F0 clip_compute), reproduced: an image cut at the
// left edge is not cut at the right edge, one cut at the top is not cut at the bottom; it is
// then drawn up to its own width/height, linearly in memory (rows wrap into the next line).
// Writes outside the target buffer are dropped (the original would overwrite other memory).
// Verified against the original by emulation: tests/re/test_sprite_vs_original.py.
int sprite_draw_clip(const SpriteTarget& t, int x, int y, std::span<const std::uint8_t> sprite);

} // namespace bifi::gfx
