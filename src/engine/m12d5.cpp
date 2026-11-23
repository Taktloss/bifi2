// Bi-Fi 2 source port – XP01 module 12D5: loading a room (docs/formats/room.md), plus the small
// helpers it needs from 12AF, 1C59, 1F48 and 3076.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
// Locals of room_load (stack in the original) in the scratch segment.
const FarPtr kGroup1{0x0600, core::kScratchSeg}; // bp-D0h: dev-mode memory group (0x34)
const FarPtr kGroup2{0x0640, core::kScratchSeg}; // bp-104h
const FarPtr kRoomFi{0x0680, core::kScratchSeg}; // bp-9Ch: fileinfo for dev files

constexpr std::uint16_t kRoomCur = 0x200C;  // current room
constexpr std::uint16_t kRoomPrev = 0x200E; // previous room
} // namespace

FarPtr Xp01::room_entry(std::int16_t room) const
{
    return {static_cast<std::uint16_t>(room * 0x44), core::ghidra_seg(0x3181)};
}

// orig: XP01 3076:002A path_find_ext – the last '.' if the last of ':', '\', '.' in s is a dot,
// otherwise the terminating 0.
FarPtr Xp01::path_find_ext(FarPtr s)
{
    FarPtr si = s;
    FarPtr dx = s + 1;
    for (;;) {
        std::uint8_t c = b(si);
        si = si + 1;
        if (c != ':' && c != '\\' && c != '.' && c != 0)
            continue;
        if (c != 0) {
            dx = si;
            continue;
        }
        break;
    }
    FarPtr dot = dx + -1, end = si + -1;
    return b(dot) == '.' ? dot : end;
}

// orig: XP01 3076:0002 path_set_ext(path, ext) – replaces/appends ".ext"; returns path.
FarPtr Xp01::path_set_ext(FarPtr path, FarPtr ext)
{
    FarPtr di = path_find_ext(path);
    setb(di, 0, '.');
    di = di + 1;
    for (std::uint16_t i = 0;; ++i) {
        std::uint8_t c = b(ext, i);
        setb(di, i, c);
        if (!c)
            break;
    }
    return path;
}

// orig: XP01 12AF:0000 nod_reloc(nod) – once (marker +2 = seg|off): for each of nod[0] graphs
// (0x2E bytes from +4) the near pointers +4/+8 become far. Count 0 runs 65536 times ("loop").
std::uint16_t Xp01::nod_reloc(FarPtr n)
{
    const auto mark = static_cast<std::uint16_t>(n.seg | n.off);
    std::uint16_t bx = mark;
    if (mark == 0 || w(n, 2) == mark)
        return 0;
    setw(n, 2, mark);
    std::uint16_t cx = w(n, 0);
    bx = static_cast<std::uint16_t>(n.off + 4);
    do {
        FarPtr g{bx, n.seg};
        setw(g, 6, n.seg);
        setw(g, 0x0A, n.seg);
        setw(g, 4, static_cast<std::uint16_t>(w(g, 4) + n.off));
        setw(g, 8, static_cast<std::uint16_t>(w(g, 8) + n.off));
        bx = static_cast<std::uint16_t>(bx + 0x2E);
    } while (--cx);
    return static_cast<std::uint16_t>(mark ^ bx);
}

// orig: XP01 1C59:0006 song_get(n) – NULL without music (DS:02AC)
FarPtr Xp01::song_get(std::int16_t n)
{
    if (!ds.u16(0x02AC))
        return {};
    return p2l_get_song(n, {}, 0);
}

// orig: XP01 1C59:002E room_music_get(room) – song DS:1436[room] (rooms < 40, song >= 0)
FarPtr Xp01::room_music_get(std::int16_t room)
{
    if (room >= 0x28)
        return {};
    auto song = static_cast<std::int16_t>(ds.u16(static_cast<std::uint16_t>(0x1436 + room * 2)));
    if (song < 0)
        return {};
    return song_get(song);
}

// orig: XP01 1F48:082B room_kind – type (3181 table +7) of the current room if it equals the
// previous room's and is 2, 4 or 7 (room changes inside such an area); otherwise 0.
std::uint16_t Xp01::room_kind()
{
    const auto cur = static_cast<std::int16_t>(ds.u16(kRoomCur));
    const auto prev = static_cast<std::int16_t>(ds.u16(kRoomPrev));
    if (prev == cur || prev <= 0 || prev >= 0x5C || cur <= 0 || cur >= 0x5C)
        return 0;
    const std::uint16_t t = w(room_entry(cur), 7);
    if (t != w(room_entry(prev), 7))
        return 0;
    return (t == 2 || t == 4 || t == 7) ? t : 0;
}

