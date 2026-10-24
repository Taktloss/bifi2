// Bi-Fi 2 source port – XP01 module 1060: main program (docs/modules/debugflags.md, frameloop.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
const FarPtr kOptBuf{0x0380, core::kScratchSeg}; // optname_check: '#' + name (bp-50h)
} // namespace

// orig: XP01 1060:05BA optname_decode(dst, src) (near) – the first byte of src selects the
// decoding of the rest (table 1060:066C): 'a' reversed, 'b' every byte - 1, 'c' first letter
// upper case (done IN PLACE in src, "and 0DFh"), 0 nothing, other: copied unchanged. No
// terminator is written; returns the end of dst.
FarPtr Xp01::optname_decode(FarPtr dst, FarPtr src)
{
    if (src.null())
        return dst;
    const std::uint8_t sel = b(src, 0);
    src = src + 1;
    auto put = [&](std::uint8_t c) {
        setb(dst, 0, c);
        dst = dst + 1;
    };
    switch (sel) {
    case 0:
        break;
    case 'a':
        for (auto n = static_cast<std::int16_t>(str_len(src)); n > 0; --n)
            put(b(src, static_cast<std::uint16_t>(n - 1)));
        break;
    case 'b':
        for (; b(src, 0); src = src + 1)
            put(static_cast<std::uint8_t>(b(src, 0) - 1));
        break;
    case 'c':
        setb(src, 0, b(src, 0) & 0xDF);
        [[fallthrough]];
    default:
        for (; b(src, 0); src = src + 1)
            put(b(src, 0));
        break;
    }
    return dst;
}

// orig: XP01 1060:067C optname_check(flag, a, b) (near) – "#" + decode(a) + decode(b) given on
// the command line (exact, case-sensitive) -> flag, else 0.
std::uint16_t Xp01::optname_check(std::uint16_t flag, FarPtr a, FarPtr bb)
{
    FarPtr e = optname_decode(kOptBuf + 1, a);
    e = optname_decode(e, bb);
    setb(e, 0, 0);
    setb(kOptBuf, 0, '#');
    return cmdline_option(kOptBuf, 0).null() ? 0 : flag;
}

// orig: XP01 1060:06C7 debug_flags_from_cmdline (near)
std::uint16_t Xp01::debug_flags_from_cmdline()
{
    const std::uint16_t far_seg = core::ghidra_seg(0x3181);
    struct Opt {
        std::uint16_t flag;
        FarPtr a, b;
    };
    const Opt opts[] = {
        {0xFFFF, {0x189C, far_seg}, {0x0088, ds.seg()}}, {0x7FFF, {0x1894, far_seg}, {0x0088, ds.seg()}},
        {0x803F, {0x1894, far_seg}, {0x0094, ds.seg()}}, {0x0001, {0x1877, far_seg}, {0x0094, ds.seg()}},
        {0x0002, {0x187D, far_seg}, {0x00A1, ds.seg()}}, {0x0008, {0x1883, far_seg}, {0x009B, ds.seg()}},
        {0x0010, {0x188E, far_seg}, {0x008D, ds.seg()}}, {0x0020, {0x00A7, ds.seg()}, {0x1888, far_seg}},
    };
    std::uint16_t r = 0;
    for (const Opt& o : opts)
        r |= optname_check(o.flag, o.a, o.b);
    return r;
}

} // namespace bifi::engine
