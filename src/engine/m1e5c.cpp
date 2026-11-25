// Bi-Fi 2 source port – XP01 module 1E5C / XP00 147F: music/sound archive RESOURCE\PSMP2L.DAT
// (docs/formats/psmp2l.md). Both programs have the same code; DGROUP variables, messages,
// file name and identifier come from ProgramLayout (XP00 = XP01 − ABEh / −390h / −3A4h / −60Eh).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/program.h"

namespace bifi::engine {

namespace {
// DGROUP variables, relative to ProgramLayout::p2l_vars (XP01 1EE6, XP00 1428)
constexpr std::uint16_t kTabA = 0x00;     // far: table A (samples), 12-byte entries
constexpr std::uint16_t kTabC = 0x04;     // far: table C (songs), 16-byte entries
constexpr std::uint16_t kTabB = 0x08;     // far: table B (PLX), 12-byte entries
constexpr std::uint16_t kHeader = 0x0C;   // 0x34-byte file header
constexpr std::uint16_t kSamples = 0x40;  // samples enabled
constexpr std::uint16_t kMusic = 0x42;    // music enabled
constexpr std::uint16_t kOpen = 0x44;     // music | samples
constexpr std::uint16_t kHandle = 0x46;
// header fields (kHeader + 10h + 0Ch * table): offset, count, bytes
constexpr std::uint16_t kCountA = 0x20, kCountB = 0x2C, kCountC = 0x38;
// messages, relative to ProgramLayout::p2l_msg (XP01 0A38, XP00 06A8)
constexpr std::uint16_t kMsgOpen = 0x00, kMsgRead = 0x20, kMsgMagic = 0x3F, kMsgSeek = 0x59,
                        kMsgSize = 0x7C, kMsgIndex = 0xA0;
const FarPtr kPathBuf{0x0300, core::kScratchSeg}; // p2l_open: path (bp-80h)
} // namespace

// orig: XP01 1E5C:0009 / XP00 147F:0004 p2l_open(music, samples)
void Program::p2l_open(std::int16_t music, std::int16_t samples)
{
    ds.set16(v_(kMusic), static_cast<std::uint16_t>(music));
    ds.set16(v_(kSamples), static_cast<std::uint16_t>(samples));
    ds.set16(v_(kOpen), static_cast<std::uint16_t>(music | samples));
    if (!ds.u16(v_(kOpen)))
        return;
    path_make({lay_.p2l_path, ds.seg()}, kPathBuf, 0x7F);
    std::int16_t h = dos_open(kPathBuf, 0);
    ds.set16(v_(kHandle), static_cast<std::uint16_t>(h));
    if (h < 0)
        fatal_exit(m_(kMsgOpen));
    p2l_read_at(0, 0x34, {v_(kHeader), ds.seg()}, 0x34);
    if (mem_cmp_len({v_(kHeader), ds.seg()}, {lay_.p2l_magic, ds.seg()}, 0x10) != 0x10)
        fatal_exit(m_(kMsgMagic));
    auto table = [&](std::uint16_t hdr) {
        return p2l_read_at(ds.u32(v_(hdr)), ds.u32(v_(hdr + 8)), {}, ds.u32(v_(hdr + 8)));
    };
    ds.set_ptr(v_(kTabC), table(0x34));
    ds.set_ptr(v_(kTabB), table(0x28));
    ds.set_ptr(v_(kTabA), table(0x1C));
}

// orig: XP01 1E5C:0119 / XP00 147F:0114 p2l_close – the table pointers are freed but not cleared.
void Program::p2l_close()
{
    if (!ds.u16(v_(kOpen)))
        return;
    dos_close(ds.u16(v_(kHandle)));
    for (std::uint16_t t : {kTabA, kTabB, kTabC})
        if (!ds.ptr(v_(t)).null())
            mem_free2(ds.ptr(v_(t)));
}

// orig: XP01 1E5C:0176 / XP00 147F:0171 p2l_free
void Program::p2l_free(FarPtr p)
{
    if (!p.null())
        mem_free(p);
}

// Common part of p2l_get_b / p2l_get_a.
FarPtr Program::p2l_get_ab(std::uint16_t flag, std::uint16_t count, std::uint16_t tab, std::int32_t idx, FarPtr buf,
                        std::int32_t max)
{
    if (!ds.u16(v_(flag)))
        return {};
    if (idx >= static_cast<std::int32_t>(ds.u32(v_(count))))
        fatal_exit(m_(kMsgIndex));
    FarPtr e = ds.ptr(v_(tab)) + static_cast<std::uint16_t>(idx) * 12;
    if (!buf.null() && static_cast<std::int32_t>(d(e, 8)) > max)
        fatal_exit(m_(kMsgSize));
    return p2l_load_entry(e, buf);
}

// orig: XP01 1E5C:0191 / XP00 147F:018C p2l_get_b(idx, buf, max) – PLX data
FarPtr Program::p2l_get_b(std::int32_t idx, FarPtr buf, std::int32_t max)
{
    return p2l_get_ab(kMusic, kCountB, kTabB, idx, buf, max);
}

// orig: XP01 1E5C:0210 / XP00 147F:020B p2l_get_a(idx, buf, max) – sample
FarPtr Program::p2l_get_a(std::int32_t idx, FarPtr buf, std::int32_t max)
{
    return p2l_get_ab(kSamples, kCountA, kTabA, idx, buf, max);
}

// orig: XP01 1E5C:028F / XP00 147F:028A p2l_get_song(idx, buf, max) – song header + its PLX + up to 8 samples
// in one buffer; the header fields become buffer offsets (docs/formats/psmp2l.md).
FarPtr Program::p2l_get_song(std::int32_t idx, FarPtr buf, std::int32_t max)
{
    if (!ds.u16(v_(kMusic)))
        return {};
    if (!ds.u16(v_(kSamples)))
        return p2l_get_c2(idx, buf, max);
    if (idx >= static_cast<std::int32_t>(ds.u32(v_(kCountC))))
        fatal_exit(m_(kMsgIndex));
    FarPtr e = ds.ptr(v_(kTabC)) + static_cast<std::uint16_t>(idx << 4);
    if (buf.null())
        buf = xalloc(d(e, 0));
    else if (static_cast<std::int32_t>(d(e, 0)) > max)
        fatal_exit(m_(kMsgSize));
    const FarPtr song = buf;
    p2l_load_entry(e + 4, buf);
    FarPtr cur = buf;
    std::uint32_t total = d(e, 0x0C);
    cur = huge_add_assign(cur, static_cast<std::int32_t>(total));
    std::uint32_t bidx = d(song, 0x34);
    setd(song, 0x34, 0);
    FarPtr be = ds.ptr(v_(kTabB)) + static_cast<std::uint16_t>(bidx) * 12;
    p2l_load_entry(be, cur);
    total += d(be, 8);
    cur = huge_add_assign(cur, static_cast<std::int32_t>(d(be, 8)));
    for (std::uint16_t i = 0; i < 8; ++i) {
        std::uint32_t v = d(song, 0x14 + 4 * i);
        if (v == 0xFFFFFFFF) {
            setd(song, 0x14 + 4 * i, 0);
            continue;
        }
        FarPtr ae = ds.ptr(v_(kTabA)) + static_cast<std::uint16_t>(v) * 12;
        setd(song, 0x14 + 4 * i, total);
        p2l_load_entry(ae, cur);
        total += d(ae, 8);
        cur = huge_add_assign(cur, static_cast<std::int32_t>(d(ae, 8)));
    }
    return buf;
}

// orig: XP01 1E5C:049A / XP00 147F:0495 p2l_get_c2 – without samples: reads the song header into a temporary
// buffer only for its PLX index (+34h) and returns that PLX entry.
FarPtr Program::p2l_get_c2(std::int32_t idx, FarPtr buf, std::int32_t max)
{
    if (idx >= static_cast<std::int32_t>(ds.u32(v_(kCountC))))
        fatal_exit(m_(kMsgIndex));
    FarPtr tmp = p2l_load_entry(ds.ptr(v_(kTabC)) + static_cast<std::uint16_t>((idx << 4) + 4), {});
    auto bidx = static_cast<std::int32_t>(d(tmp, 0x34));
    if (tmp.null())
        fatal_exit(m_(kMsgIndex));
    mem_free(tmp);
    FarPtr be = ds.ptr(v_(kTabB)) + static_cast<std::uint16_t>(bidx) * 12;
    if (!buf.null() && static_cast<std::int32_t>(d(be, 8)) > max)
        fatal_exit(m_(kMsgSize));
    return p2l_load_entry(be, buf);
}

// orig: XP01 1E5C:056C / XP00 147F:0567 p2l_load_entry(entry {offset, stored, unpacked}, buf) – RIB entries
// (stored != unpacked) are unpacked in place.
FarPtr Program::p2l_load_entry(FarPtr e, FarPtr buf)
{
    buf = p2l_read_at(d(e, 0), d(e, 4), buf, d(e, 8));
    if (!buf.null() && d(e, 4) != d(e, 8))
        rib_unpack(buf, d(e, 4), d(e, 8));
    return buf;
}

// orig: XP01 1E5C:05E2 / XP00 147F:05DD p2l_read_at(pos, size, buf, alloc) – size 0 -> NULL; buf NULL ->
// xalloc(alloc); read in chunks of 6400h with huge pointer advance.
FarPtr Program::p2l_read_at(std::uint32_t pos, std::uint32_t size, FarPtr buf, std::uint32_t alloc)
{
    if (size == 0)
        return {};
    if (buf.null())
        buf = xalloc(alloc);
    const auto h = ds.u16(v_(kHandle));
    if (dos_seek(h, static_cast<std::int32_t>(pos)) != static_cast<std::int32_t>(pos))
        fatal_exit(m_(kMsgSeek));
    FarPtr p = buf;
    auto left = static_cast<std::int32_t>(size);
    while (left > 0) {
        std::int32_t n = left > 0x6400 ? 0x6400 : left;
        if (dos_read(h, p, static_cast<std::uint16_t>(n)) != n)
            fatal_exit(m_(kMsgRead));
        p = huge_add_assign(p, n);
        left -= n;
    }
    return buf;
}

} // namespace bifi::engine
