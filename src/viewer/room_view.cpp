// Bi-Fi 2 source port – temporary room viewer (development aid, not the game engine).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/room_view.h"

#include <algorithm>

#include "data/bytes.h"
#include "data/rib.h"
#include "gfx/sprite.h"

namespace bifi::viewer {

using data::rd16;
using data::rd32;

// RDO layout: docs/formats/room.md (header in the last 0x24 bytes).
void draw_room_background(std::span<const std::uint8_t> rdo, gfx::Palette& pal,
                          const gfx::Ramps& ramps, Screen& screen)
{
    if (rdo.size() < 0x24)
        throw data::DataError("RDO too small");
    auto hdr = rdo.subspan(rdo.size() - 0x24);
    const unsigned tile_w = rd16(hdr, 4), tile_h = rd16(hdr, 6);
    const unsigned cols = rd16(hdr, 8), rows = rd16(hdr, 0x0A);
    const unsigned layers = rd16(hdr, 0x0C), ntab = rd16(hdr, 0x12);
    const std::uint32_t layer_off = rd32(hdr, 0x18), tab_off = rd32(hdr, 0x1C);
    if (ntab == 0)
        throw data::DataError("RDO without resource table");

    pal.load(rdo.subspan(rd32(rdo, tab_off)), ramps);

    gfx::SpriteTarget t{screen.data(), 320, 0, 0, 320, 200};
    for (unsigned l = 0; l < layers; ++l) {
        std::size_t lo = layer_off + 0x14 * l;
        if (rd16(rdo, lo) != 1) // only tile maps for now
            continue;
        std::uint32_t map = rd32(rdo, lo + 4), images = rd32(rdo, lo + 8);
        for (unsigned y = 0; y < rows; ++y)
            for (unsigned x = 0; x < cols; ++x) {
                unsigned idx = rdo[map + y * cols + x];
                if (!idx)
                    continue;
                std::uint32_t img = rd32(rdo, images + 4 * (idx - 1));
                gfx::sprite_draw_clip(t, static_cast<int>(x * tile_w), static_cast<int>(y * tile_h),
                                      rdo.subspan(img));
            }
    }
}

void run_room_viewer(core::Machine& m, const std::vector<std::vector<std::uint8_t>>& rooms,
                     std::span<const std::uint8_t> base_palette, int room)
{
    const auto ramps = gfx::make_default_ramps();
    const int n = static_cast<int>(rooms.size());
    auto show = [&](int r) {
        gfx::Palette pal;
        Screen screen{};
        pal.load(base_palette, ramps);
        auto parts = data::memgroup_entries(rooms[static_cast<std::size_t>(r)]);
        if (parts.size() > 5 && !parts[5].empty())
            draw_room_background(parts[5], pal, ramps, screen);
        std::copy(screen.begin(), screen.end(), m.vga().begin());
        m.dac = pal.rgb;
    };
    room = std::clamp(room, 1, n - 1);
    show(room);
    for (;;) {
        m.present();
        core::InputEvent ev;
        while (m.poll_input(ev)) {
            if (ev.type != core::InputEvent::Type::Key || !ev.b)
                continue;
            if (ev.a == 0x01)
                return;
            int step = ev.a == 0xE04D ? 1 : ev.a == 0xE04B ? -1 : 0;
            if (step) {
                room = (room - 1 + step + n - 1) % (n - 1) + 1;
                show(room);
            }
        }
    }
}

} // namespace bifi::viewer
