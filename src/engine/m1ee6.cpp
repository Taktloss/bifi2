// Bi-Fi 2 source port – XP01 module 1EE6: savegame and options file (docs/formats/savegame.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
// stack locals (bp-relative in the original): file info {path[50h], +51 size, +55 max, +59 buffer}
// and the 1Dh-byte options record
const FarPtr kSaveFi{0x0E00, core::kScratchSeg};
const FarPtr kCfgRec{0x0E60, core::kScratchSeg};
constexpr std::uint16_t kSavSize = 0x0D15;
constexpr std::uint16_t kCfgSize = 0x001D;
constexpr std::uint16_t kSumWords = 0x0685; // from +14h: up to +D1Dh, 9 bytes past the buffer (sic)
} // namespace

FarPtr Xp01::savegame_buffer() const { return {0x0000, core::ghidra_seg(0x3374)}; }

// orig: XP01 1EE6:000E cfg_checksum(cfg) (near) – rnd_seed(seed +0Ah); acc = seed; five words
// from +12h: acc += w, acc *= 3E5h (32 bits).
std::uint32_t Xp01::cfg_checksum(FarPtr cfg)
{
    std::uint32_t acc = d(cfg, 0x0A);
    rnd_seed(acc);
    for (int i = 0; i < 5; ++i) {
        acc += w(cfg, 0x12 + 2 * i);
        acc *= 0x3E5;
    }
    return acc;
}

// orig: XP01 1EE6:0079 savegame_load_all – SAVEGAME.CFG (options) and SAVEGAME.SAV (game state),
// each only with the exact size; a bad SAV ends the program (message DS:17E6).
void Xp01::savegame_load_all()
{
    const FarPtr buf = savegame_buffer();
    mem_set(buf, 0, kSavSize);
    path_make({0x0B4E, ds.seg()}, kSaveFi, 0x50);
    if (dos_file_size(kSaveFi) == kCfgSize) {
        setd(kSaveFi, 0x55, kCfgSize);
        setptr(kSaveFi, 0x59, kCfgRec);
        file_load(kSaveFi);
        if (w(kCfgRec, 2) == 0x6946 && w(kCfgRec, 0) == 0x6942 && w(kCfgRec, 6) == 0x0047 &&
            w(kCfgRec, 4) == 0x4643 && cfg_checksum(kCfgRec) == d(kCfgRec, 0x0E)) {
            ds.set16(0x17CE, w(kCfgRec, 0x12));
            mouse_speed_apply();
            mem_copy(kCfgRec + 0x14, {0x175C, ds.seg()}, 8);
        }
    }
    path_make({0x0B5C, ds.seg()}, kSaveFi, 0x50);
    if (dos_file_size(kSaveFi) != kSavSize)
        return;
    setd(kSaveFi, 0x55, kSavSize);
    setptr(kSaveFi, 0x59, buf);
    file_load(kSaveFi);
    rnd_seed(d(buf, 0x0A));
    auto sum = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(rnd_range(1, 0xFFFE))));
    std::uint16_t x = rnd_range(1, 0xFFFE);
    for (std::uint16_t i = 0; i < kSumWords; ++i) {
        const std::uint16_t v = w(buf, 0x14 + 2 * i);
        sum += static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v)));
        x ^= v;
    }
    if (d(buf, 0x0E) != sum || w(buf, 0x12) != x || w(buf, 2) != 0x6946 || w(buf, 0) != 0x6942 ||
        w(buf, 6) != 0x0056 || w(buf, 4) != 0x4153)
        fatal_exit(0x17E6);
    ds.set16(0x1810, 1);
    savegame_restore();
}

// orig: XP01 1EE6:023F savegame_write (near) – only when DS:180E; seed = BIOS ticks 0000:046C.
void Xp01::savegame_write()
{
    if (ds.u16(0x180E) == 0)
        return;
    path_make({0x0B5C, ds.seg()}, kSaveFi, 0x50);
    const FarPtr buf = savegame_buffer();
    setw(buf, 0x0C, mem.u16(0, 0x046E));
    setw(buf, 0x0A, mem.u16(0, 0x046C));
    rnd_seed(d(buf, 0x0A));
    setd(buf, 0x0E, static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(rnd_range(1, 0xFFFE)))));
    setw(buf, 0x12, rnd_range(1, 0xFFFE));
    setb(buf, 0x0D14, 0);
    setw(buf, 2, 0x6946);
    setw(buf, 0, 0x6942);
    setw(buf, 6, 0x0056);
    setw(buf, 4, 0x4153);
    setw(buf, 8, ds.u16(0x17E4));
    for (std::uint16_t i = 0; i < kSumWords; ++i) {
        const std::uint16_t v = w(buf, 0x14 + 2 * i);
        setd(buf, 0x0E, d(buf, 0x0E) + static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v))));
        setw(buf, 0x12, static_cast<std::uint16_t>(w(buf, 0x12) ^ v));
    }
    const std::int16_t h = dos_create(kSaveFi, 0x20);
    if (h < 0)
        fatal_exit(0x08B4, kSaveFi);
    if (dos_write(static_cast<std::uint16_t>(h), buf, kSavSize) != static_cast<std::int16_t>(kSavSize))
        fatal_exit(0x08DC, kSaveFi);
    dos_close(static_cast<std::uint16_t>(h));
}

