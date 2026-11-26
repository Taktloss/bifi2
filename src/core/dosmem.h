// Bi-Fi 2 source port – emulated DOS memory (docs/ARCHITECTURE.md §4). The original program
// image is loaded like DOSBox does (PSP at 0814h, image at 0824h); ported code accesses data
// through the original segment:offset addresses.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <algorithm>
#include <vector>

namespace bifi::data {
struct DosImage;
}

namespace bifi::core {

constexpr std::uint16_t kPspSeg = 0x0814;
// Scratch memory of the port for what the original keeps on its stack (e.g. a temporary
// DTA). Outside DOS memory (which ends at 9FFFh like in DOSBox-X) and video memory.
constexpr std::uint16_t kScratchSeg = 0xD000;
constexpr std::uint16_t kLoadSeg = kPspSeg + 0x10;

// Ghidra segment (load base 1000h, as used in docs/ and // orig: comments) -> runtime segment.
constexpr std::uint16_t ghidra_seg(std::uint16_t g)
{
    return static_cast<std::uint16_t>(g - 0x1000 + kLoadSeg);
}

// Far pointer as stored in memory (offset word first).
struct FarPtr {
    std::uint16_t off = 0, seg = 0;

    constexpr bool null() const { return off == 0 && seg == 0; }
    constexpr std::uint32_t linear() const { return static_cast<std::uint32_t>(seg) * 16 + off; }
    // Far pointer arithmetic: only the offset changes (wraps at 64 KiB), as in Turbo C.
    constexpr FarPtr operator+(int n) const { return {static_cast<std::uint16_t>(off + n), seg}; }
    // Huge-pointer style normalisation (orig: XP01 10D7:020D ptr_normalize).
    constexpr FarPtr normalized() const
    {
        std::uint32_t l = linear();
        return {static_cast<std::uint16_t>(l & 15), static_cast<std::uint16_t>(l >> 4)};
    }
    friend constexpr bool operator==(FarPtr a, FarPtr b) { return a.off == b.off && a.seg == b.seg; }
};

class DosMemory {
public:
    static constexpr std::uint32_t kSize = 0x110000; // 1 MiB + HMA-sized slack (no A20 wrap)

    DosMemory() : m_(kSize, 0) {}

    // Copy the unpacked program image to kLoadSeg and apply its relocations (+kLoadSeg).
    void load_program(const data::DosImage& img);
    // All memory zero again (next program of a batch file: "fresh memory").
    void clear() { std::fill(m_.begin(), m_.end(), std::uint8_t{0}); }

    std::uint8_t& b(std::uint32_t lin) { return m_.at(lin); }
    std::uint8_t b(std::uint32_t lin) const { return m_.at(lin); }
    std::uint8_t u8(std::uint16_t seg, std::uint16_t off) const { return b(lin(seg, off)); }
    std::uint16_t u16(std::uint16_t seg, std::uint16_t off) const
    {
        return static_cast<std::uint16_t>(u8(seg, off) | u8(seg, static_cast<std::uint16_t>(off + 1)) << 8);
    }
    std::uint32_t u32(std::uint16_t seg, std::uint16_t off) const
    {
        return u16(seg, off) | static_cast<std::uint32_t>(u16(seg, static_cast<std::uint16_t>(off + 2))) << 16;
    }
    FarPtr ptr(std::uint16_t seg, std::uint16_t off) const
    {
        return {u16(seg, off), u16(seg, static_cast<std::uint16_t>(off + 2))};
    }
    void set8(std::uint16_t seg, std::uint16_t off, std::uint8_t v) { b(lin(seg, off)) = v; }
    void set16(std::uint16_t seg, std::uint16_t off, std::uint16_t v)
    {
        set8(seg, off, static_cast<std::uint8_t>(v));
        set8(seg, static_cast<std::uint16_t>(off + 1), static_cast<std::uint8_t>(v >> 8));
    }
    void set32(std::uint16_t seg, std::uint16_t off, std::uint32_t v)
    {
        set16(seg, off, static_cast<std::uint16_t>(v));
        set16(seg, static_cast<std::uint16_t>(off + 2), static_cast<std::uint16_t>(v >> 16));
    }
    void set_ptr(std::uint16_t seg, std::uint16_t off, FarPtr p)
    {
        set16(seg, off, p.off);
        set16(seg, static_cast<std::uint16_t>(off + 2), p.seg);
    }

    // Byte span at a far pointer (linear, may cross segment boundaries like a huge pointer).
    std::span<std::uint8_t> span(FarPtr p, std::size_t n) { return std::span(m_).subspan(p.linear(), n); }
    std::span<std::uint8_t> span_linear(std::uint32_t lin, std::size_t n) { return std::span(m_).subspan(lin, n); }

    static constexpr std::uint32_t lin(std::uint16_t seg, std::uint16_t off)
    {
        return static_cast<std::uint32_t>(seg) * 16 + off;
    }

    // First paragraph after the loaded image (end of BSS is decided by the program's own
    // memory manager, ported separately).
    std::uint16_t image_end_seg() const { return image_end_seg_; }

private:
    std::vector<std::uint8_t> m_;
    std::uint16_t image_end_seg_ = kLoadSeg;
};

// Convenience view of one segment (e.g. DGROUP).
class Segment {
public:
    Segment(DosMemory& m, std::uint16_t seg) : m_(&m), seg_(seg) {}
    std::uint16_t seg() const { return seg_; }
    std::uint8_t u8(std::uint16_t off) const { return m_->u8(seg_, off); }
    std::uint16_t u16(std::uint16_t off) const { return m_->u16(seg_, off); }
    std::int16_t i16(std::uint16_t off) const { return static_cast<std::int16_t>(m_->u16(seg_, off)); }
    std::uint32_t u32(std::uint16_t off) const { return m_->u32(seg_, off); }
    FarPtr ptr(std::uint16_t off) const { return m_->ptr(seg_, off); }
    void set8(std::uint16_t off, std::uint8_t v) { m_->set8(seg_, off, v); }
    void set16(std::uint16_t off, std::uint16_t v) { m_->set16(seg_, off, v); }
    void set32(std::uint16_t off, std::uint32_t v) { m_->set32(seg_, off, v); }
    void set_ptr(std::uint16_t off, FarPtr p) { m_->set_ptr(seg_, off, p); }

private:
    DosMemory* m_;
    std::uint16_t seg_;
};

} // namespace bifi::core
