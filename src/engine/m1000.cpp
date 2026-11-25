// Bi-Fi 2 source port – XP01 segment 1000 (Turbo C runtime helpers used by ported code).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include <cstdio>
#include <stdexcept>
#include <string>

namespace bifi::engine {

namespace {

FarPtr huge_add(FarPtr p, std::uint32_t v)
{
    std::uint32_t sum = static_cast<std::uint32_t>(p.off) + (v & 0xFFFF);
    auto seg = static_cast<std::uint16_t>(p.seg + (sum >> 16 ? 0x1000 : 0));
    seg = static_cast<std::uint16_t>(seg + ((v >> 16 & 0xF) << 12)); // only the low nibble of the high word
    seg = static_cast<std::uint16_t>(seg + ((sum & 0xFFFF) >> 4));
    return {static_cast<std::uint16_t>(sum & 0xF), seg};
}

FarPtr huge_sub(FarPtr p, std::uint32_t v)
{
    auto lo = static_cast<std::uint16_t>(v);
    auto diff = static_cast<std::uint16_t>(p.off - lo);
    auto seg = static_cast<std::uint16_t>(p.seg - (p.off < lo ? 0x1000 : 0));
    seg = static_cast<std::uint16_t>(seg - ((v >> 16 & 0xF) << 12));
    seg = static_cast<std::uint16_t>(seg + (diff >> 4));
    return {static_cast<std::uint16_t>(diff & 0xF), seg};
}

} // namespace

// orig: XP01 1000:02F2 huge_add_assign (Turbo C PADA@) – *p += v, result normalised; a
// negative v goes to the subtraction path (and vice versa in 1000:0336).
FarPtr Program::huge_add_assign(FarPtr p, std::int32_t v)
{
    return v < 0 ? huge_sub(p, 0u - static_cast<std::uint32_t>(v)) : huge_add(p, static_cast<std::uint32_t>(v));
}

// orig: XP01 1000:0336 huge_sub_assign (Turbo C PSBA@)
FarPtr Xp01::huge_sub_assign(FarPtr p, std::int32_t v)
{
    return v < 0 ? huge_add(p, 0u - static_cast<std::uint32_t>(v)) : huge_sub(p, static_cast<std::uint32_t>(v));
}

} // namespace bifi::engine

namespace bifi::engine {

// orig: XP01 1000:0290 tc_lxlsh (Turbo C LXLSH@) – 32-bit shift left by cl; counts >= 16 use
// "shl dx, cl-16" with the CPU's 5-bit count mask (so 32 gives 0, 48 gives v << 16 again).
std::uint32_t Xp01::tc_lxlsh(std::uint32_t v, std::uint8_t cl)
{
    auto ax = static_cast<std::uint16_t>(v), dx = static_cast<std::uint16_t>(v >> 16);
    auto shl16 = [](std::uint16_t x, unsigned n) {
        n &= 31;
        return n >= 16 ? std::uint16_t{0} : static_cast<std::uint16_t>(x << n);
    };
    auto shr16 = [](std::uint16_t x, unsigned n) {
        n &= 31;
        return n >= 16 ? std::uint16_t{0} : static_cast<std::uint16_t>(x >> n);
    };
    if (cl < 16) {
        std::uint16_t bx = ax;
        ax = shl16(ax, cl);
        dx = static_cast<std::uint16_t>(shl16(dx, cl) | shr16(bx, static_cast<std::uint8_t>(16 - cl)));
    } else {
        dx = shl16(ax, static_cast<std::uint8_t>(cl - 16));
        ax = 0;
    }
    return static_cast<std::uint32_t>(dx) << 16 | ax;
}

} // namespace bifi::engine

namespace bifi::engine {

// orig: XP01 1000:01C8 tc_lxmul (Turbo C LXMUL@) – low 32 bits of the product.
std::uint32_t Xp01::tc_lxmul(std::uint32_t a, std::uint32_t b)
{
    return a * b;
}

// orig: XP01 1000:01E2 tc_ldiv (Turbo C LDIV@) – signed 32-bit division, quotient truncated
// towards zero (low 32 bits; −80000000h / −1 stays 80000000h as in the shift loop). A divisor
// of 0 raises the CPU divide error (INT 0) in the original.
std::uint32_t Xp01::tc_ldiv(std::uint32_t a, std::uint32_t b)
{
    if (b == 0)
        throw std::logic_error("tc_ldiv: division by zero (INT 0 in the original)");
    return static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(a)) /
                                      static_cast<std::int32_t>(b));
}

// orig: XP01 1000:02B1 tc_lxrsh (Turbo C LXRSH@) – arithmetic shift right; counts >= 16 shift
// the high word by cl-16 (5-bit CPU mask), the high word becomes the sign.
std::uint32_t Xp01::tc_lxrsh(std::uint32_t v, std::uint8_t cl)
{
    const auto ax = static_cast<std::uint16_t>(v);
    const auto dx = static_cast<std::int16_t>(v >> 16);
    if (cl < 16) {
        if (cl == 0)
            return v;
        const auto lo = static_cast<std::uint16_t>((ax >> cl) | static_cast<std::uint16_t>(static_cast<std::uint16_t>(dx) << (16 - cl)));
        const auto hi = static_cast<std::uint16_t>(dx >> cl);
        return static_cast<std::uint32_t>(hi) << 16 | lo;
    }
    const unsigned n = (cl - 16u) & 31u;
    const auto lo = static_cast<std::uint16_t>(n >= 16 ? (dx < 0 ? 0xFFFF : 0) : static_cast<std::uint16_t>(dx >> n));
    const std::uint16_t hi = dx < 0 ? 0xFFFF : 0;
    return static_cast<std::uint32_t>(hi) << 16 | lo;
}

// Far call through a function pointer stored in memory (room hooks etc.): dispatched to the
// ported function registered under the original address (same table as the differential
// tests). Calling an address that is not ported yet is a port error, not original behaviour.
bool Xp01::is_ported(FarPtr fn)
{
    char key[16];
    std::snprintf(key, sizeof key, "%04X:%04X", static_cast<unsigned>(fn.seg - core::kLoadSeg + 0x1000), fn.off);
    return probe_functions().count(key) != 0;
}

std::uint32_t Xp01::far_call(FarPtr fn, const std::vector<std::uint16_t>& args)
{
    char key[16];
    std::snprintf(key, sizeof key, "%04X:%04X", static_cast<unsigned>(fn.seg - core::kLoadSeg + 0x1000), fn.off);
    const auto& fns = probe_functions();
    auto it = fns.find(key);
    if (it == fns.end() && test_stubs && mem.u8(fn.seg, fn.off) == 0xB8 &&
        mem.u8(fn.seg, static_cast<std::uint16_t>(fn.off + 3)) == 0xCB)
        return mem.u16(fn.seg, static_cast<std::uint16_t>(fn.off + 1));
    if (it == fns.end() && lenient_unported) {
        if (on_unported)
            on_unported(key);
        return 0;
    }
    if (it == fns.end())
        throw std::logic_error(std::string("far call to function not ported yet: XP01 ") + key);
    return it->second(args);
}

} // namespace bifi::engine
