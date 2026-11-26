// Bi-Fi 2 source port – probe for differential tests against the original (tests/re/*.py).
// Reads test cases from a file, runs the ported function, prints one CRC-32 per case.
//
//   bifi_probe sprite CASES   – case: int16 clip x0, y0, w, h, x, y; uint32 len; sprite bytes.
//                               Target 320×200, pitch 320, prefilled with (i * 7 + case) & 0xFF.
//   bifi_probe ramps          – pal_ramp_build for all start/n, one hex line each.
//   bifi_probe vpit P N       – N IRQs with period P: counter block + BIOS ticks per IRQ.
//   bifi_probe rng CASES SEED – rnd_range for each uint16 pair (lo, hi): result and state.
//   bifi_probe dirty OPS      – dirty-map operation sequence (see probe_dirty).
//   bifi_probe call IN OUT SSSS:OOOO [word …] [-- SSSS:OOOO …] – ported XP01 functions on a memory snapshot.
//   bifi_probe call00 IN OUT …   – the same for XP00.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <array>
#include <cstring>
#include <unistd.h>
#include <filesystem>
#include <memory>
#include <string>
#include <fstream>
#include <vector>

#include "core/rng.h"
#include "core/vtime.h"
#include "data/crc32.h"
#include "engine/xp00.h"
#include "engine/xp01.h"
#include "core/dos.h"
#include "core/vfs.h"
#include "data/pak.h"
#include "gfx/dirty.h"
#include "gfx/palette.h"
#include "gfx/sprite.h"
#include "gfx/surface.h"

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
    // The test sets the IRQ period directly (CS:0096). set_base_rate only reprograms when the
    // rate differs from the target CS:009A (start value FFFFh), so go through 64h first.
    pit.set_base_rate(0x64);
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

