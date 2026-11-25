// Bi-Fi 2 source port – XP01 module 1104 (C): files, FGROUP/memory groups, allocation with
// abort; plus 10D7:0073/00DD (huge file I/O) and 2E84:0000 (RIB unpacker).
// Stack locals of the original live in the port's scratch segment (core::kScratchSeg).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include <stdexcept>


namespace bifi::engine {

namespace {
constexpr std::uint16_t kRibMagic = 0x04BC;  // DS:04BC "RIB\0"
constexpr std::uint16_t kNullPtr = 0x04C2;   // DS:04C2 "NULLPTR"
const FarPtr kPathBuf{0x0200, core::kScratchSeg};  // fgroup_open: path (bp-66h, 51h bytes)
const FarPtr kHdr8{0x0260, core::kScratchSeg};     // fgroup_open: 8-byte entry header (bp-16h)

FarPtr advance(FarPtr p, std::uint32_t n) { return Program::ptr_add(p, n); }
} // namespace

// orig: XP01 10D7:0073 / XP00 11E8:006F file_read_huge(handle, buf, n) – chunks of at most 7E00h bytes, the
// pointer is normalised after each chunk; 1 = everything read, 0 = short read or error.
std::int16_t Program::file_read_huge(std::uint16_t handle, FarPtr buf, std::uint32_t n)
{
    if (n == 0)
        return 1; // UNVERIFIED: the original returns from CX of its caller here
    std::uint16_t last = 0;
    FarPtr p = buf;
    for (;;) {
        p = advance(p, last); // "add ax, si; adc dx, 0" normalisation
        std::uint16_t chunk = (n >> 16) == 0 && (n & 0xFFFF) < 0x7E00 ? static_cast<std::uint16_t>(n) : 0x7E00;
        auto r = static_cast<std::uint16_t>(dos_read(handle, p, chunk));
        if (r != chunk)
            return 0;
        n -= r;
        if (n == 0)
            return 1;
        last = r;
    }
}

// orig: XP01 10D7:00DD / XP00 11E8:00D9 file_write_huge – like file_read_huge with dos_write.
std::int16_t Program::file_write_huge(std::uint16_t handle, FarPtr buf, std::uint32_t n)
{
    if (n == 0)
        return 1; // UNVERIFIED (see file_read_huge)
    std::uint16_t last = 0;
    FarPtr p = buf;
    for (;;) {
        p = advance(p, last);
        std::uint16_t chunk = (n >> 16) == 0 && (n & 0xFFFF) < 0x7E00 ? static_cast<std::uint16_t>(n) : 0x7E00;
        auto r = static_cast<std::uint16_t>(dos_write(handle, p, chunk));
        if (r != chunk)
            return 0;
        n -= r;
        if (n == 0)
            return 1;
        last = r;
    }
}

// orig: XP01 2E84:0000 / XP00 1A97:0000 rib_unpack – RIB data at the start of `buf` (packed bytes) unpacked in place to
// `unpacked` bytes, backwards (docs/formats/rib.md). Works directly on the emulated memory
// like the original (no bounds checks; reading below the buffer reads whatever is there).
// Same algorithm as data::rib_unpack, which is verified bit-identical by emulation.
void Program::rib_unpack(FarPtr buf, std::uint32_t packed, std::uint32_t unpacked)
{
    if (packed == unpacked)
        return;
    const std::int64_t base = buf.linear();
    std::int64_t si = static_cast<std::int64_t>(packed) - 1;   // next byte to read
    std::int64_t di = static_cast<std::int64_t>(unpacked) - 1; // next byte to write
    auto at = [&](std::int64_t i) -> std::uint8_t& { return mem.b(static_cast<std::uint32_t>((base + i) & 0xFFFFF)); };
    auto rd = [&]() -> unsigned { return at(si--); };
    auto rd_word = [&]() -> unsigned {
        unsigned v = at(si - 1) | at(si) << 8;
        si -= 2;
        return v;
    };
    auto put = [&](std::uint8_t v) {
        if (di >= 0)
            at(di) = v;
        --di;
    };
    while (di >= 0 && si < di) {
        unsigned c = rd();
        unsigned hi = c >> 4;
        std::uint32_t count = 0, dist = 0;
        if (hi >= 6) {
            count = hi - 2;
            dist = ((c & 0x0F) << 8 | rd()) + 2;
        } else if (hi == 5) {
            unsigned lo = rd();
            count = rd() + 0x0E;
            dist = ((c & 0x0F) << 8 | lo) + 2;
        } else if (hi == 4) {
            if (c == 0x40) {
                count = rd_word();
                while (count-- && di >= 0)
                    put(static_cast<std::uint8_t>(rd()));
                continue;
            }
            if (c == 0x41) {
                dist = rd_word();
                count = rd_word();
            } else if (c == 0x42) {
                dist = rd_word();
                count = rd() + 0x11;
            } else {
                count = (c & 0x0F) + 1;
                dist = rd() << 8;
                dist |= rd();
            }
        } else {
            if (hi == 3)
                count = ((c & 0x0F) << 8 | rd()) + 0x11;
            else if (hi == 2)
                count = (c & 0x0F) + 1;
            if (hi >= 2) {
                while (count-- && di >= 0)
                    put(static_cast<std::uint8_t>(rd()));
                continue;
            }
            count = hi == 1 ? ((c & 0x0F) << 8 | rd()) + 0x14 : c + 4;
            auto v = static_cast<std::uint8_t>(rd());
            while (count-- && di >= 0)
                put(v);
            continue;
        }
        std::int64_t src = di + dist;
        while (count-- && di >= 0)
            put(at(src--));
    }
}

// orig: XP01 1104:09C0 unpack_in_memory(src, srclen, dst, dstmax) – RIB or raw; dst NULL ->
// xalloc(size + dstmax) (sic: dstmax is added to the size).
FarPtr Xp01::unpack_in_memory(FarPtr src, std::uint32_t srclen, FarPtr dst, std::uint32_t dstmax)
{
    auto lt = [](std::uint32_t a, std::uint32_t b) { return static_cast<std::int32_t>(a) < static_cast<std::int32_t>(b); };
    if (!lt(srclen, 8) && mem_cmp_len({kRibMagic, ds.seg()}, src, 4) == 4) {
        src = src + 4;
        srclen -= 8;
        std::uint32_t unpacked = d(src);
        src = src + 4;
        if (dst.null())
            dst = xalloc(unpacked + dstmax);
        else if (lt(dstmax, unpacked))
            fatal_exit(0x06EC);
        mem_copy_huge(src, dst, srclen);
        rib_unpack(dst, srclen, unpacked);
        return dst;
    }
    if (dst.null())
        dst = xalloc(srclen + dstmax);
    else if (lt(dstmax, srclen))
        fatal_exit(0x06EC);
    mem_copy_huge(src, dst, srclen);
    return dst;
}

// orig: XP01 1104:0CE7 path_make(name, dst, max) – names WITHOUT a leading '*' get the
// program directory (argv[0], truncated after the last '\' by sys_init) in front; with '*'
// the rest of the name is used as is.
void Xp01::path_make(FarPtr name, FarPtr dst, std::uint16_t max)
{
    std::uint16_t si = max;
    if (b(name) == '*') {
        name = name + 1;
    } else {
        FarPtr argv = ds.ptr(0x0061);
        str_copy_n(ptr(argv), dst, si);
        setb(dst, si, 0);
        std::uint16_t len = str_len(dst);
        dst = dst + len;
        si = static_cast<std::uint16_t>(si - len);
    }
    str_copy_n(name, dst, si);
    setb(dst, si, 0);
}

// orig: XP01 1104:0D58 file_load_into(name, buf, max) – whole file; returns its size.
std::uint32_t Xp01::file_load_into(FarPtr name, FarPtr buf, std::uint32_t max)
{
    auto size = static_cast<std::uint32_t>(dos_file_size(name));
    if (static_cast<std::int32_t>(size) < 0)
        fatal_exit(0x0916, name);
    if (static_cast<std::int32_t>(size) > static_cast<std::int32_t>(max))
        fatal_exit(0x080A, name);
    std::int16_t h = dos_open(name, 2);
    if (h < 0)
        fatal_exit(0x0833, name);
    if (!file_read_huge(static_cast<std::uint16_t>(h), buf, size))
        fatal_exit(0x088B, name);
    dos_close(static_cast<std::uint16_t>(h));
    return size;
}

// orig: XP01 1104:0E0D file_save(name, buf, n)
void Xp01::file_save(FarPtr name, FarPtr buf, std::uint32_t n)
{
    std::int16_t h = dos_create(name, 0x20);
    if (h < 0)
        fatal_exit(0x08B4, name);
    if (!file_write_huge(static_cast<std::uint16_t>(h), buf, n))
        fatal_exit(0x08DC, name);
    dos_close(static_cast<std::uint16_t>(h));
}

// orig: XP01 1104:0F42 xalloc – mem_alloc_huge_fill or abort "not enough memory" (DS:06EC).
FarPtr Xp01::xalloc(std::uint32_t size)
{
    FarPtr p = mem_alloc_huge_fill(size);
    if (p.null())
        fatal_exit(0x06EC);
    return p;
}

// orig: XP01 1104:106B file_seek_or_die (near)
void Xp01::file_seek_or_die(FarPtr name, std::uint16_t handle, std::uint32_t pos)
{
    if (static_cast<std::uint32_t>(dos_seek(handle, static_cast<std::int32_t>(pos))) != pos)
        fatal_exit(0x093D, name);
}

// orig: XP01 1104:11A9 fgroup_open(name, fg) – docs/formats/fgroup.md. fg NULL -> allocated.
// Runtime structure: +00 handle, +02 n, +04 path (80), +54/+58/+5C far offset[]/size[]/
// unpacked[], tables from +60.
FarPtr Xp01::fgroup_open(FarPtr name, FarPtr fg)
{
    const FarPtr path = kPathBuf;
    path_make(name, path, 0x4F);
    setb(path, 0x50, 0);
    auto size = static_cast<std::int32_t>(dos_file_size(path));
    if (size <= 12)
        fatal_exit(0x09FD, path);
    std::int16_t h = dos_open(path, 0);
    if (h < 0)
        fatal_exit(0x0833, path);
    std::uint32_t n = size > 0x1400 ? 0x1400 : static_cast<std::uint32_t>(size);
    FarPtr tmp = xalloc(n);
    if (!file_read_huge(static_cast<std::uint16_t>(h), tmp, n))
        fatal_exit(0x088B, path);
    if (mem_cmp_len({kRibMagic, ds.seg()}, tmp, 4) == 4)
        fatal_exit(0x09D6, path);
    const std::uint32_t words = n >> 2;
    std::uint16_t si = 0;
    while (si < words && d(advance(tmp, 4u * si)) != 0)
        ++si;
    if (si == 0 || si == words)
        fatal_exit(0x09FD, path);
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
        fatal_exit(0x088B, path);
    for (std::uint16_t i = 0; i < si; ++i) {
        FarPtr off_e = ptr(fg, 0x54) + 4 * i, size_e = ptr(fg, 0x58) + 4 * i, unp_e = ptr(fg, 0x5C) + 4 * i;
        if (d(size_e) >= 8) {
            file_seek_or_die(fg + 4, static_cast<std::uint16_t>(h), d(off_e));
            if (dos_read(static_cast<std::uint16_t>(h), kHdr8, 8) != 8)
                fatal_exit(0x088B, fg + 4);
            if (mem_cmp_len({kNullPtr, ds.seg()}, kHdr8, 4) == 4) {
                setd(off_e, 0, 0);
                setd(size_e, 0, 0);
            } else {
                if (mem_cmp_len({kRibMagic, ds.seg()}, kHdr8, 4) == 4) {
                    setd(off_e, 0, d(off_e) + 8);
                    setd(size_e, 0, d(size_e) - 8);
                    setd(unp_e, 0, d(kHdr8, 4));
                }
                continue;
            }
        }
        setd(unp_e, 0, 0);
    }
    return fg;
}

// orig: XP01 1104:1556 fgroup_load(fg, idx, buf, max) – loads and unpacks entry idx; NULL for
// null entries. Original check "n < idx" lets idx == n through (off by one, kept).
FarPtr Xp01::fgroup_load(FarPtr fg, std::uint16_t idx, FarPtr buf, std::uint32_t max)
{
    if (w(fg, 2) < idx)
        fatal_exit(0x0A1C);
    if (static_cast<std::int16_t>(w(fg, 0)) < 0) {
        std::int16_t h = dos_open(fg + 4, 0);
        setw(fg, 0, static_cast<std::uint16_t>(h));
        if (h < 0)
            fatal_exit(0x0833, fg + 4);
    }
    const FarPtr off_e = ptr(fg, 0x54) + 4 * idx;
    if (d(off_e) == 0)
        return {};
    file_seek_or_die(fg + 4, w(fg, 0), d(off_e));
    std::uint32_t size = d(ptr(fg, 0x58) + 4 * idx);
    std::uint32_t unp = d(ptr(fg, 0x5C) + 4 * idx);
    std::uint32_t need = unp ? unp : size;
    if (buf.null())
        buf = xalloc(need);
    else if (static_cast<std::int32_t>(need) > static_cast<std::int32_t>(max))
        fatal_exit(0x080A, fg + 4);
    if (!file_read_huge(w(fg, 0), buf, size))
        fatal_exit(0x088B, fg + 4);
    if (unp)
        rib_unpack(buf, size, need);
    return buf;
}

// orig: XP01 1104:16FC / XP00 1076:161E fgroup_close_file
void Program::fgroup_close_file(FarPtr fg)
{
    if (static_cast<std::int16_t>(w(fg, 0)) >= 0) {
        dos_close(w(fg, 0));
        setw(fg, 0, 0xFFFF);
    }
}

// orig: XP01 1104:172F memgroup_size(table, i) – size[i] of a memory group.
std::uint32_t Xp01::memgroup_size(FarPtr table, std::uint16_t i)
{
    return d(table, (wstrlen(table) + i + 1) * 4);
}

// orig: XP01 1104:175E memgroup_get(table, i, buf, max)
FarPtr Xp01::memgroup_get(FarPtr table, std::uint16_t i, FarPtr buf, std::uint32_t max)
{
    return unpack_in_memory(ptr(table, 4 * i), memgroup_size(table, i), buf, max);
}

// orig: XP01 1104:17A5 memgroup_reloc – offsets -> pointers, "NULLPTR" entries -> NULL.
std::uint16_t Xp01::memgroup_reloc(FarPtr table)
{
    std::uint16_t n = reloc_offset_list(table);
    for (std::uint16_t k = 0; k < n; ++k)
        if (mem_cmp_len(ptr(table, 4 * k), {kNullPtr, ds.seg()}, 7) == 7)
            setptr(table, 4 * k, {});
    return n;
}

// orig: XP01 1104:084E fatal_exit. The port stops with an exception; the text is the format
// string with a single %s argument substituted (the original formats with printf).
void Xp01::fatal_exit(std::uint16_t fmt_off, FarPtr arg)
{
    fatal_exit_far({fmt_off, ds.seg()}, arg);
}

void Xp01::fatal_exit_far(FarPtr fmt_ptr, FarPtr arg)
{
    auto read = [&](FarPtr p) {
        std::string s;
        for (std::uint16_t i = 0; i < 200 && b(p, i); ++i)
            s.push_back(static_cast<char>(b(p, i)));
        return s;
    };
    std::string fmt = fmt_ptr.null() ? std::string() : read(fmt_ptr);
    if (auto pos = fmt.find("%s"); pos != std::string::npos && !arg.null())
        fmt.replace(pos, 2, read(arg));
    throw FatalExit(fmt);
}

} // namespace bifi::engine