// orig: XP01 12D5:0002 room_load_devfiles(ptrs, sizes, fileinfo, room, digits) (near) – developer
// mode: RESOURCE.TMP\RDAT\ROOMnn.<ext> for the six parts (extensions DS:04E3), files of at most
// 10 bytes count as missing. Not reachable with the released data.
void Xp01::room_load_devfiles(FarPtr ptrs, FarPtr sizes, FarPtr fi, std::int16_t room, FarPtr digits)
{
    if (room < 10) {
        setb(digits, 0, '0');
        setb(digits, 1, static_cast<std::uint8_t>('0' + room));
    } else {
        setb(digits, 0, static_cast<std::uint8_t>('0' + room / 10));
        setb(digits, 1, static_cast<std::uint8_t>('0' + room % 10));
    }
    for (std::uint16_t i = 0; i < 6; ++i) {
        setd(fi, 0x55, 0);
        setd(fi, 0x59, 0);
        path_set_ext(fi, ds.ptr(static_cast<std::uint16_t>(0x04E3 + i * 4)));
        if (static_cast<std::int32_t>(dos_file_size(fi)) > 10) {
            file_load(fi);
            setptr(ptrs, 0, ptr(fi, 0x59));
            setd(sizes, 0, d(fi, 0x55));
        } else {
            setptr(ptrs, 0, {});
            setd(sizes, 0, 0);
        }
        ptrs = ptrs + 4;
        sizes = sizes + 4;
    }
}

// Common part of room_load for the MBX part: zone list pointer and 7 pointers per zone.
void Xp01::room_reloc_mbx(FarPtr m)
{
    reloc_offsets_nz(m, m, 1);
    FarPtr z = ptr(m, 0);
    for (std::uint16_t n = w(m, 6); n; --n, z = z + 0x2E)
        reloc_offsets_nz(m, z + 0x12, 7);
}

// Common part of room_load for the NOD part.
void Xp01::room_set_nod(FarPtr n)
{
    nod_reloc(n);
    ds.set_ptr(0x1792, n + 4);
    setptr(n, 0x10, {0x176E, ds.seg()});
    ds.set_ptr(0x17C2, n + 0x32);
    if (static_cast<std::int16_t>(w(n, 0)) > 1)
        setptr(n, 0x3E, {0x179E, ds.seg()});
}