// Surface ops on the VGA screen (surf_set(NULL)): op = uint8 code + 7 × int16 + uint32 image
// length + image. After each op: CRC of the 64000 screen bytes (and of the get_image output).
int probe_surface(const char* path)
{
    std::ifstream f(path, std::ios::binary);
    std::vector<std::uint8_t> in((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::array<std::uint8_t, 0x10000> vga{};
    for (std::size_t i = 0; i < 64000; ++i)
        vga[i] = static_cast<std::uint8_t>(i * 3 + 1);
    bifi::gfx::Surfaces s(vga);
    std::vector<std::uint8_t> got(0x10000);
    int n = 0;
    for (std::size_t p = 0; p + 19 <= in.size();) {
        auto a = [&](int k) { return static_cast<int>(static_cast<std::int16_t>(in[p + 1 + 2 * k] | in[p + 2 + 2 * k] << 8)); };
        unsigned code = in[p];
        int v[7];
        for (int k = 0; k < 7; ++k)
            v[k] = a(k);
        std::uint32_t len = in[p + 15] | in[p + 16] << 8 | in[p + 17] << 16 | static_cast<std::uint32_t>(in[p + 18]) << 24;
        std::span<const std::uint8_t> img(in.data() + p + 19, len);
        p += 19 + len;
        std::uint32_t extra = 0;
        switch (code) {
        case 0: s.fill_rect(v[0], v[1], v[2], v[3], v[4]); break;
        case 1: s.hline(v[0], v[1], v[2], v[4]); break;
        case 2: s.vline(v[0], v[1], v[2], v[4]); break;
        case 3: s.frame_rect(v[0], v[1], v[2], v[3], v[4]); break;
        case 4: s.put_image(v[0], v[1], img); break;
        case 5: s.put_image_part(v[0], v[1], img, v[5], v[6], v[2], v[3]); break;
        case 6:
            std::fill(got.begin(), got.end(), 0);
            s.get_image(v[0], v[1], v[2], v[3], got);
            extra = bifi::data::crc32(std::span(got).first(4 + static_cast<std::size_t>(v[2]) * static_cast<std::size_t>(v[3])));
            break;
        case 7: s.clear(v[4]); break;
        }
        std::printf("%08x %08x\n", bifi::data::crc32(std::span(vga).first(64000)), extra);
        if (const char* dump = std::getenv("BIFI_PROBE_DUMP"); dump && std::atoi(dump) == static_cast<int>(n)) {
            std::ofstream o("probe_dump.bin", std::ios::binary);
            o.write(reinterpret_cast<const char*>(vga.data()), static_cast<std::streamsize>(vga.size()));
        }
        ++n;
    }
    return 0;
}

// DOS file services of a probe run: with BIFI_DATA set, BIFI.PAK plus an own, empty user
// directory per run (files the game writes; the test bench keeps them only for one call
// sequence as well), removed at exit.
struct ProbeDos {
    struct TempDir {
        std::filesystem::path path;
        ~TempDir() { std::error_code ec; if (!path.empty()) std::filesystem::remove_all(path, ec); }
    } user_dir;
    std::unique_ptr<bifi::core::Vfs> vfs;
    std::unique_ptr<bifi::core::Dos> dos;
    void init(bifi::core::DosMemory& mem)
    {
        const char* data = std::getenv("BIFI_DATA");
        if (!data)
            return;
        auto pak = std::make_shared<const bifi::data::PakArchive>(
            bifi::data::PakArchive::open(std::filesystem::path(data) / "BIFI.PAK"));
        user_dir.path = std::filesystem::temp_directory_path() / ("bifi_probe_user_" + std::to_string(::getpid()));
        std::filesystem::remove_all(user_dir.path);
        vfs = std::make_unique<bifi::core::Vfs>(pak, user_dir.path);
        dos = std::make_unique<bifi::core::Dos>(mem, *vfs);
    }
};

// Device log as in tests/re/xp01diff.py: 8-byte entries <kind, a, b, c> (OPL writes, timer
// driver API, port accesses and interrupts of the emulated sound hardware, fresh per run like
// Xp01Diff.enable_pchw per call sequence).
void attach_devices(bifi::engine::Program& x, std::vector<std::uint16_t>& devlog, bifi::core::PcHw& pchw)
{
    x.hw_opl_write = [&devlog](std::uint16_t port, std::uint8_t reg, std::uint8_t val) {
        devlog.insert(devlog.end(), {1, port, reg, val});
    };
    x.hw_tdrv_log = [&devlog](std::uint16_t kind, bifi::core::FarPtr p, std::uint16_t ax) {
        devlog.insert(devlog.end(), {kind, p.seg, p.off, ax});
    };
    x.attach_pchw(&pchw);
    x.hw_devlog = [&devlog](std::uint16_t kind, std::uint16_t a, std::uint16_t b, std::uint16_t c) {
        devlog.insert(devlog.end(), {kind, a, b, c});
    };
}

void write_devlog(std::ofstream& o, const std::vector<std::uint16_t>& devlog)
{
    for (std::uint16_t v : devlog) {
        const char le[2] = {static_cast<char>(v), static_cast<char>(v >> 8)};
        o.write(le, 2);
    }
}

// Watchdog stub of both programs, as in tests/re/xp01diff.py: each call in a busy-wait loop lets
// 1/100 s pass (DS:ticks += 1).
void install_watchdog(bifi::engine::Program& x, std::uint16_t ticks)
{
    // Click countdown (scratch D000:0F18, also in xp01diff.py): when not 0, each watchdog call
    // decrements it; reaching 0 sets the left-press bit in DS:0474 (as the mouse callback does).
    x.hw_watchdog = [&x, ticks] {
        x.ds.set16(ticks, static_cast<std::uint16_t>(x.ds.u16(ticks) + 1));
        const bifi::core::FarPtr click{0x0F18, bifi::core::kScratchSeg};
        if (const std::uint16_t n = x.w(click); n != 0) {
            x.setw(click, 0, static_cast<std::uint16_t>(n - 1));
            if (n == 1)
                x.ds.set16(x.in_ds(0x0474), static_cast<std::uint16_t>(x.ds.u16(x.in_ds(0x0474)) | 0x10));
        }
        // Event script (D000:0F1A index, 0F20 + 8·i {delay, x, y, bits}): the current entry
        // counts down; at 0 the mouse moves (bit 8000h: absolute position DS:0486/0488), with
        // bit 4000h the buttons become bits & 3, otherwise DS:0474 |= bits & 1FFFh; next entry;
        // bit 1000h: key (x = scancode, y = BIOS word, no mouse change); bit 2000h: then
        // input_timer_slot(1).
        const bifi::core::FarPtr idx{0x0F1A, bifi::core::kScratchSeg};
        if (const std::uint16_t i = x.w(idx); i < 16) {
            const bifi::core::FarPtr e{static_cast<std::uint16_t>(0x0F20 + 8 * i), bifi::core::kScratchSeg};
            if (const std::uint16_t delay = x.w(e); delay != 0) {
                x.setw(e, 0, static_cast<std::uint16_t>(delay - 1));
                if (delay == 1) {
                    const std::uint16_t bits = x.w(e, 6);
                    if (bits & 0x8000) { // absolute pointer position
                        x.ds.set16(x.in_ds(0x0486), x.w(e, 2));
                        x.ds.set16(x.in_ds(0x0488), x.w(e, 4));
                        x.ds.set16(x.in_ds(0x0396), static_cast<std::uint16_t>(x.ds.u16(x.in_ds(0x0396)) | 3)); // moved
                    } else if (!(bits & 0x1000)) {
                        x.mouse.mx = static_cast<std::int16_t>(x.mouse.mx + static_cast<std::int16_t>(x.w(e, 2)));
                        x.mouse.my = static_cast<std::int16_t>(x.mouse.my + static_cast<std::int16_t>(x.w(e, 4)));
                    }
                    if (bits & 0x4000 && !(bits & 0x1000)) // mouse buttons (INT 33h/05h)
                        x.mouse.buttons = bits & 3;
                    else if (!(bits & 0x1000))
                        x.ds.set16(x.in_ds(0x0474), static_cast<std::uint16_t>(x.ds.u16(x.in_ds(0x0474)) | (bits & 0x1FFF)));
                    x.setw(idx, 0, static_cast<std::uint16_t>(i + 1));
                    if (bits & 0x1000) // x = scancode, y = BIOS word
                        x.kbd_irq(static_cast<std::uint8_t>(x.w(e, 2)), x.w(e, 4));
                    if (bits & 0x2000) // timer slot 0 of the input module, as from the timer interrupt
                        x.input_timer_slot(1);
                }
            }
        }
    };
}

// Generic engine call: load a memory snapshot (DosMemory::kSize bytes), call one or more
// ported XP01 functions by their Ghidra address with word arguments ("--" separates calls),
// write the memory back, print DX:AX per call. With BIFI_DATA set, DOS file services work on
// the user's BIFI.PAK (and a temporary user directory).
int probe_call(int argc, char** argv)
{
    bifi::core::DosMemory mem;
    std::array<std::uint8_t, 768> dac{};
    {
        std::ifstream f(argv[2], std::ios::binary);
        f.read(reinterpret_cast<char*>(&mem.b(0)), bifi::core::DosMemory::kSize);
        f.read(reinterpret_cast<char*>(dac.data()), dac.size()); // VGA DAC after the memory
    }
    ProbeDos pd;
    pd.init(mem);
    auto& dos = pd.dos;
    bifi::engine::Xp01 x(mem, dos.get());
    x.dac = dac;
    // Mouse hardware of the test (shared with tests/re/xp01diff.py): scratch D000:0F00 =
    // {present, mickeys x, mickeys y, buttons}.
    const bifi::core::FarPtr mhw{0x0F00, bifi::core::kScratchSeg};
    x.mouse.present = x.w(mhw) != 0;
    x.mouse.mx = static_cast<std::int16_t>(x.w(mhw, 2));
    x.mouse.my = static_cast<std::int16_t>(x.w(mhw, 4));
    x.mouse.buttons = x.w(mhw, 6);
    // Same stubs as tests/re/xp01diff.py: each watchdog call in a busy-wait loop lets 1/100 s
    // pass (DS:1CF6 += 1); the retrace wait returns at once.
    x.test_stubs = true;
    std::vector<std::uint16_t> devlog;
    bifi::core::PcHw pchw(mem);
    attach_devices(x, devlog, pchw);
    install_watchdog(x, 0x1CF6);
    for (int i = 4; i < argc;) {
        const std::string name = argv[i++];
        std::vector<std::uint16_t> args;
        while (i < argc && std::strcmp(argv[i], "--") != 0)
            args.push_back(static_cast<std::uint16_t>(std::strtoul(argv[i++], nullptr, 0)));
        ++i; // skip "--"
        auto it = x.probe_functions().find(name);
        if (it == x.probe_functions().end()) {
            std::fprintf(stderr, "unknown function %s\n", name.c_str());
            return 2;
        }
        // the mouse hardware lives in scratch memory, so a POKE between steps reaches it
        x.mouse.mx = static_cast<std::int16_t>(x.w(mhw, 2));
        x.mouse.my = static_cast<std::int16_t>(x.w(mhw, 4));
        x.mouse.buttons = x.w(mhw, 6);
        pchw.pic.set_if(true); // each call starts with IF set (as Emu.call_far)
        try {
            std::printf("%08x\n", it->second(args));
            if (name != "POKE:0000") { // a POKE may just have written the scratch values
                x.setw(mhw, 2, static_cast<std::uint16_t>(x.mouse.mx));
                x.setw(mhw, 4, static_cast<std::uint16_t>(x.mouse.my));
                x.setw(mhw, 6, x.mouse.buttons);
            }
        } catch (const bifi::engine::FatalExit& e) {
            // The original would end the program; report it and keep the memory for analysis.
            std::printf("fatal\n");
            std::fprintf(stderr, "fatal_exit: %s\n", e.what());
            break;
        }
    }
    x.setw(mhw, 2, static_cast<std::uint16_t>(x.mouse.mx));
    x.setw(mhw, 4, static_cast<std::uint16_t>(x.mouse.my));
    x.setw(mhw, 6, x.mouse.buttons);
    std::ofstream o(argv[3], std::ios::binary);
    o.write(reinterpret_cast<const char*>(&mem.b(0)), bifi::core::DosMemory::kSize);
    o.write(reinterpret_cast<const char*>(x.dac.data()), x.dac.size());
    write_devlog(o, devlog);
    return 0;
}

// Like probe_call for XP00 (tests/re/xp00diff.py): memory snapshot + DAC in, ported XP00
// functions by Ghidra address, memory + DAC out, DX:AX per call.
int probe_call00(int argc, char** argv)
{
    bifi::core::DosMemory mem;
    std::array<std::uint8_t, 768> dac{};
    {
        std::ifstream f(argv[2], std::ios::binary);
        f.read(reinterpret_cast<char*>(&mem.b(0)), bifi::core::DosMemory::kSize);
        f.read(reinterpret_cast<char*>(dac.data()), dac.size());
    }
    ProbeDos pd;
    pd.init(mem);
    bifi::engine::Xp00 x(mem, pd.dos.get());
    x.dac = dac;
    const bifi::core::FarPtr mhw{0x0F00, bifi::core::kScratchSeg}; // mouse hardware, as in probe_call
    x.mouse.present = x.w(mhw) != 0;
    x.test_stubs = true;
    std::vector<std::uint16_t> devlog;
    bifi::core::PcHw pchw(mem);
    attach_devices(x, devlog, pchw);
    install_watchdog(x, 0x13E4); // XP00 counter block DS:13D6, +0Eh
    for (int i = 4; i < argc;) {
        const std::string name = argv[i++];
        std::vector<std::uint16_t> args;
        while (i < argc && std::strcmp(argv[i], "--") != 0)
            args.push_back(static_cast<std::uint16_t>(std::strtoul(argv[i++], nullptr, 0)));
        ++i; // skip "--"
        auto it = x.probe_functions().find(name);
        if (it == x.probe_functions().end()) {
            std::fprintf(stderr, "unknown function %s\n", name.c_str());
            return 2;
        }
        x.mouse.mx = static_cast<std::int16_t>(x.w(mhw, 2));
        x.mouse.my = static_cast<std::int16_t>(x.w(mhw, 4));
        x.mouse.buttons = x.w(mhw, 6);
        pchw.pic.set_if(true); // each call starts with IF set (as Emu.call_far)
        try {
            std::printf("%08x\n", it->second(args));
            if (name != "POKE:0000") {
                x.setw(mhw, 2, static_cast<std::uint16_t>(x.mouse.mx));
                x.setw(mhw, 4, static_cast<std::uint16_t>(x.mouse.my));
                x.setw(mhw, 6, x.mouse.buttons);
            }
        } catch (const bifi::engine::FatalExit& e) {
            std::printf("fatal\n");
            std::fprintf(stderr, "fatal_exit: %s\n", e.what());
            break;
        }
    }
    x.setw(mhw, 2, static_cast<std::uint16_t>(x.mouse.mx));
    x.setw(mhw, 4, static_cast<std::uint16_t>(x.mouse.my));
    x.setw(mhw, 6, x.mouse.buttons);
    std::ofstream o(argv[3], std::ios::binary);
    o.write(reinterpret_cast<const char*>(&mem.b(0)), bifi::core::DosMemory::kSize);
    o.write(reinterpret_cast<const char*>(x.dac.data()), x.dac.size());
    write_devlog(o, devlog);
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc == 3 && !std::strcmp(argv[1], "sprite"))
        return probe_sprite(argv[2]);
    if (argc == 2 && !std::strcmp(argv[1], "ramps"))
        return probe_ramps();
    if (argc >= 5 && !std::strcmp(argv[1], "call"))
        return probe_call(argc, argv);
    if (argc >= 5 && !std::strcmp(argv[1], "call00"))
        return probe_call00(argc, argv);
    if (argc == 3 && !std::strcmp(argv[1], "surface"))
        return probe_surface(argv[2]);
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
