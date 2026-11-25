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

} // namespace bifi::engine