// orig: XP01 12D5:010A room_load – loads room DS:200C. Rooms of type 2/4 (3181 table +7) first
// load base room 25h/26h, then their own group, whose OMP part overrides objects, zones, graphs
// and animations of the base room (docs/formats/room.md, OMP). room_kind() > 0 (change inside
// the same area) keeps the base room.
void Xp01::room_load()
{
    FarPtr g1 = kGroup1, g2 = kGroup2;
    mem_set(kGroup1, 0, 0x34);
    mem_set(kGroup2, 0, 0x34);
    FarPtr digits{};
    const bool dev = ds.u16(0x1F38) & 0x8000;
    if (dev) {
        path_make({0x04CA, ds.seg()}, kRoomFi, 0x50);
        digits = str_find(kRoomFi, '%');
    }
    auto kind = static_cast<std::int16_t>(room_kind());
    const auto cur = static_cast<std::int16_t>(ds.u16(kRoomCur));
    const std::uint16_t type = w(room_entry(cur), 7);
    std::int16_t si;
    if (type == 2) {
        si = 0x25;
    } else if (type == 4) {
        si = 0x26;
    } else {
        if (type == 7 && kind != 0)
            kind = -1;
        si = cur;
    }

    if (kind <= 0) {
        if (kind == 0) {
            ds.set_ptr(0x2D08, room_music_get(si));
            room_samples_load(si);
        }
        if (dev) {
            room_load_devfiles(kGroup1, kGroup1 + 0x1C, kRoomFi, si, digits);
            ds.set_ptr(0x2CF8, ptr(kGroup1, 0x14));
        } else {
            g1 = fgroup_load(ds.ptr(0x1F34), static_cast<std::uint16_t>(si), {}, 0);
            ds.set_ptr(0x2CF8, g1);
            memgroup_reloc(g1);
        }
        // RDO: header at the end, pointers, flags +1 of layer entries and objects
        const FarPtr rdo = ptr(g1, 0x14);
        const FarPtr hdr = ptr_add(rdo, d(g1, 0x30) - 0x24);
        reloc_offsets_nz(rdo, hdr + 0x14, 4);
        reloc_offsets_nz(rdo, ptr(hdr, 0x20), w(hdr, 0x12));
        FarPtr layer = ptr(hdr, 0x18);
        for (std::uint16_t di = 0; w(hdr, 0x0C) > di; ++di, layer = layer + 0x14) {
            reloc_offsets_nz(rdo, layer + 4, 4);
            const FarPtr t = ptr(layer, 0x0C);
            for (std::uint16_t cx = w(layer, 2); cx--;) {
                FarPtr e = t + cx * 32;
                setb(e, 1, b(e, 0x15) > 1 ? 1 : 0);
            }
        }
        const FarPtr obj = ptr(hdr, 0x14);
        for (std::uint16_t cx = w(hdr, 0x0E); cx--;) {
            FarPtr e = obj + cx * 0x30;
            setb(e, 1, b(e, 0x15) > 1 ? 1 : 0);
        }
        ds.set_ptr(0x2CFC, hdr);
        ds.set_ptr(0x165C, mem_alloc_fill(static_cast<std::uint16_t>(w(hdr, 8) * w(hdr, 0x0A))));
        ds.set_ptr(0x2D24, ptr(hdr, 0x20));
        if (!ptr(g1, 0x10).null()) {
            ds.set_ptr(0x2D04, ptr(g1, 0x10));
            room_reloc_mbx(ptr(g1, 0x10));
        } else {
            ds.set_ptr(0x2D04, {});
        }
        if (!ptr(g1, 0).null()) {
            ds.set_ptr(0x2D10, ptr(g1, 0));
            room_set_nod(ptr(g1, 0));
        } else {
            ds.set_ptr(0x1792, {});
            ds.set_ptr(0x17C2, {});
            ds.set_ptr(0x2D10, {});
        }
        if (!ptr(g1, 0x0C).null()) {
            ds.set_ptr(0x2D00, ptr(g1, 0x0C));
            reloc_offset_list(ptr(g1, 0x0C));
        } else {
            ds.set_ptr(0x2D00, {});
        }
        if (!ptr(g1, 4).null()) {
            ds.set_ptr(0x2D18, ptr(g1, 4));
            reloc_offset_list(ptr(g1, 4));
        } else {
            ds.set_ptr(0x2D18, {});
        }
    }

    // second group: the room itself when a base room was used
    if (si != static_cast<std::int16_t>(ds.u16(kRoomCur))) {
        if (dev) {
            room_load_devfiles(kGroup2, kGroup2 + 0x1C, kRoomFi, static_cast<std::int16_t>(ds.u16(kRoomCur)), digits);
            ds.set_ptr(0x2D14, ptr(kGroup2, 0x08)); // bp-0FCh: the OMP part (normal mode: the group)
        } else {
            g2 = fgroup_load(ds.ptr(0x1F34), ds.u16(kRoomCur), {}, 0);
            ds.set_ptr(0x2D14, g2);
            memgroup_reloc(g2);
        }
    } else {
        ds.set_ptr(0x2D14, {});
        g2 = g1;
    }

    const FarPtr omp = ptr(g2, 8);
    if (omp.null())
        return;
    ds.set_ptr(0x2D20, omp);
    setptr(omp, 0x08, ds.ptr(0x2D04));
    setptr(omp, 0x0C, ds.ptr(0x2D10));
    setptr(omp, 0x10, ds.ptr(0x2D00));
    setptr(omp, 0x14, ds.ptr(0x2D08));
    setptr(omp, 0x18, ds.ptr(0x2D0C));
    setptr(omp, 0x1C, ds.ptr(0x2D18));
    const FarPtr hdr = ds.ptr(0x2CFC);
    FarPtr layer = ptr(hdr, 0x18);
    const FarPtr ov = omp + 0x20; // override entries (0x1C bytes), count omp+4

    // Labyrinth cells (type 4): 4 directions from the room table (+9), entries 0..11
    if (w(room_entry(static_cast<std::int16_t>(ds.u16(kRoomCur))), 7) == 4) {
        const FarPtr re = room_entry(static_cast<std::int16_t>(ds.u16(kRoomCur)));
        for (std::uint16_t c = 0; c < 4; ++c) {
            setw(ov + c * 0x1C, 2, b(re, 9 + c));
            if (w(ov + c * 0x1C, 2) == 0) {
                setw(ov + (c + 4) * 0x1C, 2, 0);
                setw(ov + (c + 8) * 0x1C, 2, 0x7D0);
                setw(ov + c * 0x1C, 4, 0xFFFF);
                setw(ov + (c + 4) * 0x1C, 4, 0xFFFF);
                setw(ov + (c + 8) * 0x1C, 4, 0xFFFF);
            } else {
                setw(ov + (c + 4) * 0x1C, 2, static_cast<std::uint16_t>(w(ov + c * 0x1C, 2) + 0x8C));
                setw(ov + (c + 8) * 0x1C, 2, static_cast<std::uint16_t>(w(ov + c * 0x1C, 2) + 0x7D0));
            }
        }
    }

    // layer entries (0x20 bytes): override by id (+13h)
    for (std::uint16_t di = 0; w(hdr, 0x0C) > di; ++di, layer = layer + 0x14) {
        const FarPtr t = ptr(layer, 0x0C);
        for (std::uint16_t cx = w(layer, 2); cx--;) {
            const FarPtr e = t + cx * 32;
            FarPtr p = ov;
            for (std::uint16_t n = w(omp, 4); n--; p = p + 0x1C) {
                if (!ptr(p, 0x0C).null() || b(e, 0x13) != w(p, 0))
                    continue;
                setptr(p, 0x0C, e);
                if (w(p, 2) == 0xFF) {
                    setw(p, 2, b(e, 0x18));
                    setw(p, 4, w(e, 0x1A));
                    setw(p, 6, b(e, 0x19));
                    setw(p, 8, w(e, 0x1C));
                    setw(p, 0x0A, w(e, 0x1E));
                }
                setd(e, 0x18, 0);
                setd(e, 0x1C, 0);
                setb(e, 0x13, static_cast<std::uint8_t>(w(p, 2)));
                setb(e, 1, static_cast<std::uint8_t>(w(p, 6)));
                if (static_cast<std::int16_t>(w(p, 4)) < 0) {
                    setb(e, 2, 0);
                } else if (w(p, 4) == 0xFF) {
                    setb(e, 2, 3);
                } else {
                    setb(e, 9, static_cast<std::uint8_t>(w(p, 4)));
                    setw(e, 0x0A, static_cast<std::uint16_t>(w(e, 0x0C) + b(e, 9)));
                    setb(e, 2, 1);
                }
                setw(e, 4, static_cast<std::uint16_t>(w(e, 4) + w(p, 8)));
                setw(e, 6, static_cast<std::uint16_t>(w(e, 6) + w(p, 0x0A)));
                break;
            }
            setd(e, 0x18, 0);
            setd(e, 0x1C, 0);
            const std::uint8_t k = b(e, 0x12);
            if (k == 7 || k == 8 || k == 9)
                setb(e, 0x12, 0);
        }
    }

    // zones (MBX): override flag +6 bit 0, else take the room's own MBX
    if ((w(omp, 6) & 1) && !ds.ptr(0x2D04).null()) {
        const FarPtr m = ds.ptr(0x2D04);
        FarPtr z = ptr(m, 0);
        for (std::uint16_t cx = w(m, 6); cx--; z = z + 0x2E) {
            const std::uint16_t id = w(z, 0x10) & 0xFF;
            FarPtr p = ov;
            for (std::uint16_t n = w(omp, 4); n--; p = p + 0x1C) {
                if (!ptr(p, 0x10).null() || w(p, 0) != id)
                    continue;
                setptr(p, 0x10, z);
                setw(z, 0x10, static_cast<std::uint16_t>((w(z, 0x10) & 0xFF00) | w(p, 2)));
                if (static_cast<std::int16_t>(w(p, 4)) >= 0)
                    setw(z, 4, w(z, 4) | 1);
                else
                    setw(z, 4, w(z, 4) & 0xFFFE);
                setw(z, 8, static_cast<std::uint16_t>(w(z, 8) + w(p, 8)));
                setw(z, 0x0A, static_cast<std::uint16_t>(w(z, 0x0A) + w(p, 0x0A)));
                break;
            }
        }
    } else if (!ptr(g2, 0x10).null()) {
        // UNVERIFIED: with g2 == g1 (no base room) this would relocate the MBX a second time;
        // no room of the released data has an OMP part without a base room.
        ds.set_ptr(0x2D04, ptr(g2, 0x10));
        room_reloc_mbx(ptr(g2, 0x10));
    }

    // way graphs (NOD): override flag bit 5
    if ((w(omp, 6) & 0x20) && !ds.ptr(0x2D10).null()) {
        const FarPtr nod = ds.ptr(0x2D10);
        FarPtr g = nod + 4;
        for (std::uint16_t cx = w(nod, 0); cx--; g = g + 0x2E) {
            FarPtr node = ptr(g, 4);
            for (std::uint16_t cnt = w(g, 0); cnt--; node = node + 0x10) {
                const auto id = static_cast<std::int16_t>(w(node, 8));
                if (id <= 0)
                    continue;
                FarPtr p = ov;
                for (std::uint16_t n = w(omp, 4); n--; p = p + 0x1C) {
                    if (!ptr(p, 0x14).null() || static_cast<std::int16_t>(w(p, 0)) != id)
                        continue;
                    setptr(p, 0x14, node);
                    setw(node, 8, w(p, 2));
                    break;
                }
            }
        }
    } else if (!ptr(g2, 0).null()) {
        ds.set_ptr(0x2D10, ptr(g2, 0));
        room_set_nod(ptr(g2, 0));
    } else {
        ds.set_ptr(0x1792, {});
        ds.set_ptr(0x17C2, {});
    }

    // animations (ANI): override flag bit 4 – entries from index 1 with +0 == 0, id +2
    if ((w(omp, 6) & 0x10) && !ds.ptr(0x2D18).null()) {
        for (FarPtr l = ds.ptr(0x2D18) + 4;; l = l + 4) {
            const FarPtr q = ptr(l, 0);
            if (q.null())
                break;
            if (w(q, 0) != 0)
                continue;
            const std::uint16_t id = w(q, 2);
            FarPtr p = ov;
            for (std::uint16_t n = w(omp, 4); n--; p = p + 0x1C) {
                if (!ptr(p, 0x18).null() || w(p, 0) != id)
                    continue;
                setptr(p, 0x18, q);
                setw(q, 2, w(p, 2));
                break;
            }
        }
    } else if (!ptr(g2, 4).null()) {
        ds.set_ptr(0x2D18, ptr(g2, 4));
        reloc_offset_list(ptr(g2, 4));
    }

    if (!(w(omp, 6) & 8))
        ds.set_ptr(0x2D08, room_music_get(static_cast<std::int16_t>(ds.u16(kRoomCur))));
    if (!(w(omp, 6) & 4))
        room_samples_load(static_cast<std::int16_t>(ds.u16(kRoomCur)));
    if (!ptr(g2, 0x0C).null()) {
        ds.set_ptr(0x2D00, ptr(g2, 0x0C));
        reloc_offset_list(ptr(g2, 0x0C));
    }
}

