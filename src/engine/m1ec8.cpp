// Bi-Fi 2 source port – XP01 module 1EC8: sound samples (global 0..14, per room 15..46).
// Slots: DS:1F4A far[48]. Room masks: 3336:0000 uint32[40]; sample number per slot: 3336:00A0.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
constexpr std::uint16_t kSlots = 0x1F4A;
constexpr std::uint16_t kDigital = 0x02B0; // digital output active
constexpr std::uint16_t kFlags = 0x1F38;   // debug flags
const FarPtr kSmpInfo{0x0480, core::kScratchSeg}; // sample_file_load: fileinfo (bp-62h)
} // namespace

// orig: XP01 1EC8:0005 sample_file_load(n) – developer mode: SMP\BFnn.SMP (two digits at the
// first '%'), NULL if missing.
FarPtr Xp01::sample_file_load(std::int16_t n)
{
    setd(kSmpInfo, 0x55, 0);
    setd(kSmpInfo, 0x59, 0);
    path_make({0x17D6, ds.seg()}, kSmpInfo, 0x50);
    FarPtr p = str_find(kSmpInfo, '%');
    if (n < 10) {
        setb(p, 0, '0');
        setb(p, 1, static_cast<std::uint8_t>('0' + n));
    } else {
        setb(p, 0, static_cast<std::uint8_t>('0' + n / 10));
        setb(p, 1, static_cast<std::uint8_t>('0' + n % 10));
    }
    if (!file_exists(kSmpInfo))
        return {};
    file_load(kSmpInfo);
    return ptr(kSmpInfo, 0x59);
}

// orig: XP01 1EC8:00AD sample_get(slot) – NULL without digital output; else sample number
// 3336:(00A0 + slot) from the developer file or PSMP2L table A (number + 2).
FarPtr Xp01::sample_get(std::int16_t slot)
{
    if (!ds.u16(kDigital))
        return {};
    const std::uint8_t n = b(FarPtr{static_cast<std::uint16_t>(slot + 0xA0), core::ghidra_seg(0x3336)});
    if (ds.u16(kFlags) & 0x8000)
        return sample_file_load(n);
    return p2l_get_a(n + 2, {}, 0);
}

// orig: XP01 1EC8:00FA room_samples_load(room) – slots 46..15 whose bit (slot - 15) is set in the
// room's mask and that are still empty. Slot 47 would use bit 32 (shift result 0): never loaded.
void Xp01::room_samples_load(std::int16_t room)
{
    if (!ds.u16(kDigital) || room <= 0 || room >= 0x28)
        return;
    const std::uint32_t mask = d(FarPtr{static_cast<std::uint16_t>(room * 4), core::ghidra_seg(0x3336)});
    if (!mask)
        return;
    for (std::int16_t i = 0x2F; i >= 0x0F; --i) {
        if (!(mask & tc_lxlsh(1, static_cast<std::uint8_t>(i - 15))))
            continue;
        if (!ds.ptr(static_cast<std::uint16_t>(kSlots + i * 4)).null())
            continue;
        ds.set_ptr(static_cast<std::uint16_t>(kSlots + i * 4), sample_get(i));
    }
}

// orig: XP01 1EC8:0187 room_samples_free – slots 47..15
void Xp01::room_samples_free()
{
    for (std::int16_t i = 0x2F; i >= 0x0F; --i) {
        const auto o = static_cast<std::uint16_t>(kSlots + i * 4);
        if (ds.ptr(o).null())
            continue;
        mem_free(ds.ptr(o));
        ds.set_ptr(o, {});
    }
}

// orig: XP01 1EC8:01CC global_samples_load – slots 14..0
void Xp01::global_samples_load()
{
    for (std::int16_t i = 14; i >= 0; --i)
        ds.set_ptr(static_cast<std::uint16_t>(kSlots + i * 4), sample_get(i));
}

} // namespace bifi::engine
