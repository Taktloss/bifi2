// Bi-Fi 2 source port – temporary room viewer (development aid, not the game engine).
// Draws the tile layers of a room's RDO part like room_redraw would with every tile dirty.
// Will be replaced by the port of XP01 16E3:01E1 room_redraw.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "gfx/palette.h"

namespace bifi::viewer {

using Screen = std::array<std::uint8_t, 320 * 200>;

// Room palette (resource 0 of the RDO) is loaded into `pal`; tile layers of type 1 are drawn.
void draw_room_background(std::span<const std::uint8_t> rdo, gfx::Palette& pal,
                          const gfx::Ramps& ramps, Screen& screen);

} // namespace bifi::viewer