namespace bifi::engine {

namespace {
const FarPtr kFileHdr8{0x0270, core::kScratchSeg}; // file_load: 8-byte header (bp-0Ch)
const FarPtr kResName{0x0280, core::kScratchSeg};  // res_load_named: name buffer (bp-50h)
} // namespace

// orig: XP01 1104:0AE4 file_load(fileinfo) – {+00 name[81], +51 size, +55 max, +59 buffer};
// RIB files are unpacked (size = unpacked size); buffer NULL -> allocated with the size.
void Xp01::file_load(FarPtr fi)
{
    auto size = static_cast<std::uint32_t>(dos_file_size(fi));
    if (static_cast<std::int32_t>(size) < 0)
        fatal_exit(0x0916, fi);
    std::int16_t h = dos_open(fi, 0);
    if (h < 0)
        fatal_exit(0x0833, fi);
    bool packed = false;
    setd(fi, 0x51, size);
    if (static_cast<std::int32_t>(size) > 8) {
        if (dos_read(static_cast<std::uint16_t>(h), kFileHdr8, 8) != 8)
            fatal_exit(0x088B, fi);
        if (mem_cmp_len({0x04BC, ds.seg()}, kFileHdr8, 4) == 4) {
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
        fatal_exit(0x080A, fi);
    if (!file_read_huge(static_cast<std::uint16_t>(h), ptr(fi, 0x59), size))
        fatal_exit(0x088B, fi);
    dos_close(static_cast<std::uint16_t>(h));
    if (packed)
        rib_unpack(ptr(fi, 0x59), size, d(fi, 0x51));
}

// orig: XP01 1104:0C81 fileinfo_alloc(p, size) – p+0 = size, p+4 = xalloc(size).
void Xp01::fileinfo_alloc(FarPtr p, std::uint32_t size)
{
    setd(p, 0, size);
    setptr(p, 4, xalloc(size));
}

// orig: XP01 1104:0CAB fileinfo_free(p)
void Xp01::fileinfo_free(FarPtr p)
{
    if (ptr(p, 4).null())
        return;
    mem_free(ptr(p, 4));
    setptr(p, 4, {});
    setd(p, 0, 0);
}

// orig: XP01 1104:1045 / XP00 1076:0FD2 file_exists(name)
std::int16_t Program::file_exists(FarPtr name)
{
    return static_cast<std::int32_t>(dos_file_size(name)) >= 0 ? 1 : 0;
}

// orig: XP01 206F:0004 res_load_named (near) – path = prefix + name (+ program directory),
// loaded into fileinfo with a new buffer.
void Xp01::res_load_named(FarPtr fi, FarPtr prefix, FarPtr name)
{
    str_copy(prefix, kResName);
    str_cat(kResName, name);
    setd(fi, 0x55, 0);
    setd(fi, 0x59, 0);
    path_make(kResName, fi, 0x50);
    file_load(fi);
}

// orig: XP01 206F:0092 res_load(fileinfo, name) – prefix DS:182B; returns the buffer.
FarPtr Xp01::res_load(FarPtr fi, FarPtr name)
{
    res_load_named(fi, {0x182B, ds.seg()}, name);
    return ptr(fi, 0x59);
}

// orig: XP01 206F:006C res_load_tmp(fileinfo, name) – prefix DS:181E ("RESOURCE.TMP\").
FarPtr Xp01::res_load_tmp(FarPtr fi, FarPtr name)
{
    res_load_named(fi, {0x181E, ds.seg()}, name);
    return ptr(fi, 0x59);
}

} // namespace bifi::engine

namespace bifi::engine {

// orig: XP01 1104:0E6C / XP00 1076:0DF9 cmdline_option(name, mode) – searches
// argv[1..argc-1] (DS:005F argc, DS:0061 far argv; XP00 006B/006D); each argument is copied to
// a buffer (bp-8Ah), upper-cased if mode & 1. mode & 2: prefix match, returns argv[i] +
// strlen(name); otherwise exact match (str_cmp), returns argv[i]. NULL if not found.
FarPtr Program::cmdline_option(FarPtr name, std::uint16_t mode)
{
    const FarPtr buf{0x0400, core::kScratchSeg};
    auto n = static_cast<std::int16_t>(ds.u16(lay_.argc));
    FarPtr p = ds.ptr(static_cast<std::uint16_t>(lay_.argc + 2));
    while (--n > 0) {
        p = p + 4;
        str_copy(ptr(p, 0), buf);
        if (mode & 1)
            str_upper(buf);
        if (mode & 2) {
            auto len = static_cast<std::int16_t>(str_len(name));
            if (static_cast<std::int16_t>(str_len(buf)) < len)
                continue;
            if (mem_cmp_len(name, buf, len) != len)
                continue;
            return ptr(p, 0) + len;
        }
        if (str_cmp(name, buf) == 0)
            return ptr(p, 0);
    }
    return {};
}

// orig: XP01 1104:08D1 pal_set(rgb, start, count) – DAC and shadow palette DS:19E8.
void Xp01::pal_set(FarPtr rgb, std::uint16_t start, std::uint16_t count)
{
    vga_set_palette(rgb, start, count);
    mem_copy(rgb, {static_cast<std::uint16_t>(0x19E8 + start * 3), ds.seg()}, static_cast<std::uint16_t>(count * 3));
}

// orig: XP01 1104:090E pal_load(p) – {start, count (0 = 256), rgb[count]}; a block that lies
// completely in 0..0x7F is also written through ramp 0 to start + 0x80 (local bp-180h).
void Xp01::pal_load(FarPtr p)
{
    const FarPtr dim{0x0700, core::kScratchSeg};
    std::uint16_t start = b(p), count = b(p, 1);
    p.off += 2;
    if (count == 0)
        count = 0x100;
    pal_set(p, start, count);
    if (static_cast<std::int16_t>(start + count) <= 0x80) {
        pal_ramp_apply(p, dim, count);
        pal_set(dim, static_cast<std::uint16_t>(start + 0x80), count);
    }
}

// orig: XP01 1104:069C snd_play_music(song, mode) – only with music on (DS:02AC) and a driver
// (DS:02B2). mode −1 remembers the song (DS:02B6). "PLX" data go straight to the player;
// a song structure is relocated once (+34 = FFFFh as marker) and its PLX data (+10) played,
// with the sample sets +14/+38 if digital sound is on (DS:02B0). Stub offsets: docs/modules/sound.md.
void Xp01::snd_play_music(FarPtr song, std::int16_t mode)
{
    if (ds.u16(0x2AC) == 0 || song.null())
        return;
    ds.set16(0x2B4, static_cast<std::uint16_t>(mode));
    ds.set_ptr(0x2B6, mode == -1 ? song : FarPtr{});
    if (ds.u16(0x2B2) == 0)
        return;
    if (mem_cmp_len(song, {0x4B8, ds.seg()}, 3) == 3) {
        if (ds.u16(0x2B0) != 0)
            snd_stub(0x0445, {0, 0, 0, 0});
        snd_stub(0x0235, {song.off, song.seg});
    } else {
        if (w(song, 0x34) == 0 && w(song, 0x36) == 0) {
            reloc_offsets_nz(song, song + 0x10, 9);
            setw(song, 0x36, 0xFFFF);
            setw(song, 0x34, 0xFFFF);
        }
        if (ds.u16(0x2B0) != 0) {
            const FarPtr a = song + 0x14, b2 = song + 0x38;
            snd_stub(0x0445, {a.off, a.seg, b2.off, b2.seg});
        }
        snd_stub(0x0235, {w(song, 0x10), w(song, 0x12)});
    }
    snd_stub(0x024E, {static_cast<std::uint16_t>(mode)});
}

// orig: XP01 1104:0798 snd_fade_music(speed) – speed < 0: fade with −speed and wait until it
// is silent, then stop. Forgets the remembered song.
void Xp01::snd_fade_music(std::int16_t speed)
{
    if (ds.u16(0x2B2) != 0 && ds.u16(0x2AC) != 0) {
        if (speed >= 0) {
            snd_stub(0x0244, {static_cast<std::uint16_t>(speed)});
        } else {
            snd_stub(0x0244, {static_cast<std::uint16_t>(-speed)});
            // busy wait on the driver (the fade runs in the timer interrupt)
            while (snd_stub(0x025D, {}) != 0 && static_cast<std::int16_t>(snd_stub(0x0249, {})) > 0)
                cpu_spin();
            snd_stop_music();
        }
    }
    ds.set_ptr(0x2B6, {});
}

// orig: XP01 1104:07E9 snd_stop_music – also without a driver (the stubs then return 0).
void Xp01::snd_stop_music()
{
    snd_stub(0x0253, {});
    snd_stub(0x0445, {0, 0, 0, 0});
    ds.set_ptr(0x2B6, {});
}

// orig: XP01 1104:080B snd_play_sfx(sfx, a2, arg) – only the 4th argument word ([bp+0Ch])
// reaches the driver; the 3rd is ignored.
void Xp01::snd_play_sfx(FarPtr sfx, std::uint16_t /*a2*/, std::uint16_t arg)
{
    if (ds.u16(0x2B2) != 0 && ds.u16(0x2B0) != 0 && !sfx.null())
        snd_stub(0x0431, {sfx.off, sfx.seg, arg});
}

// orig: XP01 1104:0837 snd_stop_sfx
void Xp01::snd_stop_sfx()
{
    if (ds.u16(0x2B2) != 0 && ds.u16(0x2B0) != 0)
        snd_stub(0x0436, {1});
}

// ---- 1104:000A sys_init (docs/modules/sysinit.md) ----

namespace {
const FarPtr kSysFi{0x0E00, core::kScratchSeg}; // sys_init: fileinfo bp-72h (path 50h, +51…+5C)
} // namespace

// orig: XP01 1104:097A / XP00 1076:0907 ptrlist_append(list, value) – stores `value` in the first null entry
// of the far-pointer list (4-byte entries); returns its index.
std::uint16_t Program::ptrlist_append(FarPtr list, std::uint32_t value)
{
    std::uint16_t cx = 0;
    FarPtr p = list;
    while (d(p) != 0) {
        p.off = static_cast<std::uint16_t>(p.off + 4);
        ++cx;
    }
    setd(p, 0, value);
    return cx;
}

// orig: XP01 1104:109C res_load_from_group(group, i) (near) – entry i of a group whose head
// is a table of 32-bit offsets (entry i+1 ends it), unpacked into a new block.
FarPtr Xp01::res_load_from_group(FarPtr group, std::uint16_t i)
{
    const std::uint32_t lo = d(group, i * 4);
    const std::uint32_t hi = d(group, (i + 1) * 4);
    return unpack_in_memory(ptr_add(group, lo), hi - lo, {}, 0);
}

// orig: XP01 1104:10F1 version_check (near) – command-line option DS:0644: shows the
// (XOR-chained) file DS:0B26 on handle 2 and ends with message DS:04C0.
void Xp01::version_check()
{
    if (cmdline_option({0x0644, ds.seg()}, 1).null())
        return;
    const FarPtr fi = kSysFi;
    setd(fi, 0x55, 0);
    setptr(fi, 0x59, {});
    path_make({0x0B26, ds.seg()}, fi, 0x50);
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
    fatal_exit(0x04C0);
}

// orig: XP01 2FB8:0270 / XP00 1CB1:026E – install the DOS handlers. Port: only the memory part
// (DOS block with a table of 20h-byte entries, atexit 2FB8:0362 / 1CB1:0360); saving/setting
// INT 1Bh/23h/24h and Ctrl-Break off (INT 21h 35h/25h/3301h) have no counterpart
// (docs/modules/heap.md). XP00: same code, all CS variables 2 bytes lower (ProgramLayout).
std::uint16_t Program::dos_handlers_install(std::uint16_t table_size)
{
    const std::uint16_t cs = core::ghidra_seg(lay_.doshlp);
    const auto v = [&](std::uint16_t off) { return static_cast<std::uint16_t>(off + lay_.doshlp_shift); };
    std::uint16_t flags = mem.u16(cs, v(0x114));
    if (flags & 2) { // returns AX = the cleared flags
        flags = static_cast<std::uint16_t>(flags & ~2u);
        mem.set16(cs, v(0x114), flags);
        return flags;
    }
    if (flags & 1) // returns AX = flags
        return flags;
    mem.set16(cs, v(0x11C), core::ghidra_seg(lay_.startup_ss)); // SS of the Turbo C start-up
    mem.set16(cs, v(0x11E), ds.seg());
    std::uint16_t bx = table_size;
    if (bx >= 0x20) {
        bx = static_cast<std::uint16_t>(bx & ~0x1Fu);
        std::uint16_t seg = 0, blocks = static_cast<std::uint16_t>(bx >> 4);
        if (heap.dos().alloc(seg, blocks) == 0) {
            mem.set16(cs, v(0xE8), seg);
            mem.set16(cs, v(0xE6), 0);
            mem.set16(cs, v(0xEA), 0);
            mem.set16(cs, v(0xEC), seg);
            mem.set16(cs, v(0x11A), bx);
            std::uint16_t di = 0;
            do {
                mem.set16(seg, di, 0x10);
                mem.set16(seg, static_cast<std::uint16_t>(di + 4), seg);
                di = static_cast<std::uint16_t>(di + 0x20);
                mem.set16(seg, static_cast<std::uint16_t>(di - 0x1E), di);
            } while (di < bx);
            mem.set16(seg, static_cast<std::uint16_t>(di - 0x1E), 0);
            mem.set16(seg, static_cast<std::uint16_t>(di - 0x1C), 0);
        }
    }
    // 2FB8:1558 / 1CB1:123D = tc_atexit(2FB8:0362 / 1CB1:0360): table DGROUP:2FA8 / 1470,
    // count DS:18BC / 105A (at most 20h)
    const std::uint16_t n = ds.u16(lay_.atexit_cnt);
    if (n != 0x20) {
        ds.set_ptr(static_cast<std::uint16_t>(lay_.atexit_tab + n * 4), {v(0x0362), cs});
        ds.set16(lay_.atexit_cnt, static_cast<std::uint16_t>(n + 1));
    }
    mem.set16(cs, v(0x114), 1);
    return 0;
}

// orig: XP01 1104:000A sys_init – DOS ≥ 3.30, program directory from argv[0], heap, VGA
// mode 13h, palette ramps, back buffer DS:1D24, PSMCFG4.DAT → DS:1D00, PSMDRV.DAT (sound
// drivers), timer (500 Hz, counters DS:1CE8, input slot 0), CMBMOU.DAT (palette, cursors,
// font), cursor table, input, keyboard map.
// Platform parts (docs/modules/sysinit.md): video BIOS calls and the interrupt part of
// 2FB8:0270 have no counterpart; the PSM drivers are not executed – until the audio module
// exists the port behaves like the original without a detected sound card (DS:02AE = 0, so
// no music/digital modules: DS:02AC = DS:02B0 = 0). Their memory blocks are still loaded and
// freed like in the original, so the heap layout stays the same.
void Xp01::sys_init()
{
    const std::uint8_t major = ds.u8(0x71), minor = ds.u8(0x72);
    if (major < 3 || (major == 3 && minor < 3))
        fatal_exit(0x0691);
    {
        FarPtr p = str_rfind(ptr(ds.ptr(0x61)), 0x5C); // argv[0]
        const FarPtr q = p;
        p.off = static_cast<std::uint16_t>(p.off + 1);
        if (b(q) != 0)
            setb(p, 0, 0);
    }
    heap.init(); // orig: 307D:0081 heap_init
    dos_handlers_install(0x400);
    version_check();
    if (hw_vga_present && !hw_vga_present())
        fatal_exit(0x06C1);
    ds.set16(0x2BE, hw_set_mode13 ? hw_set_mode13() : 3);
    // 10D7:02BB video_disable: screen off during the start (port: no effect, UNVERIFIED visible)
    pal_ramp_build(0, 0, ds.u16(0x2BA));
    pal_ramp_build(1, 0, 8);
    pal_ramp_build(2, 1, 0x19);
    pal_ramp_build(3, 3, 0x1E);
    const FarPtr back = xalloc(0xFFDC);
    ds.set_ptr(0x1D24, back);
    setw(back, 0, 0x140);
    setw(back, 2, 0xC8);
    setptr(back, 4, back + 8);

    const FarPtr fi = kSysFi;
    path_make({0x0AF1, ds.seg()}, fi, 0x50);
    if (file_load_into(fi, {0x1D00, ds.seg()}, 0x24) != 0x24 ||
        mem_cmp_len({0x1D00, ds.seg()}, {0x04A2, ds.seg()}, 0x16) != 0x16)
        fatal_exit(0x070A);
    path_make({0x0AFE, ds.seg()}, fi, 0x50);
    setd(fi, 0x55, 0xFFDC);
    setptr(fi, 0x59, back);
    file_load(fi);
    ptrlist_append(back, d(fi, 0x51));
    if (pit)
        pit->set_counters_bytes(nullptr); // orig: 29C8:1883 timer_init (INT 8 hooked)
    FarPtr mod = res_load_from_group(back, 0);
    // 2975:0358 links the detection module (DTC), 2975:0343 detects the card: > FFh = none.
    // Port: the card is chosen by the configuration (hw_card_detect), the DTC module does not run.
    ds.set16(0x2AE, (hw_card_detect ? hw_card_detect() : 0xFFFF) > 0xFF ? 0 : 1);
    // 2975:03A9 psm_dtc_shutdown
    mem_free(mod);
    const FarPtr stack = xalloc(0x7D0);
    timer_set_base_rate(0x0952);
    if (pit) {
        // 29C8:11DA timer_set_cb_stack(stack + 7D0h): callbacks run on the logic thread
        pit->set_counters_bytes(&mem.b(FarPtr{0x1CE8, ds.seg()}.linear()));
    }
    (void)stack;
    if (static_cast<std::int16_t>(ds.u16(0x2AE)) > 0) {
        ds.set16(0x2AE, 0);
        if (ds.u16(0x1D16) == 1) { // music module 5 at the FM port DS:1D18
            if (psm_mus_init(res_load_from_group(back, 5), ds.u16(0x1D18)) == 0)
                fatal_exit(0x075E);
            ds.set16(0x2AC, 1);
        }
        if (ds.u16(0x1D1A) == 1) { // digital output: DMA module by card type (jump table 1104:0612)
            std::uint16_t module = 0;
            switch (ds.u16(0x1D22)) {
            case 0: case 5: module = 1; break; // SB 1.x, compatible
            case 1: case 2: module = 4; break; // SB 2.0, SB Pro
            case 3: module = 2; break;         // SB 16 mono
            case 4: module = 3; break;         // SB 16 stereo
            default: fatal_exit(0x070A);
            }
            // DEVIATION: only module 3 (SB 16 stereo) is ported and needs the emulated card
            // (runner: sound on); otherwise as if digital output were off in the configuration.
            if (module == 3 && pchw) {
                if (psm_dma_init(res_load_from_group(back, module), ds.u16(0x1D1C), 7, 1, 6) == 0)
                    fatal_exit(0x07DC);
                if (ds.u16(0x1D22) == 0)
                    snd_stub(0x0454, {0x46}); // DMA entry 24: quality 70 %
                snd_stub(0x044A, {0x50});     // DMA entry 22: sound volume
                ds.set16(0x2B0, 1);
            }
        }
    }
    // CMBMOU.DAT: palette, cursor images, font
    setd(fi, 0x55, 0);
    setptr(fi, 0x59, {});
    path_make({0x0B12, ds.seg()}, fi, 0x50);
    file_load(fi);
    const FarPtr cmb = ptr(fi, 0x59);
    reloc_offset_list(cmb);
    const FarPtr font = ptr(cmb, 0x3C);
    ds.set_ptr(0x19DC, ptr(cmb, 0));
    ds.set_ptr(0x19D2, cmb + 4);
    ds.set_ptr(0x19D8, ds.ptr(0x19DC) + 2);
    ds.set_ptr(0x19E4, sprite_target_state());
    ds.set_ptr(0x19E0, font_state());
    const FarPtr st = ds.ptr(0x19E4);
    for (const auto& [o, v] : {std::pair{0, 0}, {2, 0}, {4, 0x140}, {6, 0xC8}, {8, 0x140}, {0x0A, 0xC8}, {0x0E, 0xA000}, {0x0C, 0}})
        setw(st, o, static_cast<std::uint16_t>(v));
    const FarPtr fs = ds.ptr(0x19E0);
    setw(fs, 0, w(font, 6));
    setw(fs, 2, w(font, 8));
    setb(fs, 5, 0xFF);
    setb(fs, 4, 0x7E);
    setptr(fs, 6, font);
    pal_load(ds.ptr(0x19DC));
    // largest cursor image (w·h, low word sign-extended like "imul; cwd")
    std::int32_t best = 0;
    const FarPtr tab = ds.ptr(0x19D2);
    for (std::uint16_t cx = 0; cx < 0x0E; ++cx) {
        const FarPtr img = ptr(tab, cx * 4);
        const auto prod = static_cast<std::int16_t>(static_cast<std::int16_t>(w(img, 0)) * static_cast<std::int16_t>(w(img, 2)));
        if (static_cast<std::int32_t>(prod) > best) // UNVERIFIED: the original compares dx signed, ax unsigned (same here)
            best = prod;
    }
    ds.set16(0x19D0, static_cast<std::uint16_t>(best + 8));
    const auto twice = static_cast<std::int16_t>(ds.u16(0x19D0) << 1);
    const FarPtr cbuf = xalloc(static_cast<std::uint32_t>(static_cast<std::int32_t>(twice)));
    mem_set(cbuf, 0, static_cast<std::uint16_t>(ds.u16(0x19D0) << 1));
    ds.set_ptr(0x045A, cbuf);
    ds.set_ptr(0x045E, {static_cast<std::uint16_t>(cbuf.off + ds.u16(0x19D0)), cbuf.seg});
    ds.set16(0x19D0, static_cast<std::uint16_t>(ds.u16(0x19D0) - 8));
    // cursor shape table (entries 20h bytes from DS:02D4: image list, hotspot)
    const FarPtr list = ds.ptr(0x19D2);
    auto hot = [&](std::uint16_t dst, std::uint16_t img) {
        const FarPtr p = ptr(list, img * 4);
        ds.set16(dst, static_cast<std::uint16_t>(-(static_cast<std::int16_t>(w(p, 0)) >> 1)));
        ds.set16(static_cast<std::uint16_t>(dst + 2), static_cast<std::uint16_t>(-(static_cast<std::int16_t>(w(p, 2)) >> 1)));
    };
    ds.set_ptr(0x02D4, list);
    ds.set16(0x02D8, 0);
    ds.set16(0x02DA, 0);
    ds.set_ptr(0x02F4, list);
    hot(0x02F8, 1);
    ds.set_ptr(0x0314, list);
    ds.set16(0x0318, 0xFFFB);
    ds.set16(0x031A, 0xFFFF);
    ds.set_ptr(0x0334, list);
    ds.set16(0x0338, 0xFFFA);
    ds.set16(0x033A, 0xFFFA);
    ds.set_ptr(0x0354, list);
    hot(0x0358, 5);
    ds.set_ptr(0x0374, list);
    hot(0x0378, 6);
    ds.set_ptr(0x0414, list);
    hot(0x0418, 2);
    mem_copy({0x02D4, ds.seg()}, {0x03D4, ds.seg()}, 0x20);
    ds.set_ptr(0x0454, {0x02F4, ds.seg()});
    ds.set_ptr(0x03CC, ptr(list, 0));
    if (pit) // orig: 29C8:1402 timer_slot_set(DS:03B2, 2819:0D10 input_timer_slot, DS:03B4)
        pit->slot_set(ds.u16(0x03B2), [this](int pending, int) { input_timer_slot(static_cast<std::uint16_t>(pending)); },
                      ds.u16(0x03B4));
    input_init();
    cursor_hide();
    input_get_event();
    // 10D7:02AB video_enable
    ds.set16(0x19D6, 1);
    kbd_set_keymap({0x02C8, ds.seg()});
}

} // namespace bifi::engine
