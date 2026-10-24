// Bi-Fi 2 source port – probe for differential tests against the original (tests/re/*.py).
// Reads test cases from a file, runs the ported function, prints one CRC-32 per case.
//
//   bifi_probe sprite CASES   – case: int16 clip x0, y0, w, h, x, y; uint32 len; sprite bytes.
//                               Target 320×200, pitch 320, prefilled with (i * 7 + case) & 0xFF.
//   bifi_probe ramps          – pal_ramp_build for all start/n, one hex line each.
//   bifi_probe vpit P N       – N IRQs with period P: counter block + BIOS ticks per IRQ.
//   bifi_probe rng CASES SEED – rnd_range for each uint16 pair (lo, hi): result and state.
//   bifi_probe dirty OPS      – dirty-map operation sequence (see probe_dirty).
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>

#include "core/rng.h"
#include "core/vtime.h"
#include "data/crc32.h"
#include "gfx/dirty.h"
#include "gfx/palette.h"
#include "gfx/sprite.h"

namespace {

int probe_sprite(const char* path)
{
    std::ifstream f(path, std::ios::binary);
    std::vector<std::uint8_t> in((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::size_t p = 0;
    auto i16 = [&]() {
        int v = static_cast<std::int16_t>(in[p] | in[p + 1] << 8);
        p += 2;
        return v;
    };
    std::vector<std::uint8_t> screen(320 * 200);
    for (unsigned n = 0; p + 16 <= in.size(); ++n) {
        int x0 = i16(), y0 = i16(), w = i16(), h = i16(), x = i16(), y = i16();
        std::uint32_t len = in[p] | in[p + 1] << 8 | in[p + 2] << 16 | static_cast<std::uint32_t>(in[p + 3]) << 24;
        p += 4;
        for (std::size_t i = 0; i < screen.size(); ++i)
            screen[i] = static_cast<std::uint8_t>(i * 7 + n);
        bifi::gfx::SpriteTarget t{screen.data(), 320, x0, y0, x0 + w, y0 + h};
        int ax = bifi::gfx::sprite_draw_clip(t, x, y, std::span(in).subspan(p, len));
        p += len;
        std::printf("%08x %d\n", bifi::data::crc32(screen), ax);
        if (const char* dump = std::getenv("BIFI_PROBE_DUMP"); dump && std::atoi(dump) == static_cast<int>(n)) {
            std::ofstream o("probe_dump.bin", std::ios::binary);
            o.write(reinterpret_cast<const char*>(screen.data()), static_cast<std::streamsize>(screen.size()));
        }
    }
    return 0;
}

// All ramps: one line per (start 0..63, n 1..64): 64 bytes hex (pal_ramp_build into ramp 0).
int probe_ramps()
{
    for (unsigned start = 0; start < 64; ++start)
        for (unsigned n = 1; n <= 64; ++n) {
            bifi::gfx::Ramps r;
            r.build(0, start, n);
            for (unsigned i = 0; i < 64; ++i)
                std::printf("%02x", r.at(0, i));
            std::printf("\n");
        }
    return 0;
}

// Virtual PIT: period, IRQ count -> after each IRQ the 12 counter words and the BIOS ticks.
int probe_vpit(unsigned period, unsigned irqs)
{
    bifi::core::VirtualPit pit;
    bifi::core::TimerCounters c{};
    pit.set_base_rate(static_cast<std::uint16_t>(period));
    pit.set_counters(&c);
    for (unsigned i = 0; i < irqs; ++i) {
        pit.advance(pit.ticks_to_irq());
        for (auto w : c)
            std::printf("%04x", w);
        std::printf(" %u\n", pit.bios_ticks());
    }
    return 0;
}

// Game RNG: for each (lo, hi) pair in CASES print result and state; state starts at SEED.
int probe_rng(const char* path, std::uint32_t seed)
{
    std::ifstream f(path, std::ios::binary);
    std::vector<std::uint8_t> in((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    bifi::core::GameRng rng;
    rng.seed(seed);
    for (std::size_t p = 0; p + 4 <= in.size(); p += 4) {
        auto lo = static_cast<std::uint16_t>(in[p] | in[p + 1] << 8);
        auto hi = static_cast<std::uint16_t>(in[p + 2] | in[p + 3] << 8);
        unsigned v = rng.range(lo, hi);
        std::printf("%04x %08x\n", v, rng.state());
    }
    return 0;
}

// Dirty map: op sequence, each op = uint8 code + 6 × int16 (x, y, w, h, a, b). After each op:
// CRC of the flags, result, CRC of the destination screen, CRC of the tile map.
int probe_dirty(const char* path)
{
    std::ifstream f(path, std::ios::binary);
    std::vector<std::uint8_t> in((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    bifi::gfx::DirtyMap d;
    std::vector<std::uint8_t> src(320 * 200), dst(320 * 200), map(20 * 50);
    for (std::size_t i = 0; i < src.size(); ++i)
        src[i] = static_cast<std::uint8_t>(i * 13 + 5);
    for (std::size_t p = 0; p + 13 <= in.size(); p += 13) {
        auto a = [&](int k) { return static_cast<int>(static_cast<std::int16_t>(in[p + 1 + 2 * k] | in[p + 2 + 2 * k] << 8)); };
        int x = a(0), y = a(1), w = a(2), h = a(3), r = 0;
        switch (in[p]) {
        case 0: d.clear_all(); break;
        case 1: d.age(); break;
        case 2: d.mark_all(); break;
        case 3: d.mark(x, y, w, h); break;
        case 4: d.mark_or(x, y, w, h); break;
        case 5: d.mark3(x, y, w, h); break;
        case 6: r = d.test(x, y, w, h); break;
        case 7: r = d.test_spread(x, y, w, h); break;
        case 8: r = d.test_spread_or(x, y, w, h); break;
        case 9: d.copy_blocks(src.data(), dst.data()); break;
        case 10: d.build_spans(); break;
        case 11: d.copy_spans(src.data(), dst.data()); break;
        case 12: d.copy_age(src.data(), dst.data()); break;
        case 13: d.copy_rect_mark(src.data(), dst.data(), x, y, w, h); break;
        case 14: r = d.to_tilemap(map, 16, a(4), 20, a(5)); break;
        }
        std::printf("%08x %d %08x %08x\n", bifi::data::crc32(d.flags), r, bifi::data::crc32(dst),
                    bifi::data::crc32(map));
    }
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc == 3 && !std::strcmp(argv[1], "sprite"))
        return probe_sprite(argv[2]);
    if (argc == 2 && !std::strcmp(argv[1], "ramps"))
        return probe_ramps();
    if (argc == 3 && !std::strcmp(argv[1], "dirty"))
        return probe_dirty(argv[2]);
    if (argc == 4 && !std::strcmp(argv[1], "rng"))
        return probe_rng(argv[2], static_cast<std::uint32_t>(std::strtoul(argv[3], nullptr, 0)));
    if (argc == 4 && !std::strcmp(argv[1], "vpit"))
        return probe_vpit(static_cast<unsigned>(std::strtoul(argv[2], nullptr, 0)),
                          static_cast<unsigned>(std::strtoul(argv[3], nullptr, 0)));
    std::fprintf(stderr, "usage: bifi_probe sprite CASES | ramps\n");
    return 2;
}
