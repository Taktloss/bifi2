// Bi-Fi 2 source port – XP01 modules 300F and 302C (assembler): number conversion.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include <stdexcept>

namespace bifi::engine {

namespace {
const std::uint16_t kSeg300F = core::ghidra_seg(0x300F);
const std::uint16_t kSeg302C = core::ghidra_seg(0x302C);
constexpr std::uint16_t kNoHandler = 0x0019; // 300F:0019 = ret (default of both callbacks)

// Callbacks CS:0011 (overflow) and CS:0013 (no digit): only the default (a bare ret) is ported.
void parse_callback(Xp01& x, std::uint16_t slot)
{
    if (x.mem.u16(kSeg300F, slot) != kNoHandler)
        throw std::logic_error("unported parse_uint callback installed"); // UNVERIFIED path
}
} // namespace

// orig: XP01 300F:0026 parse_uint(s) – decimal digits; CS:000A = number of digits, CS:000C/0E =
// end pointer, CS:0010 = overflow flag (8-bit sum of the high word of each step, as adc dl, dh).
std::uint16_t Xp01::parse_uint(FarPtr s)
{
    std::uint16_t ax = 0;
    std::uint8_t ovf = 0;
    mem.set16(kSeg300F, 0x0A, 0);
    mem.set8(kSeg300F, 0x10, 0);
    mem.set16(kSeg300F, 0x0C, s.off);
    mem.set16(kSeg300F, 0x0E, s.seg);
    std::uint16_t si = s.off;
    for (;;) {
        const auto c = static_cast<std::uint8_t>(mem.u8(s.seg, si) - 0x30);
        if (mem.u8(s.seg, si) < 0x30 || c > 9)
            break;
        const std::uint32_t p = static_cast<std::uint32_t>(ax) * 10;
        const std::uint32_t sum = (p & 0xFFFF) + c;
        ax = static_cast<std::uint16_t>(sum);
        const auto dl = static_cast<std::uint8_t>(p >> 16), dh = static_cast<std::uint8_t>(p >> 24);
        const auto r = static_cast<std::uint8_t>(dl + dh + (sum >> 16));
        ++si;
        if (r != 0)
            ovf |= r;
    }
    mem.set8(kSeg300F, 0x10, ovf);
    mem.set16(kSeg300F, 0x0C, si);
    const auto n = static_cast<std::uint16_t>(si - s.off);
    mem.set16(kSeg300F, 0x0A, n);
    if (n == 0)
        parse_callback(*this, 0x13);
    else if (ovf != 0)
        parse_callback(*this, 0x11);
    return ax;
}

namespace {
// Digits backwards into the buffer ending at CS:0093 (not reentrant).
std::uint16_t put_digits(Xp01& x, std::uint16_t v)
{
    std::uint16_t di = 0x93;
    x.mem.set8(kSeg302C, di, 0);
    do {
        --di;
        x.mem.set8(kSeg302C, di, static_cast<std::uint8_t>('0' + v % 10));
        v /= 10;
    } while (v != 0);
    return di;
}
} // namespace

// orig: XP01 302C:000E utoa_static(v) – decimal string in a static buffer of the code segment
FarPtr Xp01::utoa_static(std::uint16_t v) { return {put_digits(*this, v), kSeg302C}; }

// orig: XP01 302C:0036 itoa_static(v) – like utoa_static, with '-' for negative values
FarPtr Xp01::itoa_static(std::int16_t v)
{
    const auto u = static_cast<std::uint16_t>(v < 0 ? -static_cast<std::uint16_t>(v) : v);
    std::uint16_t di = put_digits(*this, u);
    if (v < 0)
        mem.set8(kSeg302C, --di, '-');
    return {di, kSeg302C};
}

} // namespace bifi::engine