// orig: XP01 12D5:0D62 room_unload – frees the room DS:200E before changing to DS:200C.
// Change inside the same area (both rooms of type 2 or 4): the parts of the base room 24h/26h
// flagged in keep word +6 of its OMP record DS:2D20 stay (bit 0 MBX, 1 objects 2D00, 2
// graphs 2D10 (bit 5), 4 sounds, 8 music, 10h animations 2D18) and are reset to the base
// room's pointers from the record; then the OMP overrides of the left room are undone (object
// +10h/+8/+0Ah, sprite +2, zone +8, layer positions). Type 7 → type 7 keeps sounds and music
// (keep word 0Ch).
// Original bug: in the type-7 case the record pointer [bp-10h] is never loaded, the four
// pointers 2D04/2D10/2D00/2D18 are read from stale stack contents. room_load overwrites all four
// right after that (type 7: full load), so the values are not observable; the port uses
// `unload_stale_rec` (null). UNVERIFIED: no reads of these pointers in between.
void Xp01::room_unload()
{
    std::int16_t si = 0;
    const auto prev = static_cast<std::int16_t>(ds.u16(0x200E));
    const auto cur = static_cast<std::int16_t>(ds.u16(kRoomCur));
    if (prev != cur && prev >= 0 && prev < 0x5C && cur >= 0 && cur < 0x5C &&
        w(room_entry(prev), 7) == w(room_entry(cur), 7)) {
        const std::uint16_t t = w(room_entry(prev), 7);
        if (t == 2)
            si = 0x24;
        else if (t == 4)
            si = 0x26;
        else if (t == 7)
            si = -1;
    }
    FarPtr rec = unload_stale_rec;
    std::uint16_t di = 0;
    if (si > 0) {
        rec = ds.ptr(0x2D20);
        if (!rec.null())
            di = w(rec, 6);
    } else if (si < 0) {
        di = 0x0C;
    }
    const bool dev = ds.u16(0x1F38) & 0x8000;
    // one part: free it in the developer mode, keep the base room's pointer or clear it
    auto part = [&](std::uint16_t var, std::uint16_t keep_bit, int rec_off) {
        if (ds.ptr(var).null() || (di & keep_bit))
            return;
        if (dev)
            mem_free2(ds.ptr(var));
        ds.set_ptr(var, si != 0 ? ptr(rec, rec_off) : FarPtr{});
    };
    const FarPtr mbx = ds.ptr(0x2D04);
    if (!mbx.null() && !(di & 1)) {
        FarPtr z = mbx + 8;
        for (std::uint16_t n = w(mbx, 4); n--; z = z + 0x12)
            zone_remove_checked(z);
        z = ptr(mbx, 0);
        for (std::uint16_t n = w(mbx, 6); n--; z = z + 0x2E)
            zone_remove_checked(z);
        cursor_refresh_shape();
        if (dev)
            mem_free2(mbx);
        ds.set_ptr(0x2D04, si != 0 ? ptr(rec, 8) : FarPtr{});
    }
    part(0x2D10, 0x20, 0x0C);
    part(0x2D00, 2, 0x10);
    part(0x2D18, 0x10, 0x1C);
    if (!(di & 4)) {
        snd_stop_sfx();
        room_samples_free();
    }
    if (!ds.ptr(0x2D08).null() && !(di & 8)) {
        snd_stop_music();
        mem_free2(ds.ptr(0x2D08));
        ds.set_ptr(0x2D08, si > 0 ? ptr(rec, 0x14) : FarPtr{});
    }
    auto free_omp = [&] {
        if (dev) {
            mem_free2(ds.ptr(0x2D20));
        } else {
            mem_free2(ds.ptr(0x2D14));
            ds.set_ptr(0x2D14, {});
        }
        ds.set_ptr(0x2D20, {});
    };
    if (si <= 0) {
        if (!ds.ptr(0x165C).null()) {
            mem_free2(ds.ptr(0x165C));
            ds.set_ptr(0x165C, {});
        }
        if (!ds.ptr(0x2D20).null())
            free_omp();
        if (!ds.ptr(0x2CF8).null()) {
            mem_free2(ds.ptr(0x2CF8));
            ds.set_ptr(0x2CF8, {});
        }
        return;
    }
    const FarPtr omp = ds.ptr(0x2D20);
    if (omp.null())
        return;
    FarPtr e = omp + 0x20;
    for (std::uint16_t n = w(omp, 4); n--; e = e + 0x1C) {
        const std::uint16_t cx = w(e, 0);
        const FarPtr o = ptr(e, 0x0C);
        if (!o.null()) {
            setb(o, 0x18, b(e, 2));
            setw(o, 0x1A, w(e, 4));
            setb(o, 0x19, b(e, 6));
            setw(o, 0x1C, w(e, 8));
            setw(o, 0x1E, w(e, 0x0A));
            setb(o, 0x13, b(e, 0));
            setw(o, 4, static_cast<std::uint16_t>(w(o, 4) - w(e, 8)));
            setw(o, 6, static_cast<std::uint16_t>(w(o, 6) - w(e, 0x0A)));
        }
        const FarPtr z = ptr(e, 0x10);
        if (!z.null()) {
            setw(z, 0x10, static_cast<std::uint16_t>((w(z, 0x10) & 0xFF00) | cx));
            setw(z, 8, static_cast<std::uint16_t>(w(z, 8) - w(e, 8)));
            setw(z, 0x0A, static_cast<std::uint16_t>(w(z, 0x0A) - w(e, 0x0A)));
        }
        if (!ptr(e, 0x14).null())
            setw(ptr(e, 0x14), 8, cx);
        if (!ptr(e, 0x18).null())
            setw(ptr(e, 0x18), 2, cx);
    }
    free_omp();
}

} // namespace bifi::engine
