// Bi-Fi 2 source port – XP01 module 1060: main program (docs/modules/debugflags.md, frameloop.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
const FarPtr kOptBuf{0x0380, core::kScratchSeg}; // optname_check: '#' + name (bp-50h)
const FarPtr kInitInfo{0x0500, core::kScratchSeg}; // game_init_resources: fileinfo (bp-66h)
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

// orig: XP01 1060:02CF game_init_resources (near) – work buffer, sprite state pointer, sound
// archive, global actions, debug flags; dialog/item/animation resources (developer mode: single
// files from RESOURCE.TMP\, else RESOURCE\DIALOG.DAT + BFROOM.DAT group), global samples.
void Xp01::game_init_resources()
{
    ds.set16(0x2CF2, 0x1000);
    ds.set_ptr(0x2CF4, mem_alloc_fill(0x1000));
    if (ds.ptr(0x2CF4).null())
        fatal_exit_far({});
    ds.set_ptr(0x2CEE, sprite_target_state());
    ds.set_ptr(0x2BE6, mem_alloc_fill(ds.u16(0x176C)));
    p2l_open(static_cast<std::int16_t>(ds.u16(0x02AC)), static_cast<std::int16_t>(ds.u16(0x02B0)));
    actions_set_global({0x0130, core::ghidra_seg(0x3336)});
    ds.set16(0x1F38, debug_flags_from_cmdline());
    const FarPtr fi = kInitInfo;
    if (ds.u16(0x1F38) & 0x8000) {
        setd(fi, 0x55, 0);
        setd(fi, 0x59, 0);
        path_make({0x0275, ds.seg()}, fi, 0x50);
        if (!file_exists(fi))
            ds.set16(0x1F38, ds.u16(0x1F38) & 0x7FFF);
    }
    if (ds.u16(0x1F38) & 0x8000) {
        // Not covered by the differential test: the developer files (RESOURCE.TMP\) are not part
        // of the released game, so this branch is unreachable with the original data.
        file_load(fi);
        ds.set_ptr(0x1F46, ptr(fi, 0x59));
        ds.set_ptr(0x1F42, res_load_tmp(fi, {0x028D, ds.seg()}));
        ds.set_ptr(0x1F30, res_load_tmp(fi, {0x0298, ds.seg()}));
    } else {
        res_load(fi, {0x0BBA, ds.seg()});
        reloc_offset_list(ptr(fi, 0x59));
        const FarPtr t = ptr(fi, 0x59);
        ds.set_ptr(0x1F46, ptr(t, 0));
        ds.set_ptr(0x1F42, ptr(t, 4));
        ds.set_ptr(0x1F30, ptr(t, 8));
        ds.set_ptr(0x1F34, fgroup_open({0x0B6A, ds.seg()}, {}));
    }
    reloc_offset_list(ds.ptr(0x1F46));
    reloc_offset_list(ds.ptr(0x1F42));
    if (!ds.ptr(0x1F30).null()) {
        reloc_offset_list(ds.ptr(0x1F30));
        // Entries from index 1: an animation whose dword +74h reads "ANIS" gets it cleared.
        for (FarPtr p = ds.ptr(0x1F30) + 4;; p = p + 4) {
            const FarPtr q = ptr(p, 0);
            if (q.null())
                break;
            if (w(q, 0x76) == 0x5349 && w(q, 0x74) == 0x4E41)
                setd(q, 0x74, 0);
        }
    }
    global_samples_load();
}

} // namespace bifi::engine
