// Bi-Fi 2 source port – XP01 module 1E5C: music/sound archive RESOURCE\PSMP2L.DAT
// (docs/formats/psmp2l.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
// DGROUP variables
constexpr std::uint16_t kTabA = 0x1EE6;     // far: table A (samples), 12-byte entries
constexpr std::uint16_t kTabC = 0x1EEA;     // far: table C (songs), 16-byte entries
constexpr std::uint16_t kTabB = 0x1EEE;     // far: table B (PLX), 12-byte entries
constexpr std::uint16_t kHeader = 0x1EF2;   // 0x34-byte file header
constexpr std::uint16_t kSamples = 0x1F26;  // samples enabled
constexpr std::uint16_t kMusic = 0x1F28;    // music enabled
constexpr std::uint16_t kOpen = 0x1F2A;     // music | samples
constexpr std::uint16_t kHandle = 0x1F2C;
// header fields (kHeader + 10h + 0Ch * table): offset, count, bytes
constexpr std::uint16_t kCountA = 0x1F06, kCountB = 0x1F12, kCountC = 0x1F1E;
const FarPtr kPathBuf{0x0300, core::kScratchSeg}; // p2l_open: path (bp-80h)
} // namespace

// orig: XP01 1E5C:0009 p2l_open(music, samples)
void Xp01::p2l_open(std::int16_t music, std::int16_t samples)
{
    ds.set16(kMusic, static_cast<std::uint16_t>(music));
    ds.set16(kSamples, static_cast<std::uint16_t>(samples));
    ds.set16(kOpen, static_cast<std::uint16_t>(music | samples));
    if (!ds.u16(kOpen))
        return;
    path_make({0x0B3A, ds.seg()}, kPathBuf, 0x7F);
    std::int16_t h = dos_open(kPathBuf, 0);
    ds.set16(kHandle, static_cast<std::uint16_t>(h));
    if (h < 0)
        fatal_exit(0x0A38);
    p2l_read_at(0, 0x34, {kHeader, ds.seg()}, 0x34);
    if (mem_cmp_len({kHeader, ds.seg()}, {0x164C, ds.seg()}, 0x10) != 0x10)
        fatal_exit(0x0A77);
    auto table = [&](std::uint16_t hdr) {
        return p2l_read_at(ds.u32(hdr), ds.u32(hdr + 8), {}, ds.u32(hdr + 8));
    };
    ds.set_ptr(kTabC, table(0x1F1A));
    ds.set_ptr(kTabB, table(0x1F0E));
    ds.set_ptr(kTabA, table(0x1F02));
}

// orig: XP01 1E5C:0119 p2l_close – the table pointers are freed but not cleared.
void Xp01::p2l_close()
{
    if (!ds.u16(kOpen))
        return;
    dos_close(ds.u16(kHandle));
    for (std::uint16_t t : {kTabA, kTabB, kTabC})
        if (!ds.ptr(t).null())
            mem_free2(ds.ptr(t));
}

// orig: XP01 1E5C:0176 p2l_free
void Xp01::p2l_free(FarPtr p)
{
    if (!p.null())
        mem_free(p);
}

// Common part of p2l_get_b / p2l_get_a.
FarPtr Xp01::p2l_get_ab(std::uint16_t flag, std::uint16_t count, std::uint16_t tab, std::int32_t idx, FarPtr buf,
                        std::int32_t max)
{
    if (!ds.u16(flag))
        return {};
    if (idx >= static_cast<std::int32_t>(ds.u32(count)))
        fatal_exit(0x0AD8);
    FarPtr e = ds.ptr(tab) + static_cast<std::uint16_t>(idx) * 12;
    if (!buf.null() && static_cast<std::int32_t>(d(e, 8)) > max)
        fatal_exit(0x0AB4);
    return p2l_load_entry(e, buf);
}

// orig: XP01 1E5C:0191 p2l_get_b(idx, buf, max) – PLX data
FarPtr Xp01::p2l_get_b(std::int32_t idx, FarPtr buf, std::int32_t max)
{
    return p2l_get_ab(kMusic, kCountB, kTabB, idx, buf, max);
}

// orig: XP01 1E5C:0210 p2l_get_a(idx, buf, max) – sample
FarPtr Xp01::p2l_get_a(std::int32_t idx, FarPtr buf, std::int32_t max)
{
    return p2l_get_ab(kSamples, kCountA, kTabA, idx, buf, max);
}

