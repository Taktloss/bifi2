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

namespace bifi::engine {

namespace {
const std::uint16_t kRoomSeg = core::ghidra_seg(0x3181); // room table 3181:0007 + n·44h
constexpr std::uint16_t kRoomCount = 0x5C;
std::uint16_t room_off(std::uint16_t n) { return static_cast<std::uint16_t>(n * 0x44); }
} // namespace

// orig: XP01 29C8:166D timer_set_base_rate (see core/vtime.h; without a PIT: no effect)
std::uint16_t Xp01::timer_set_base_rate(std::uint16_t divisor)
{
    if (pit)
        pit->set_base_rate(divisor);
    return 0; // UNVERIFIED: return value (no caller uses it)
}

// orig: XP01 1060:04BF main_special_state – room entry without a handler (type 0 or table
// end): search from DS:200C for a room of type 1–5 (jump table 1060:0540). Type 5 → that room
// with entry 0; type 1–3 → that room, entry = first exit of the previous room DS:200E; type 4 is
// skipped. Past the table: the first room below DS:200C of type 1–3 (else DS:200C itself).
void Xp01::main_special_state()
{
    auto type = [&](std::uint16_t n) { return mem.u16(kRoomSeg, static_cast<std::uint16_t>(room_off(n) + 7)); };
    auto dx = static_cast<std::int16_t>(ds.u16(0x200C));
    for (; dx < kRoomCount; ++dx) {
        const std::uint16_t t = type(static_cast<std::uint16_t>(dx));
        if (t == 5) {
            ds.set16(0x200C, static_cast<std::uint16_t>(dx));
            ds.set16(0x200A, 0);
            return;
        }
        if (t >= 1 && t <= 3)
            break;
    }
    if (dx >= kRoomCount) {
        dx = 0;
        while (dx < static_cast<std::int16_t>(ds.u16(0x200C))) {
            const std::uint16_t t = type(static_cast<std::uint16_t>(dx));
            if (t == 1 || t == 2 || t == 3)
                break;
            ++dx;
        }
    }
    ds.set16(0x200C, static_cast<std::uint16_t>(dx));
    ds.set16(0x200A, mem.u8(kRoomSeg, static_cast<std::uint16_t>(room_off(ds.u16(0x200E)) + 9)));
}

// orig: XP01 1060:054A main_room_repeat (near) – the handler left with DS:200C = DS:200E: the
// exit DS:200A (minus 2000 when > 2000) is looked up in the room's 15 exits (+09); found → room
// +19 of that slot. With DS:200A ≤ 0 the original compares against the CX left by the room
// handler (uninitialised); the caller passes the substitute (docs/modules/mainloop.md).
void Xp01::main_room_repeat(std::uint16_t cx)
{
    const auto a = static_cast<std::int16_t>(ds.u16(0x200A));
    if (a > 2000)
        cx = static_cast<std::uint16_t>(a - 2000);
    else if (a > 0)
        cx = static_cast<std::uint16_t>(a);
    const std::uint16_t base = room_off(ds.u16(0x200E));
    for (std::uint16_t i = 0; i < 0x0F; ++i) {
        if (mem.u8(kRoomSeg, static_cast<std::uint16_t>(base + i + 9)) == cx) {
            ds.set16(0x200C, mem.u8(kRoomSeg, static_cast<std::uint16_t>(base + i + 0x19)));
            return;
        }
    }
}

// orig: XP01 1060:05A3 main_room_back (near) – DS:200C = −3: entry = first exit of DS:200E
void Xp01::main_room_back()
{
    ds.set16(0x200A, mem.u8(kRoomSeg, static_cast<std::uint16_t>(room_off(ds.u16(0x200E)) + 9)));
}

// orig: XP01 1060:000A xp01_main – start (option "3": DS:02BA), resources, memory probe,
// #MemStat (XP01STAT.DMP), options menu, main loop over the room table, cfg_write, exit.
void Xp01::xp01_main()
{
    std::uint16_t di = 0; // UNVERIFIED: uninitialised in the original without #MemStat at the start
    if (const FarPtr o = cmdline_option({0x0000, kRoomSeg}, 3); !o.null()) {
        const auto si = static_cast<std::int16_t>(parse_uint(o));
        if (si > 7 && si < 0x19)
            ds.set16(0x02BA, static_cast<std::uint16_t>(si));
    }
    sys_init();
    snd_stub(0x044A, {0x3C});
    game_init_resources();
    panels_load();
    {
        const std::uint32_t probe = ds.u16(0x2B0) ? 0x32000 : ds.u16(0x2AC) ? 0x25800 : 0x23000;
        mem_free2(xalloc(probe));
    }
    if (ds.u16(0x1F38) & 8) { // #MemStat: free memory in KB at the start
        const auto kb = static_cast<std::uint16_t>(mem_max_free() >> 10);
        const auto dx = static_cast<std::uint16_t>(0x27F - kb - (ds.u16(0x006F) >> 6));
        ds.set16(0x1EDC, dx);
        di = dx;
        ds.set16(0x1EDA, 0);
        const std::int16_t h = dos_open({0x023A, ds.seg()}, 0);
        if (h >= 0) {
            dos_read(static_cast<std::uint16_t>(h), {0x1EDC, ds.seg()}, 2);
            dos_read(static_cast<std::uint16_t>(h), {0x1EDA, ds.seg()}, 2);
            dos_close(static_cast<std::uint16_t>(h));
        }
    }
    ds.set16(0x200E, 0xFFFF);
    ds.set16(0x200A, 0);
    savegame_load_all();
    const FarPtr back = ds.ptr(0x1D24);
    setw(back, 0, 0x140);
    setw(back, 2, 0xC8);
    setptr(back, 4, back + 8);
    surf_set(back);
    surf_clear(0);
    panel_init();
    ds.set16(0x200E, 0xFFFF);
    options_menu();
    while (static_cast<std::int16_t>(ds.u16(0x200C)) >= 0) {
        const std::uint16_t room = ds.u16(0x200C);
        if (room >= kRoomCount || mem.u16(kRoomSeg, static_cast<std::uint16_t>(room_off(room) + 7)) == 0) {
            main_special_state();
            continue;
        }
        if (ds.u16(0x1F38) & 0x4000)
            timer_set_base_rate(0xFFFF);
        far_call(ptr({static_cast<std::uint16_t>(room_off(room) + 0x33), kRoomSeg}), {});
        if (ds.u16(0x200C) == ds.u16(0x200E))
            main_room_repeat(0xFFFF); // UNVERIFIED substitute for the handler's CX (never a byte)
        else if (static_cast<std::int16_t>(ds.u16(0x200C)) == -3)
            main_room_back();
    }
    cfg_write();
    if (ds.u16(0x1F38) & 8) { // #MemStat: XP01STAT.DMP
        const std::int16_t h = dos_create({0x023A, ds.seg()}, 0x20);
        if (h >= 0) {
            const auto fh = static_cast<std::uint16_t>(h);
            dos_write(fh, {0x1EDC, ds.seg()}, 2);
            dos_write(fh, {0x1EDA, ds.seg()}, 2);
            dos_write(fh, {0x0247, ds.seg()}, 0x0D);
            dos_write_line(fh, utoa_static(di));
            dos_write(fh, {0x0255, ds.seg()}, 0x0B);
            dos_write_line(fh, utoa_static(ds.u16(0x1EDC)));
            dos_write(fh, {0x0261, ds.seg()}, 0x0B);
            dos_write_line(fh, utoa_static(static_cast<std::uint16_t>(ds.u16(0x1EDC) - di)));
            dos_write(fh, {0x026D, ds.seg()}, 7);
            dos_write_line(fh, itoa_static(static_cast<std::int16_t>(ds.u16(0x1EDA))));
            const FarPtr name = ptr({static_cast<std::uint16_t>(room_off(ds.u16(0x1EDA)) + 0x37), kRoomSeg});
            if (!name.null())
                dos_write_line(fh, name);
            dos_close(fh);
        }
    }
    fatal_exit_far({}); // orig: fatal_exit(NULL, NULL) – normal end of the program
}

} // namespace bifi::engine
