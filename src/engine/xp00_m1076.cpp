// Bi-Fi 2 source port – XP00 module 1076 (C): system start, files, allocation with abort.
// Counterpart of XP01 1104 (engine/m1104.cpp): the same logic, XP00's own DGROUP addresses.
// Doc: docs/modules/xp00.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp00.h"

#include <string>

namespace bifi::engine {

namespace {
constexpr std::uint16_t kRibMagic = 0x02A6; // DS:02A6 "RIB\0" (XP01 DS:04BC)
// Messages (format strings, at most one %s): XP01 equivalent in brackets.
constexpr std::uint16_t kMsgNoMemory = 0x0353; // (06EC) not enough memory
constexpr std::uint16_t kMsgNoFile = 0x057D;   // (0916) file not found
constexpr std::uint16_t kMsgTooBig = 0x0471;   // (080A) file larger than the buffer
constexpr std::uint16_t kMsgOpen = 0x049A;     // (0833) cannot open
constexpr std::uint16_t kMsgRead = 0x04F2;     // (088B) read error
constexpr std::uint16_t kMsgSeek = 0x05A4;     // (093D) seek error
constexpr std::uint16_t kArgv = 0x006D;        // DS:006D argv (XP01 DS:0061)
const FarPtr kFileHdr8{0x0270, core::kScratchSeg}; // file_load: 8-byte header (bp-0Ch), as XP01
const FarPtr kFgPath{0x0200, core::kScratchSeg};   // fgroup_open: path (bp-66h, 51h bytes), as XP01
const FarPtr kFgHdr8{0x0260, core::kScratchSeg};   // fgroup_open: 8-byte entry header (bp-16h), as XP01
const FarPtr kVersionFi{0x0E00, core::kScratchSeg}; // version_check: fileinfo bp-6Ah, as XP01 kSysFi
const FarPtr kMainPath{0x0E80, core::kScratchSeg};  // xp00_main: path *SAVEGAME.SAV (bp-5Eh, 50h)
bool lt(std::uint32_t a, std::uint32_t b) { return static_cast<std::int32_t>(a) < static_cast<std::int32_t>(b); }
} // namespace

// orig: XP00 1076:080C fatal_exit (= XP01 1104:084E). As in XP01 the port stops with an
// exception carrying the message (format string with one %s substituted); the original
// shuts sound/timer/input down, prints the message, sets errorlevel DS:00A6 = FFFFh and exits.
void Xp00::fatal_exit(std::uint16_t fmt_off, FarPtr arg)
{
    auto read = [&](FarPtr p) {
        std::string s;
        for (std::uint16_t i = 0; i < 200 && b(p, i); ++i)
            s.push_back(static_cast<char>(b(p, i)));
        return s;
    };
    std::string fmt = read({fmt_off, ds.seg()});
    if (auto pos = fmt.find("%s"); pos != std::string::npos && !arg.null())
        fmt.replace(pos, 2, read(arg));
    throw FatalExit(fmt);
}

// orig: XP00 1076:094D unpack_in_memory(src, srclen, dst, dstmax) (= XP01 1104:09C0) – RIB or
// raw; dst NULL -> xalloc(size + dstmax) (sic: dstmax is added to the size).
FarPtr Xp00::unpack_in_memory(FarPtr src, std::uint32_t srclen, FarPtr dst, std::uint32_t dstmax)
{
    if (!lt(srclen, 8) && mem_cmp_len({kRibMagic, ds.seg()}, src, 4) == 4) {
        src = src + 4;
        srclen -= 8;
        std::uint32_t unpacked = d(src);
        src = src + 4;
        if (dst.null())
            dst = xalloc(unpacked + dstmax);
        else if (lt(dstmax, unpacked))
            fatal_exit(kMsgNoMemory);
        mem_copy_huge(src, dst, srclen);
        rib_unpack(dst, srclen, unpacked);
        return dst;
    }
    if (dst.null())
        dst = xalloc(srclen + dstmax);
    else if (lt(dstmax, srclen))
        fatal_exit(kMsgNoMemory);
    mem_copy_huge(src, dst, srclen);
    return dst;
}

// orig: XP00 1076:0A71 file_load(fileinfo) (XP01 1104:0AE4; compiled differently, same logic) –
// {+00 name[81], +51 size, +55 max, +59 buffer}; RIB files are unpacked (size = unpacked
// size); buffer NULL -> allocated with the size. "size high word > 7FFFh" = negative size.
void Xp00::file_load(FarPtr fi)
{
    auto size = static_cast<std::uint32_t>(dos_file_size(fi));
    if (static_cast<std::int32_t>(size) < 0)
        fatal_exit(kMsgNoFile, fi);
    std::int16_t h = dos_open(fi, 0);
    if (h < 0)
        fatal_exit(kMsgOpen, fi);
    bool packed = false;
    setd(fi, 0x51, size);
    if (static_cast<std::int32_t>(size) > 8) {
        if (dos_read(static_cast<std::uint16_t>(h), kFileHdr8, 8) != 8)
            fatal_exit(kMsgRead, fi);
        if (mem_cmp_len({kRibMagic, ds.seg()}, kFileHdr8, 4) == 4) {
            packed = true;
            size -= 8;
            setd(fi, 0x51, d(kFileHdr8, 4));
        } else {
            file_seek_or_die(fi, static_cast<std::uint16_t>(h), 0);
        }
    }
    if (ptr(fi, 0x59).null())
        fileinfo_alloc(fi + 0x55, d(fi, 0x51));
    else if (static_cast<std::int32_t>(d(fi, 0x51)) > static_cast<std::int32_t>(d(fi, 0x55)))
        fatal_exit(kMsgTooBig, fi);
    if (!file_read_huge(static_cast<std::uint16_t>(h), ptr(fi, 0x59), size))
        fatal_exit(kMsgRead, fi);
    dos_close(static_cast<std::uint16_t>(h));
    if (packed)
        rib_unpack(ptr(fi, 0x59), size, d(fi, 0x51));
}

// orig: XP00 1076:0C0E fileinfo_alloc(p, size) (= XP01 1104:0C81) – p+0 = size, p+4 = xalloc(size).
void Xp00::fileinfo_alloc(FarPtr p, std::uint32_t size)
{
    setd(p, 0, size);
    setptr(p, 4, xalloc(size));
}

// orig: XP00 1076:0C74 path_make(name, dst, max) (XP01 1104:0CE7) – names without a leading
// '*' get the program directory (argv[0], cut after the last '\' by the system start) in front.
void Xp00::path_make(FarPtr name, FarPtr dst, std::uint16_t max)
{
    std::uint16_t si = max;
    if (b(name) == '*') {
        name = name + 1;
    } else {
        str_copy_n(ptr(ds.ptr(kArgv)), dst, si);
        setb(dst, si, 0);
        std::uint16_t len = str_len(dst);
        dst = dst + len;
        si = static_cast<std::uint16_t>(si - len);
    }
    str_copy_n(name, dst, si);
    setb(dst, si, 0);
}

// orig: XP00 1076:0CE5 file_load_into(name, buf, max) (= XP01 1104:0D58) – whole file; size.
std::uint32_t Xp00::file_load_into(FarPtr name, FarPtr buf, std::uint32_t max)
{
    auto size = static_cast<std::uint32_t>(dos_file_size(name));
    if (static_cast<std::int32_t>(size) < 0)
        fatal_exit(kMsgNoFile, name);
    if (static_cast<std::int32_t>(size) > static_cast<std::int32_t>(max))
        fatal_exit(kMsgTooBig, name);
    std::int16_t h = dos_open(name, 2);
    if (h < 0)
        fatal_exit(kMsgOpen, name);
    if (!file_read_huge(static_cast<std::uint16_t>(h), buf, size))
        fatal_exit(kMsgRead, name);
    dos_close(static_cast<std::uint16_t>(h));
    return size;
}

// orig: XP00 1076:0ECF xalloc (= XP01 1104:0F42) – mem_alloc_huge_fill or abort.
FarPtr Xp00::xalloc(std::uint32_t size)
{
    FarPtr p = mem_alloc_huge_fill(size);
    if (p.null())
        fatal_exit(kMsgNoMemory);
    return p;
}

// orig: XP00 1076:0FF8 file_seek_or_die (near, = XP01 1104:106B)
void Xp00::file_seek_or_die(FarPtr name, std::uint16_t handle, std::uint32_t pos)
{
    if (static_cast<std::uint32_t>(dos_seek(handle, static_cast<std::int32_t>(pos))) != pos)
        fatal_exit(kMsgSeek, name);
}

// orig: XP00 1076:1029 res_load_from_group(group, i) (near, = XP01 1104:109C)
FarPtr Xp00::res_load_from_group(FarPtr group, std::uint16_t i)
{
    const std::uint32_t lo = d(group, i * 4);
    const std::uint32_t hi = d(group, (i + 1) * 4);
    return unpack_in_memory(ptr_add(group, lo), hi - lo, {}, 0);
}

// orig: XP00 1076:1651 memgroup_size(table, i) (= XP01 1104:172F)
std::uint32_t Xp00::memgroup_size(FarPtr table, std::uint16_t i)
{
    return d(table, (wstrlen(table) + i + 1) * 4);
}

// orig: XP00 1076:05FE cursor_style(n) – only in XP00: remembers n in DS:10C4 and, for 1…4,
// copies shape DS:00BE/00FE/013E/015E (jump table CS:0652) over the built-in cursor shape
// DS:01BE (XP01 03D4) with cursor_define_shape (1888:0AF0). Returns the previous style.
std::uint16_t Xp00::cursor_style(std::uint16_t n)
{
    const std::uint16_t prev = ds.u16(0x10C4);
    ds.set16(0x10C4, n);
    static constexpr std::uint16_t kShapes[4] = {0x00BE, 0x00FE, 0x013E, 0x015E};
    if (static_cast<std::uint16_t>(n - 1) <= 3)
        cursor_define_shape({kShapes[n - 1], ds.seg()}, {0x01BE, ds.seg()});
    return prev;
}

// orig: XP00 1076:088F pal_set(rgb, start, count) (= XP01 1104:08D1) – DAC and shadow palette
// DS:10D6 (XP01 19E8).
void Xp00::pal_set(FarPtr rgb, std::uint16_t start, std::uint16_t count)
{
    vga_set_palette(rgb, start, count);
    mem_copy(rgb, {static_cast<std::uint16_t>(0x10D6 + start * 3), ds.seg()}, static_cast<std::uint16_t>(count * 3));
}

// orig: XP00 1076:08CC pal_load(p) – {start, count (0 = 256), rgb[count]}; unlike XP01
// 1104:090E without the second copy of blocks in 0..7Fh.
void Xp00::pal_load(FarPtr p)
{
    const std::uint16_t start = b(p), count = b(p, 1);
    pal_set(p + 2, start, count ? count : 0x100);
}

// orig: XP00 1076:107E version_check (near, = XP01 1104:10F1) – command-line option DS:069F
// (XP01 0644): shows the XOR-chained file DS:07C6 (XP01 0B26) on handle 2 and ends with
// message DS:02AA (XP01 04C0).
void Xp00::version_check()
{
    if (cmdline_option({0x069F, ds.seg()}, 1).null())
        return;
    const FarPtr fi = kVersionFi;
    setd(fi, 0x55, 0);
    setptr(fi, 0x59, {});
    path_make({0x07C6, ds.seg()}, fi, 0x50);
    file_load(fi);
    std::uint8_t prev = 0, cl = 0;
    FarPtr p = ptr(fi, 0x59);
    for (std::uint32_t n = d(fi, 0x55); n--; p.off = static_cast<std::uint16_t>(p.off + 1)) {
        const std::uint8_t v = b(p);
        setb(p, 0, static_cast<std::uint8_t>(v ^ static_cast<std::uint8_t>(prev + cl)));
        ++cl;
        prev = v;
    }
    dos_write(2, ptr(fi, 0x59), w(fi, 0x55));
    fatal_exit(0x02AA);
}

// ---- sound wrappers around the driver stubs 1AB4 (= XP01 1104:069C…0837, flags −214h:
// DS:0098 music on, 009C digital on, 009E driver present, 00A0 mode, 00A2 remembered song) ----

// orig: XP00 1076:065A snd_play_music(song, mode) (= XP01 1104:069C)
void Xp00::snd_play_music(FarPtr song, std::int16_t mode)
{
    if (ds.u16(0x98) == 0 || song.null())
        return;
    ds.set16(0xA0, static_cast<std::uint16_t>(mode));
    ds.set_ptr(0xA2, mode == -1 ? song : FarPtr{});
    if (ds.u16(0x9E) == 0)
        return;
    if (mem_cmp_len(song, {0x2A2, ds.seg()}, 3) == 3) { // DS:02A2 "PLX"
        if (ds.u16(0x9C) != 0)
            snd_stub(0x0445, {0, 0, 0, 0});
        snd_stub(0x0235, {song.off, song.seg});
    } else {
        if (w(song, 0x34) == 0 && w(song, 0x36) == 0) {
            reloc_offsets_nz(song, song + 0x10, 9);
            setw(song, 0x36, 0xFFFF);
            setw(song, 0x34, 0xFFFF);
        }
        if (ds.u16(0x9C) != 0) {
            const FarPtr a = song + 0x14, b2 = song + 0x38;
            snd_stub(0x0445, {a.off, a.seg, b2.off, b2.seg});
        }
        snd_stub(0x0235, {w(song, 0x10), w(song, 0x12)});
    }
    snd_stub(0x024E, {static_cast<std::uint16_t>(mode)});
}

// orig: XP00 1076:0756 snd_fade_music(speed) (= XP01 1104:0798)
void Xp00::snd_fade_music(std::int16_t speed)
{
    if (ds.u16(0x9E) != 0 && ds.u16(0x98) != 0) {
        if (speed >= 0) {
            snd_stub(0x0244, {static_cast<std::uint16_t>(speed)});
        } else {
            snd_stub(0x0244, {static_cast<std::uint16_t>(-speed)});
            while (snd_stub(0x025D, {}) != 0 && static_cast<std::int16_t>(snd_stub(0x0249, {})) > 0)
                cpu_spin();
            snd_stop_music();
        }
    }
    ds.set_ptr(0xA2, {});
}

// orig: XP00 1076:07A7 snd_stop_music (= XP01 1104:07E9)
void Xp00::snd_stop_music()
{
    snd_stub(0x0253, {});
    snd_stub(0x0445, {0, 0, 0, 0});
    ds.set_ptr(0xA2, {});
}

// orig: XP00 1076:07C9 snd_play_sfx(sfx, a2, arg) (= XP01 1104:080B; a2 unused)
void Xp00::snd_play_sfx(FarPtr sfx, std::uint16_t /*a2*/, std::uint16_t arg)
{
    if (ds.u16(0x9E) != 0 && ds.u16(0x9C) != 0 && !sfx.null())
        snd_stub(0x0431, {sfx.off, sfx.seg, arg});
}

// orig: XP00 1076:07F5 snd_stop_sfx (= XP01 1104:0837)
void Xp00::snd_stop_sfx()
{
    if (ds.u16(0x9E) != 0 && ds.u16(0x9C) != 0)
        snd_stub(0x0436, {1});
}

// orig: XP00 1076:0002 sys_start – counterpart of XP01 1104:000A sys_init (docs/modules/xp00.md,
// "Systemstart"): the same steps without the palette ramps, XP00 addresses, DMA module with 3
// voices. Port deviations as in Xp01::sys_init (docs/modules/sysinit.md): no video BIOS, the
// detection module does not run (card from hw_card_detect), only DMA module 3 (SB 16 stereo).
void Xp00::sys_start()
{
    const std::uint8_t major = ds.u8(0x7D), minor = ds.u8(0x7E);
    if (major < 3 || (major == 3 && minor < 3))
        fatal_exit(0x02F8);
    {
        FarPtr p = str_rfind(ptr(ds.ptr(kArgv)), 0x5C); // argv[0]
        const FarPtr q = p;
        p.off = static_cast<std::uint16_t>(p.off + 1);
        if (b(q) != 0)
            setb(p, 0, 0);
    }
    heap.init(); // orig: 1D4F:0081 heap_init
    dos_handlers_install(0x400);
    version_check();
    if (hw_vga_present && !hw_vga_present()) // 19D4:023C
        fatal_exit(0x0328);
    ds.set16(0xA8, hw_set_mode13 ? hw_set_mode13() : 3); // 19D4:01E0
    // 11E8:02B7 video_disable (port: no effect, as in XP01)
    const FarPtr back = xalloc(0xFFDC);
    ds.set_ptr(0x1412, back);
    setw(back, 0, 0x140);
    setw(back, 2, 0xC8);
    setptr(back, 4, back + 8);

    const FarPtr fi = kVersionFi; // fileinfo bp-72h
    path_make({0x0761, ds.seg()}, fi, 0x50); // *PSMCFG4.DAT
    if (file_load_into(fi, {0x13EE, ds.seg()}, 0x24) != 0x24 ||
        mem_cmp_len({0x13EE, ds.seg()}, {0x028C, ds.seg()}, 0x16) != 0x16)
        fatal_exit(0x0371);
    path_make({0x076E, ds.seg()}, fi, 0x50); // RESOURCE\PSMDRV.DAT
    setd(fi, 0x55, 0xFFDC);
    setptr(fi, 0x59, back);
    file_load(fi);
    ptrlist_append(back, d(fi, 0x51));
    if (pit)
        pit->init(); // orig: 1B07:1883 timer_init
    FarPtr mod = res_load_from_group(back, 0);
    // 1AB4:0358 links the detection module (error DS:039A), 1AB4:0343 detects the card.
    // Port (as XP01): the card comes from the configuration (hw_card_detect).
    ds.set16(0x9A, (hw_card_detect ? hw_card_detect() : 0xFFFF) > 0xFF ? 0 : 1);
    // 1AB4:03A9 psm_dtc_shutdown
    mem_free(mod);
    const FarPtr stack = xalloc(0x7D0);
    timer_set_base_rate(0x0952);
    if (pit) // 1B07:11DA timer_set_cb_stack, 1B07:170F counter block DS:13D6
        pit->set_counters_bytes(&mem.b(FarPtr{0x13D6, ds.seg()}.linear()));
    (void)stack;
    if (static_cast<std::int16_t>(ds.u16(0x9A)) > 0) {
        ds.set16(0x9A, 0);
        if (ds.u16(0x1404) == 1) { // music: module 5 at the FM port DS:1406
            if (psm_mus_init(res_load_from_group(back, 5), ds.u16(0x1406)) == 0)
                fatal_exit(0x03C5);
            ds.set16(0x98, 1);
        }
        if (ds.u16(0x1408) == 1) { // digital: DMA module by card type DS:1410 (jump table 1076:05D0)
            std::uint16_t module = 0;
            switch (ds.u16(0x1410)) {
            case 0: case 5: module = 1; break;
            case 1: case 2: module = 4; break;
            case 3: module = 2; break;
            case 4: module = 3; break;
            default: fatal_exit(0x0371);
            }
            // DEVIATION (as XP01): only module 3 is ported and needs the emulated card.
            if (module == 3 && pchw) {
                if (psm_dma_init(res_load_from_group(back, module), ds.u16(0x140A), 7, 1, 3) == 0)
                    fatal_exit(0x0443);
                if (ds.u16(0x1410) == 0)
                    snd_stub(0x0454, {0x46});
                snd_stub(0x044A, {0x50});
                ds.set16(0x9C, 1);
            }
        }
    }
    // CMBMOU.DAT: palette, cursor images, font
    setd(fi, 0x55, 0);
    setptr(fi, 0x59, {});
    path_make({0x0782, ds.seg()}, fi, 0x50);
    file_load(fi);
    const FarPtr cmb = ptr(fi, 0x59);
    reloc_offset_list(cmb);
    const FarPtr font = ptr(cmb, 0x3C);
    ds.set_ptr(0x10CA, ptr(cmb, 0));
    ds.set_ptr(0x10C0, cmb + 4);
    ds.set_ptr(0x10C6, ds.ptr(0x10CA) + 2);
    ds.set_ptr(0x10D2, sprite_target_state()); // 14EB:0E1C
    ds.set_ptr(0x10CE, font_state());          // 14EB:108A
    const FarPtr st = ds.ptr(0x10D2);
    for (const auto& [o, v] : {std::pair{0, 0}, {2, 0}, {4, 0x140}, {6, 0xC8}, {8, 0x140}, {0x0A, 0xC8}, {0x0E, 0xA000}, {0x0C, 0}})
        setw(st, o, static_cast<std::uint16_t>(v));
    const FarPtr fs = ds.ptr(0x10CE);
    setw(fs, 0, w(font, 6));
    setw(fs, 2, w(font, 8));
    setb(fs, 5, 0xFF);
    setb(fs, 4, 0x7E);
    setptr(fs, 6, font);
    pal_load(ds.ptr(0x10CA));
    // largest cursor image (w·h, low word sign-extended; dx signed, ax unsigned compare)
    std::int32_t best = 0;
    const FarPtr tab = ds.ptr(0x10C0);
    for (std::uint16_t cx = 0; cx < 0x0E; ++cx) {
        const FarPtr img = ptr(tab, cx * 4);
        const auto prod = static_cast<std::int16_t>(static_cast<std::int16_t>(w(img, 0)) * static_cast<std::int16_t>(w(img, 2)));
        if (static_cast<std::int32_t>(prod) > best)
            best = prod;
    }
    ds.set16(0x10BE, static_cast<std::uint16_t>(best + 8));
    const auto twice = static_cast<std::int16_t>(ds.u16(0x10BE) << 1);
    const FarPtr cbuf = xalloc(static_cast<std::uint32_t>(static_cast<std::int32_t>(twice)));
    mem_set(cbuf, 0, static_cast<std::uint16_t>(ds.u16(0x10BE) << 1));
    ds.set_ptr(0x0244, cbuf);
    ds.set_ptr(0x0248, {static_cast<std::uint16_t>(cbuf.off + ds.u16(0x10BE)), cbuf.seg});
    ds.set16(0x10BE, static_cast<std::uint16_t>(ds.u16(0x10BE) - 8));
    // cursor shape table (entries 20h bytes from DS:00BE = XP01 02D4 − 216h)
    const FarPtr list = ds.ptr(0x10C0);
    auto hot = [&](std::uint16_t dst, std::uint16_t img) {
        const FarPtr p = ptr(list, img * 4);
        ds.set16(dst, static_cast<std::uint16_t>(-(static_cast<std::int16_t>(w(p, 0)) >> 1)));
        ds.set16(static_cast<std::uint16_t>(dst + 2), static_cast<std::uint16_t>(-(static_cast<std::int16_t>(w(p, 2)) >> 1)));
    };
    ds.set_ptr(0x00BE, list);
    ds.set16(0x00C2, 0);
    ds.set16(0x00C4, 0);
    ds.set_ptr(0x00DE, list);
    hot(0x00E2, 1);
    ds.set_ptr(0x00FE, list);
    ds.set16(0x0102, 0xFFFB);
    ds.set16(0x0104, 0xFFFF);
    ds.set_ptr(0x011E, list);
    ds.set16(0x0122, 0xFFFA);
    ds.set16(0x0124, 0xFFFA);
    ds.set_ptr(0x013E, list);
    hot(0x0142, 5);
    ds.set_ptr(0x015E, list);
    hot(0x0162, 6);
    ds.set_ptr(0x01FE, list);
    hot(0x0202, 2);
    mem_copy({0x00BE, ds.seg()}, {0x01BE, ds.seg()}, 0x20);
    ds.set_ptr(0x023E, {0x00DE, ds.seg()});
    ds.set_ptr(0x01B6, ptr(list, 0));
    if (pit) // orig: 1B07:1402 timer_slot_set(DS:019C, 1888:0C20 input_timer_slot, DS:019E)
        pit->slot_set(ds.u16(0x019C), [this](int pending, int) { input_timer_slot(static_cast<std::uint16_t>(pending)); },
                      ds.u16(0x019E));
    input_init();
    cursor_hide();
    input_get_event();
    // 11E8:02A7 video_enable
    ds.set16(0x10C4, 1);
    kbd_set_keymap({0x00B2, ds.seg()});
}

// orig: XP00 105C:00E4 xp00_load_cfg (near) – *SAVEGAME.CFG (DS:07B8): if present and at least
// 14h bytes long, the mouse speed word +12h selects the divisors DS:0264/0266 (x/y, = XP01
// 047A/047C) through the jump table 105C:0198: 0 → 10/10, 1 → 20/20, 2 → 40/40, 3 → 20/40,
// 4 → 40/20, otherwise 20/20. No check of id and checksum (unlike XP01 1EE6). Buffer freed.
void Xp00::load_cfg()
{
    const FarPtr fi = kVersionFi; // fileinfo bp-5Eh (scratch, as version_check)
    setd(fi, 0x55, 0);
    setptr(fi, 0x59, {});
    path_make({0x07B8, ds.seg()}, fi, 0x50);
    if (file_exists(fi) == 0)
        return;
    file_load(fi);
    const auto len = static_cast<std::int32_t>(d(fi, 0x51));
    if (len >= 0x14) {
        std::uint16_t x = 0x14, y = 0x14;
        switch (w(ptr(fi, 0x59), 0x12)) {
        case 0: x = 0x0A; y = 0x0A; break;
        case 2: x = 0x28; y = 0x28; break;
        case 3: x = 0x14; y = 0x28; break;
        case 4: x = 0x28; y = 0x14; break;
        default: break; // 1 and > 4
        }
        ds.set16(0x0266, y);
        ds.set16(0x0264, x);
    }
    mem_free(ptr(fi, 0x59));
}

// ---- FGROUP (docs/formats/fgroup.md), XP00 versions of XP01 1104:11A9/1556 ----

// orig: XP00 1076:1136 fgroup_open(name, fg) – as XP01 1104:11A9, but entries are examined only
// with size > 8 (XP01: ≥ 8) and there is no "NULL" entry check (no NULLPTR string in XP00):
// non-RIB entries keep their unpacked[] word as it was in the block (as XP01).
FarPtr Xp00::fgroup_open(FarPtr name, FarPtr fg)
{
    const FarPtr path = kFgPath;
    path_make(name, path, 0x4F);
    setb(path, 0x50, 0);
    auto size = static_cast<std::int32_t>(dos_file_size(path));
    if (size <= 12)
        fatal_exit(0x0664, path);
    std::int16_t h = dos_open(path, 0);
    if (h < 0)
        fatal_exit(0x049A, path);
    std::uint32_t n = size > 0x1400 ? 0x1400 : static_cast<std::uint32_t>(size);
    FarPtr tmp = xalloc(n);
    if (!file_read_huge(static_cast<std::uint16_t>(h), tmp, n))
        fatal_exit(0x04F2, path);
    if (mem_cmp_len({0x02A6, ds.seg()}, tmp, 4) == 4) // "RIB\0": the whole file is packed
        fatal_exit(0x063D, path);
    const std::uint32_t words = n >> 2;
    std::uint16_t si = 0;
    while (si < words && d(ptr_add(tmp, 4u * si)) != 0)
        ++si;
    if (si == 0 || si == words)
        fatal_exit(0x0664, path);
    mem_free(tmp);
    file_seek_or_die(path, static_cast<std::uint16_t>(h), 0);
    const std::uint32_t hdr = (static_cast<std::uint32_t>(si) << 3) + 4;
    if (fg.null())
        fg = xalloc(hdr + 4u * si + 0x60);
    setw(fg, 0, static_cast<std::uint16_t>(h));
    setw(fg, 2, si);
    const FarPtr tables = fg + 0x60;
    setptr(fg, 0x54, tables);
    setptr(fg, 0x58, tables);
    setptr(fg, 0x5C, tables);
    str_copy(path, fg + 4);
    setw(fg, 0x58, static_cast<std::uint16_t>(w(fg, 0x58) + (si + 1) * 4));
    setw(fg, 0x5C, static_cast<std::uint16_t>(w(fg, 0x5C) + (si * 2 + 1) * 4));
    if (!file_read_huge(static_cast<std::uint16_t>(h), tables, hdr))
        fatal_exit(0x04F2, path);
    for (std::uint16_t i = 0; i < si; ++i) {
        FarPtr off_e = ptr(fg, 0x54) + 4 * i, size_e = ptr(fg, 0x58) + 4 * i, unp_e = ptr(fg, 0x5C) + 4 * i;
        if (d(size_e) <= 8) {
            setd(unp_e, 0, 0);
            continue;
        }
        file_seek_or_die(fg + 4, static_cast<std::uint16_t>(h), d(off_e));
        if (dos_read(static_cast<std::uint16_t>(h), kFgHdr8, 8) != 8)
            fatal_exit(0x04F2, fg + 4);
        if (mem_cmp_len({0x02A6, ds.seg()}, kFgHdr8, 4) == 4) {
            setd(off_e, 0, d(off_e) + 8);
            setd(size_e, 0, d(size_e) - 8);
            setd(unp_e, 0, d(kFgHdr8, 4));
        }
    }
    return fg;
}

// orig: XP00 1076:1496 fgroup_load(fg, idx, buf, max) – as XP01 1104:1556 (also "n < idx"), but
// without the "offset 0 → NULL" check: an entry is always read.
FarPtr Xp00::fgroup_load(FarPtr fg, std::uint16_t idx, FarPtr buf, std::uint32_t max)
{
    if (w(fg, 2) < idx)
        fatal_exit(0x0683);
    if (static_cast<std::int16_t>(w(fg, 0)) < 0) {
        std::int16_t h = dos_open(fg + 4, 0);
        setw(fg, 0, static_cast<std::uint16_t>(h));
        if (h < 0)
            fatal_exit(0x049A, fg + 4);
    }
    const FarPtr off_e = ptr(fg, 0x54) + 4 * idx;
    file_seek_or_die(fg + 4, w(fg, 0), d(off_e));
    std::uint32_t size = d(ptr(fg, 0x58) + 4 * idx);
    std::uint32_t unp = d(ptr(fg, 0x5C) + 4 * idx);
    std::uint32_t need = unp ? unp : size;
    if (buf.null())
        buf = xalloc(need);
    else if (static_cast<std::int32_t>(need) > static_cast<std::int32_t>(max))
        fatal_exit(0x0471, fg + 4);
    if (!file_read_huge(w(fg, 0), buf, size))
        fatal_exit(0x04F2, fg + 4);
    if (unp)
        rib_unpack(buf, size, need);
    return buf;
}

// orig: XP00 105C:0008 xp00_main – system start, configuration, "/?" → help (fatal_exit
// DS:0EB3), with music (DS:0098 ≠ 0) "/JUKEBOX" (DS:096E) → third menu entry DS:09D4; DS:10BC =
// *SAVEGAME.SAV (DS:07AA) exists; P2L open; intro and menu: 1 (new game) deletes the saved game
// (1D03:0150, result ignored) and 2 (continue) give errorlevel 0, otherwise (end) with
// "/JUKEBOX" first the jukebox, errorlevel FFFFh; P2L closed. The original ends with
// fatal_exit(NULL): shutdown (sys_shutdown), then tc_exit(DS:00A6); the port returns DS:00A6.
std::uint16_t Xp00::xp00_main()
{
    bool jukebox_on = false; // si
    sys_start();
    load_cfg();
    if (!cmdline_option({0x0EB0, ds.seg()}, 1).null())
        fatal_exit(0x0EB3);
    if (ds.u16(0x0098) != 0) {
        jukebox_on = !cmdline_option({0x096E, ds.seg()}, 1).null();
        if (jukebox_on)
            ds.set32(0x09D0, (static_cast<std::uint32_t>(ds.seg()) << 16) | 0x09D4);
    }
    path_make({0x07AA, ds.seg()}, kMainPath, 0x50);
    ds.set8(0x10BC, static_cast<std::uint8_t>(file_exists(kMainPath)));
    p2l_open(static_cast<std::int16_t>(ds.u16(0x0098)), static_cast<std::int16_t>(ds.u16(0x009C)));
    const std::uint16_t res = intro_sequence();
    if (res == 1 || res == 2) {
        if (res == 1)
            files.remove(kMainPath);
        ds.set16(0x00A6, 0);
    } else {
        if (jukebox_on)
            jukebox_run();
        ds.set16(0x00A6, 0xFFFF);
    }
    p2l_close();
    sys_shutdown(ds.u16(0x019C)); // fatal_exit(NULL) 1076:080C up to tc_exit
    return ds.u16(0x00A6);
}

} // namespace bifi::engine