// orig: XP01 1EE6:0371 cfg_write – only when DS:1F2E; SAVEGAME.CFG with mouse speed and text timing.
void Xp01::cfg_write()
{
    if (ds.u16(0x1F2E) == 0)
        return;
    path_make({0x0B4E, ds.seg()}, kSaveFi, 0x50);
    setw(kCfgRec, 2, 0x6946);
    setw(kCfgRec, 0, 0x6942);
    setw(kCfgRec, 6, 0x0047);
    setw(kCfgRec, 4, 0x4643);
    setw(kCfgRec, 8, ds.u16(0x17E4));
    setw(kCfgRec, 0x12, ds.u16(0x17CE));
    mem_copy({0x175C, ds.seg()}, kCfgRec + 0x14, 8);
    setb(kCfgRec, 0x1C, 0);
    setw(kCfgRec, 0x0C, mem.u16(0, 0x046E));
    setw(kCfgRec, 0x0A, mem.u16(0, 0x046C));
    setd(kCfgRec, 0x0E, cfg_checksum(kCfgRec));
    const std::int16_t h = dos_create(kSaveFi, 0x20);
    if (h < 0)
        fatal_exit(0x08B4, kSaveFi);
    if (dos_write(static_cast<std::uint16_t>(h), kCfgRec, kCfgSize) != static_cast<std::int16_t>(kCfgSize))
        fatal_exit(0x08DC, kSaveFi);
    dos_close(static_cast<std::uint16_t>(h));
}

// orig: XP01 1EE6:0444 savegame_save – current room (DS:200E ≥ 0) saved and pushed on the room
// history only for the copy, state packed into 3374:0000, then written.
void Xp01::savegame_save()
{
    const auto room = static_cast<std::int16_t>(ds.u16(0x200E));
    if (room < 0)
        return;
    ani_save_state({static_cast<std::uint16_t>((ds.u16(0x200E) << 5) + 0x2018), ds.seg()});
    ds.set16(0x2010, static_cast<std::uint16_t>(ds.u16(0x2010) + 1));
    ds.set16(static_cast<std::uint16_t>(0x2010 + (ds.u16(0x2010) << 1)), ds.u16(0x200E));
    const FarPtr buf = savegame_buffer();
    mem_copy({0x2B98, ds.seg()}, buf + 0x14, 0x4E);
    mem_copy({0x2018, ds.seg()}, buf + 0x62, 0xB80);
    mem_copy({0x2010, ds.seg()}, buf + 0xBE2, 8);
    mem_copy({0x176E, ds.seg()}, buf + 0xBEA, 0x30);
    mem_copy({0x1662, ds.seg()}, buf + 0xC1A, 0xFA);
    ds.set16(0x2010, static_cast<std::uint16_t>(ds.u16(0x2010) - 1));
    ds.set16(0x180E, 1);
    ds.set16(0x1810, 1);
    savegame_write();
}

// orig: XP01 1EE6:050F savegame_goto_loaded – with a loaded state: room 91 (pseudo room), entry 1
void Xp01::savegame_goto_loaded()
{
    if (ds.u16(0x1810) == 0)
        return;
    ds.set16(0x200C, 0x5B);
    ds.set16(0x200A, 1);
}

// orig: XP01 1EE6:0523 savegame_restore – room handler of room 91: state back from 3374:0000;
// target room = top of the room history, entry −1. Of the 0FAh bytes saved from DS:1662 only
// 3Ah come back (sic).
void Xp01::savegame_restore()
{
    if (ds.u16(0x1810) == 0)
        return;
    const FarPtr buf = savegame_buffer();
    mem_copy(buf + 0xBE2, {0x2010, ds.seg()}, 8);
    mem_copy(buf + 0xBEA, {0x176E, ds.seg()}, 0x30);
    ds.set16(0x200E, 0xFFFF);
    ds.set16(0x200C, ds.u16(static_cast<std::uint16_t>(0x2010 + (ds.u16(0x2010) << 1))));
    ds.set16(0x2010, static_cast<std::uint16_t>(ds.u16(0x2010) - 1));
    ds.set16(0x200A, 0xFFFF);
    mem_copy(buf + 0x14, {0x2B98, ds.seg()}, 0x4E);
    mem_copy(buf + 0x62, {0x2018, ds.seg()}, 0xB80);
    mem_copy(buf + 0xC1A, {0x1662, ds.seg()}, 0x3A);
}

// orig: XP01 1EE6:05D3 mouse_speed_apply – DS:17CE (0–4, otherwise 1) → mickey divisors
// DS:047A (x) / DS:047C (y): 10/10, 20/20, 40/40, 20/40, 40/20 (decimal).
void Xp01::mouse_speed_apply()
{
    static constexpr std::uint16_t kX[5] = {0x0A, 0x14, 0x28, 0x14, 0x28};
    static constexpr std::uint16_t kY[5] = {0x0A, 0x14, 0x28, 0x28, 0x14};
    std::uint16_t s = ds.u16(0x17CE);
    if (s > 4) {
        ds.set16(0x17CE, 1);
        s = 1;
    }
    ds.set16(0x047C, kY[s]);
    ds.set16(0x047A, kX[s]);
}

} // namespace bifi::engine