// orig: XP01 1E5C:028F p2l_get_song(idx, buf, max) – song header + its PLX + up to 8 samples
// in one buffer; the header fields become buffer offsets (docs/formats/psmp2l.md).
FarPtr Xp01::p2l_get_song(std::int32_t idx, FarPtr buf, std::int32_t max)
{
    if (!ds.u16(kMusic))
        return {};
    if (!ds.u16(kSamples))
        return p2l_get_c2(idx, buf, max);
    if (idx >= static_cast<std::int32_t>(ds.u32(kCountC)))
        fatal_exit(0x0AD8);
    FarPtr e = ds.ptr(kTabC) + static_cast<std::uint16_t>(idx << 4);
    if (buf.null())
        buf = xalloc(d(e, 0));
    else if (static_cast<std::int32_t>(d(e, 0)) > max)
        fatal_exit(0x0AB4);
    const FarPtr song = buf;
    p2l_load_entry(e + 4, buf);
    FarPtr cur = buf;
    std::uint32_t total = d(e, 0x0C);
    cur = huge_add_assign(cur, static_cast<std::int32_t>(total));
    std::uint32_t bidx = d(song, 0x34);
    setd(song, 0x34, 0);
    FarPtr be = ds.ptr(kTabB) + static_cast<std::uint16_t>(bidx) * 12;
    p2l_load_entry(be, cur);
    total += d(be, 8);
    cur = huge_add_assign(cur, static_cast<std::int32_t>(d(be, 8)));
    for (std::uint16_t i = 0; i < 8; ++i) {
        std::uint32_t v = d(song, 0x14 + 4 * i);
        if (v == 0xFFFFFFFF) {
            setd(song, 0x14 + 4 * i, 0);
            continue;
        }
        FarPtr ae = ds.ptr(kTabA) + static_cast<std::uint16_t>(v) * 12;
        setd(song, 0x14 + 4 * i, total);
        p2l_load_entry(ae, cur);
        total += d(ae, 8);
        cur = huge_add_assign(cur, static_cast<std::int32_t>(d(ae, 8)));
    }
    return buf;
}

// orig: XP01 1E5C:049A p2l_get_c2 – without samples: reads the song header into a temporary
// buffer only for its PLX index (+34h) and returns that PLX entry.
FarPtr Xp01::p2l_get_c2(std::int32_t idx, FarPtr buf, std::int32_t max)
{
    if (idx >= static_cast<std::int32_t>(ds.u32(kCountC)))
        fatal_exit(0x0AD8);
    FarPtr tmp = p2l_load_entry(ds.ptr(kTabC) + static_cast<std::uint16_t>((idx << 4) + 4), {});
    auto bidx = static_cast<std::int32_t>(d(tmp, 0x34));
    if (tmp.null())
        fatal_exit(0x0AD8);
    mem_free(tmp);
    FarPtr be = ds.ptr(kTabB) + static_cast<std::uint16_t>(bidx) * 12;
    if (!buf.null() && static_cast<std::int32_t>(d(be, 8)) > max)
        fatal_exit(0x0AB4);
    return p2l_load_entry(be, buf);
}

// orig: XP01 1E5C:056C p2l_load_entry(entry {offset, stored, unpacked}, buf) – RIB entries
// (stored != unpacked) are unpacked in place.
FarPtr Xp01::p2l_load_entry(FarPtr e, FarPtr buf)
{
    buf = p2l_read_at(d(e, 0), d(e, 4), buf, d(e, 8));
    if (!buf.null() && d(e, 4) != d(e, 8))
        rib_unpack(buf, d(e, 4), d(e, 8));
    return buf;
}

// orig: XP01 1E5C:05E2 p2l_read_at(pos, size, buf, alloc) – size 0 -> NULL; buf NULL ->
// xalloc(alloc); read in chunks of 6400h with huge pointer advance.
FarPtr Xp01::p2l_read_at(std::uint32_t pos, std::uint32_t size, FarPtr buf, std::uint32_t alloc)
{
    if (size == 0)
        return {};
    if (buf.null())
        buf = xalloc(alloc);
    const auto h = ds.u16(kHandle);
    if (dos_seek(h, static_cast<std::int32_t>(pos)) != static_cast<std::int32_t>(pos))
        fatal_exit(0x0A91);
    FarPtr p = buf;
    auto left = static_cast<std::int32_t>(size);
    while (left > 0) {
        std::int32_t n = left > 0x6400 ? 0x6400 : left;
        if (dos_read(h, p, static_cast<std::uint16_t>(n)) != n)
            fatal_exit(0x0A58);
        p = huge_add_assign(p, n);
        left -= n;
    }
    return buf;
}

} // namespace bifi::engine
