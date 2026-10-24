// Bi-Fi 2 source port – temporary room viewer (development aid, not the game engine).
// Draws the tile layers of a room's RDO part like room_redraw would with every tile dirty.
// Will be replaced by the port of XP01 16E3:01E1 room_redraw.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "core/machine.h"
#include "gfx/palette.h"

namespace bifi::viewer {

using Screen = std::array<std::uint8_t, 320 * 200>;

// Room palette (resource 0 of the RDO) is loaded into `pal`; tile layers of type 1 are drawn.
void draw_room_background(std::span<const std::uint8_t> rdo, gfx::Palette& pal,
                          const gfx::Ramps& ramps, Screen& screen);

// Viewer loop on the logic thread: shows BFROOM entry `room` (1..n-1); arrow keys left/right
// change the room, Esc ends. `rooms` = unpacked BFROOM entries, `base_palette` = CMBMOU entry 0.
void run_room_viewer(core::Machine& m, const std::vector<std::vector<std::uint8_t>>& rooms,
                     std::span<const std::uint8_t> base_palette, int room);

} // namespace bifi::viewer
