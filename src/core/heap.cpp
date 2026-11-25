// Bi-Fi 2 source port – XP01 module 307D (memory manager), literal port (see heap.h); XP00 1D4F
// is the same code with other DGROUP offsets (HeapLayout), comments name the XP01 offsets.
// Labels Lxxxx = offsets in 307D. Flags of the original: "shl al,1" on a mark byte gives
// CF = bit 7 (free), SF = bit 6 (first block), PF = parity of (mark << 1).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/heap.h"

#include <bit>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace bifi::core {

namespace {
constexpr std::uint16_t kCsErrHook = 0x0000, kCsCheck = 0x0004, kCsUnlink = 0x0008, kCsStep = 0x000C,
                        kCsRegions = 0x000E, kCsLists = 0x0010, kCsDgroup = 0x0032, kCsFill = 0x0034;

bool pe(std::uint8_t v) { return (std::popcount(v) & 1) == 0; } // x86 PF: even parity
std::uint8_t shl1(std::uint8_t v) { return static_cast<std::uint8_t>(v << 1); }
std::uint16_t u16(unsigned v) { return static_cast<std::uint16_t>(v); }

// 307D CS:0756 holds "jmp 0779" until the first mem_alloc, then 9090h (nop nop).
constexpr std::uint16_t kAllocPatch = 0x0756;

[[noreturn]] void unported(const char* what, std::uint16_t v)
{
    char buf[16];
    std::snprintf(buf, sizeof buf, "%04X", v);
    throw std::runtime_error(std::string("Heap 307D: ") + what + " " + buf + " nicht portiert");
}

// Class index of the free lists (CS:0010 + index): loop "shr bx,1 / loopne" from CX = 10h.
// Returns the index 2k (k = bit length − 1) and the remaining CX = 16 − bit length.
std::uint16_t class_index(std::uint16_t v, std::uint16_t& cx)
{
    cx = 0x10;
    do {
        v = u16(v >> 1);
        --cx;
    } while (cx != 0 && v != 0);
    return u16(((cx & 0xFF00) | ((cx & 0xFF) ^ 0x0F)) << 1);
}
} // namespace

std::uint16_t Heap::cs() const { return ghidra_seg(lay_.code); }
std::uint16_t Heap::cw(std::uint16_t off) const { return mem_.u16(cs(), off); }
void Heap::set_cw(std::uint16_t off, std::uint16_t v) { mem_.set16(cs(), off, v); }

// orig: XP01 307D:0036 heap_setup_internal – once: DGROUP into CS:0032, arena head at DS:[007D]
// (empty, mark 5Ah), program block up to it (4Ah, result ignored).
void Heap::setup()
{
    if (cw(kCsDgroup) != 0)
        return;
    const std::uint16_t dg = ghidra_seg(lay_.dgroup);
    set_cw(kCsDgroup, dg);
    const std::uint16_t bx = mem_.u16(dg, lay_.ds_arena);
    mem_.set16(dg, lay_.ds_arena_end, u16(bx + 1));
    const std::uint16_t psp = mem_.u16(dg, lay_.ds_psp);
    std::uint16_t blocks = u16(bx + 1 - psp);
    dos_.resize(psp, blocks);
    for (std::uint16_t o : {0x0, 0x2, 0x4, 0x8, 0xC, 0xE})
        mem_.set16(bx, o, 0);
    mem_.set16(bx, 0x6, 0xFFFF);
    mem_.set16(bx, 0xA, 0x005A);
}

// orig: XP01 307D:0081 heap_init
void Heap::init() { setup(); }

// orig: XP01 307D:0092 (default of CS:[0004]) – pointer check: CX = 0 → 0; offset ≠ 0 or
// invalid mark → 5. Valid marks: 2Ah, 45h, 54h.
std::uint16_t Heap::check(FarPtr p, std::uint16_t cx)
{
    if (cw(kCsCheck) != 0x0092)
        unported("Zeigerprüfung", cw(kCsCheck));
    if (cx == 0)
        return 0;
    if (p.off != 0)
        return 5;
    const std::uint8_t m = mark(u16(p.seg - 1));
    const std::uint8_t al = shl1(m);
    if (m & 0x80)
        return 5;
    if (m & 0x40) {
        if (pe(al))
            return 5;
        return (al == 0x8A || al == 0xA8) ? 0 : 5;
    }
    return al == 0x54 ? 0 : 5;
}

// orig: XP01 307D:00BE (default of CS:[0008]) – take block ES out of its free list. CF stays 0.
bool Heap::unlink(std::uint16_t es)
{
    if (cw(kCsUnlink) != 0x00BE)
        unported("Aushängen", cw(kCsUnlink));
    const std::uint16_t prev = mem_.u16(es, 0x12), next = mem_.u16(es, 0x10);
    if (prev != 0) {
        mem_.set16(prev, 0x10, next);
        if (next != 0)
            mem_.set16(next, 0x12, prev);
    } else {
        set_cw(u16(kCsLists + mem_.u16(es, 0x14)), next);
        if (next != 0)
            mem_.set16(next, 0x12, 0);
    }
    return false;
}

// orig: XP01 307D:0085 (default of CS:[0000]) – error hook: AX = DX = 0.
FarPtr Heap::hook(std::uint16_t)
{
    if (cw(kCsErrHook) != 0x0085)
        unported("Fehlerhaken", cw(kCsErrHook));
    return {0, 0};
}

// orig: XP01 307D:0110 heap_release_internal – DS = header of the block to free.
std::uint16_t Heap::release(std::uint16_t h)
{
    std::uint16_t ds = h, es, cx, bx, ax, dx;
    cx = size(ds);
    es = u16(ds + cx);
    if ((mark(es) & 0x80) && !(mark(es) & 0x40)) { // free successor (AAh): join
        if (unlink(es))
            return 2;
        cx = u16(cx + size(es));
        mem_.set16(ds, 0x0E, cx);
        es = u16(ds + cx);
        mem_.set16(es, 0x0C, cx);
        mem_.set16(ds, 0x16, u16(~cx));
    }
    // L0149
    if (!(mark(ds) & 0x40)) {
        cx = prev_size(ds);
        es = u16(ds - cx);
        if ((mark(es) & 0x80) && !pe(shl1(mark(es)))) { // free predecessor: join into it
            if (unlink(es))
                return 2;
            cx = u16(cx + size(ds));
            ds = es;
            es = u16(ds + cx);
            mem_.set16(es, 0x0C, cx);
            mem_.set16(ds, 0x0E, cx);
            mem_.set16(ds, 0x16, u16(~cx));
        }
    }
    // L0186
    bx = size(ds);
    es = u16(ds + bx);
    std::uint8_t al = mark(es);
    if (al == 0x55) {
        al = shl1(mark(ds));
        if ((al & 0x80) || bx > cw(kCsStep))
            goto L0216;
    }
    {   // L01AE: into the free list of its class, sorted by size (descending)
        ax = bx;
        std::uint16_t lc;
        const std::uint16_t idx = class_index(bx, lc);
        dx = 0;
        cx = cw(u16(kCsLists + idx));
        if (cx == 0) {
            set_cw(u16(kCsLists + idx), ds); // L01F5
        } else if (ax >= size(cx)) {
            mem_.set16(cx, 0x12, ds); // L01F0
            set_cw(u16(kCsLists + idx), ds);
        } else {
            for (;;) {
                dx = cx; // L01D0
                cx = mem_.u16(cx, 0x10);
                if (cx == 0)
                    break;
                if (ax < size(cx))
                    continue;
                mem_.set16(cx, 0x12, ds);
                break;
            }
            mem_.set16(dx, 0x10, ds); // L01E7
        }
        mem_.set16(ds, 0x10, cx); // L01FA
        mem_.set16(ds, 0x12, dx);
        mem_.set16(ds, 0x14, idx);
        mem_.set8(ds, 0x0A, static_cast<std::uint8_t>(mark(ds) | 0x80));
        mem_.set16(ds, 0x16, u16(~size(ds)));
        return 0;
    }
L0216: // the block ends its region/arena; al = mark(ds) << 1, es = end block, bx = size
    cx = size(es);
    if (al & 0x80)
        goto L029A;
    mem_.set16(ds, 0x0E, cx); // the block becomes the new end block
    mem_.set8(ds, 0x0A, 0x55);
    if (cx == 0)
        goto L0264;
    es = cx; // region: shrink its DOS block
    if (mem_.u16(es, 0) != cx || mem_.u16(es, 6) != u16(~cx))
        return 3;
    ax = mem_.u16(es, 8);
    if (ax <= bx)
        return 3;
    ax = u16(ax - bx);
    mem_.set16(es, 8, ax);
    {
        std::uint16_t blocks = ax;
        if (dos_.resize(es, blocks) != 0)
            return 3;
    }
    return 0;
L0253: // whole arena free: its first block (54h) becomes the empty head (5Ah)
    if (al != 0xA8)
        return 3;
    mem_.set16(ds, 0x0E, cx);
    mem_.set16(ds, 0x08, bx);
    mem_.set8(ds, 0x0A, 0x5A);
L0264: // arena shrinks by bx paragraphs
    {
        const std::uint16_t dg = cw(kCsDgroup);
        ax = mem_.u16(dg, lay_.ds_arena_end);
        if (ax < bx)
            return 3;
        ax = u16(ax - bx);
        dx = mem_.u16(dg, lay_.ds_arena);
        if (ax <= dx)
            return 3;
        mem_.set16(dg, lay_.ds_arena_end, ax);
        mem_.set16(dx, 8, u16(mem_.u16(dx, 8) - bx));
        const std::uint16_t psp = mem_.u16(dg, lay_.ds_psp);
        std::uint16_t blocks = u16(ax - psp);
        if (dos_.resize(psp, blocks) != 0)
            return 3;
        return 0;
    }
L029A: // first block of its region/arena is free as a whole
    if (cx == 0)
        goto L0253;
    if (al != 0x8A)
        return 3;
    ds = es = cx;
    if (mem_.u16(ds, 0) != cx || mem_.u16(ds, 6) != u16(~cx))
        return 3;
    bx = ds;
    ax = mem_.u16(ds, 2); // previous region
    cx = mem_.u16(ds, 4); // next region
    if (cx != 0) {
        if (mem_.u16(cx, 2) != bx)
            return 3;
        mem_.set16(cx, 2, ax);
    }
    if (ax != 0) {
        if (mem_.u16(ax, 4) != bx)
            return 3;
        mem_.set16(ax, 4, ax); // sic: should be cx (original bug, 307D:02D4)
    } else {
        if (cw(kCsRegions) != bx)
            return 3;
        set_cw(kCsRegions, ax); // sic: 0 instead of the next region (307D:02E6)
    }
    if (dos_.free(es) != 0) // L02D7
        return 3;
    return 0;
}

// orig: XP01 307D:0300 heap_alloc_internal – DX:AX bytes; result AX (0 = ok, ES = header).
std::uint16_t Heap::alloc_internal(std::uint16_t ax, std::uint16_t dx, std::uint16_t& es_out)
{
    std::uint16_t need, cx, bx, si, di, ds, es = 0, r = 0, ax2;
    std::uint16_t avail = 0; // bp-8: largest DOS block
    std::uint16_t result = 0;
    {
        const unsigned lo = ax + 0x15u;
        const unsigned carry = lo >> 16;
        std::uint8_t dl = static_cast<std::uint8_t>((dx & 0xFF) + (dx >> 8) + carry);
        if (dl != 0) {
            if (((dx & 0xFF00) | dl) & 0xFFF0)
                return 1; // L0663
            dl &= 0x0F;
        }
        need = u16(((lo & 0xFFF0) >> 4) | (static_cast<unsigned>(dl) << 12)); // bp-6
    }
    bx = class_index(need, cx);
    dx = 0;
    if (cw(u16(kCsLists + bx)) == 0)
        goto L0394;
    si = cw(u16(kCsLists + bx));
    ds = si;
    if (need > size(ds))
        goto L0394;
    if (need == size(ds))
        goto L0362;
    cx = si;
    for (;;) { // L034E
        si = cx;
        cx = mem_.u16(ds, 0x10);
        if (cx == 0)
            goto L03B7;
        ds = cx;
        if (need < size(ds))
            continue;
        if (need != size(ds))
            goto L03B7;
        si = cx;
        break;
    }
L0362: // exact fit
    es = si;
    if (pe(shl1(mark(ds))) || unlink(es))
        return 3;
L0372:
    mem_.set8(ds, 0x0A, static_cast<std::uint8_t>(mark(ds) & 0x7F));
    es_out = ds;
    return 0;
L0394: // higher classes: the smallest block of the first non-empty one
    if (cx == 0)
        goto L0406;
    bx = u16(bx + 2);
    for (;;) {
        if (cw(u16(kCsLists + bx)) != dx)
            break;
        bx = u16(bx + 2);
        if (--cx == 0)
            goto L0406;
    }
    ds = cw(u16(kCsLists + bx)); // L0383
    for (;;) {
        si = ds;
        cx = mem_.u16(ds, 0x10);
        if (cx == 0)
            break;
        ds = cx;
    }
L03B7: // split the free block si
    es = ds = si;
    di = need;
    if (pe(shl1(mark(ds))) || unlink(es))
        return 3;
L03CB:
    es = u16(ds + di);
    mem_.set16(es, 0x0A, 0x002A);
    mem_.set16(es, 0x0C, di);
    ax2 = size(ds);
    mem_.set16(ds, 0x0E, di);
    mem_.set8(ds, 0x0A, static_cast<std::uint8_t>(mark(ds) & 0x7F));
    ax2 = u16(ax2 - di);
    mem_.set16(u16(es + ax2), 0x0C, ax2);
    mem_.set16(es, 0x0E, ax2);
    r = release(es);
    es_out = ds;
    return r;
L03AC: // grown block ds (free, not in a list)
    di = need;
    if (di != size(ds))
        goto L03CB;
    goto L0372;

L0406: // grow the arena (program block)
    {
        std::uint16_t blocks = 0xFFFF;
        std::uint16_t seg = 0;
        dos_.alloc(seg, blocks);
        avail = blocks;
    }
    {
        const std::uint16_t dg = cw(kCsDgroup);
        const std::uint16_t psp = mem_.u16(dg, lay_.ds_psp);
        ax2 = u16(mem_.u16(dg, lay_.ds_arena_end) - 1);
        es = ax2;
        cx = prev_size(es);
        bx = need;
        if (cx != 0) {
            dx = u16(ax2 - cx);
            if (mark(dx) & 0x80)
                bx = u16(bx - cx);
        }
        if (bx > avail)
            goto L051D;
        const std::uint16_t want = bx; // pushed
        std::uint16_t blocks;
        {
            const std::uint16_t m = u16(cw(kCsStep) - 1);
            const unsigned t = static_cast<unsigned>(bx) + m;
            if (t <= 0xFFFF && u16(t & ~m) <= avail) {
                bx = u16(t & ~m); // L0462
                blocks = u16(bx + mem_.u16(dg, lay_.ds_arena_end) - psp);
                const std::uint16_t err = dos_.resize(psp, blocks);
                cx = bx;
                if (err == 0)
                    goto L0492;
                cx = want;
                bx = blocks;
            } else { // L044F
                blocks = 0xFFFF;
                dos_.resize(psp, blocks);
                bx = blocks;
                cx = want;
            }
        }
        // L047A
        ax2 = u16(bx + psp - mem_.u16(dg, lay_.ds_arena_end));
        if (cx > ax2)
            goto L051D;
        blocks = bx;
        dos_.resize(psp, blocks);
    L0492:
        ax2 = mem_.u16(dg, lay_.ds_arena_end);
        mem_.set16(dg, lay_.ds_arena_end, u16(ax2 + cx));
        dx = mem_.u16(dg, lay_.ds_arena);
        mem_.set16(dx, 8, u16(ax2 - dx + cx));
        ds = u16(ax2 - 1); // old end block
        es = u16(ds + cx);  // new end block
        mem_.set16(es, 0x0C, cx);
        mem_.set16(ds, 0x0E, cx);
        mem_.set16(es, 0x0E, 0);
        mem_.set16(es, 0x0A, 0x0055);
        const std::uint8_t dl = shl1(mark(ds));
        if (!pe(dl) || !(dl & 0x80))
            return 3; // L0506
        if (dl == 0xB4) { // empty arena head 5Ah
            mem_.set8(ds, 0x0A, 0xD4);
            si = ds;
            goto L03AC;
        }
        dx = u16(ds - prev_size(ds));
        es = dx;
        if (!(mark(es) & 0x80)) {
            mem_.set8(ds, 0x0A, 0xAA);
            si = ds;
            goto L03AC;
        }
        if (unlink(es))
            return 3;
        ax2 = u16(size(es) + cx);
        mem_.set16(es, 0x0E, ax2);
        mem_.set16(u16(dx + ax2), 0x0C, ax2);
        si = es;
        ds = si;
        goto L03AC;
    }

L051D: // grow a region
    cx = cw(kCsRegions);
    if (cx == 0)
        goto L0669;
    for (;;) { // L0524
        ds = cx;
        ax2 = u16(mem_.u16(ds, 8) + cx - 1);
        es = ax2;
        bx = prev_size(es);
        dx = u16(ax2 - bx);
        es = dx;
        if (!(mark(es) & 0x80)) {
            es = ax2;
            bx = 0;
        }
        ax2 = u16(need - bx);
        if (ax2 <= avail) {
            si = ax2;
            di = mem_.u16(ds, 8);
            ax2 = u16(ax2 + di);
            const std::uint16_t unrounded = ax2; // pushed
            const std::uint16_t m = u16(cw(kCsStep) - 1);
            const unsigned t = static_cast<unsigned>(ax2) + m;
            std::uint16_t blocks;
            bool to_max = false;
            if (t <= 0xFFFF && u16(u16(t & ~m) - di) <= avail) {
                bx = u16(t & ~m);
                blocks = bx;
                const std::uint16_t err = dos_.resize(ds, blocks);
                dx = bx; // pushed rounded size
                if (err == 0)
                    goto L05AC;
                bx = blocks;
                to_max = unrounded <= bx;
            } else { // L0592
                blocks = 0xFFFF;
                dos_.resize(ds, blocks);
                bx = blocks;
                to_max = unrounded <= bx;
            }
            if (to_max) { // L05A4
                blocks = bx;
                dos_.resize(ds, blocks);
                dx = bx;
                goto L05AC;
            }
        }
        cx = mem_.u16(ds, 4); // L0584
        if (cx == 0)
            goto L0669;
    }
L05AC:
    bx = mem_.u16(ds, 8); // xchg
    mem_.set16(ds, 8, dx);
    dx = u16(dx - bx);
    ax2 = u16(ds + bx - 1);
    es = ax2; // old end block becomes a used block of the growth
    mem_.set16(es, 0x0E, dx);
    mem_.set8(es, 0x0A, 0x2A);
    ax2 = u16(ax2 + dx);
    es = ax2; // new end block
    mem_.set16(es, 0x0E, ds);
    mem_.set16(es, 0x0C, dx);
    mem_.set16(es, 0x0A, 0x0055);
    bx = dx;
    ds = u16(ax2 - dx);
    es = u16(ds - prev_size(ds));
    if (mark(es) & 0x80) {
        if (unlink(es))
            return 3;
        bx = u16(size(ds) + size(es));
        mem_.set16(es, 0x0E, bx);
        ds = es;
        mem_.set16(u16(ds + bx), 0x0C, bx);
    }
    // L0611
    if (need == bx) {
        mem_.set16(ds, 0x0A, 0x002A);
        es_out = ds;
        return 0;
    }
    bx = u16(bx - need);
    mem_.set16(ds, 0x0E, need);
    mem_.set16(ds, 0x0A, 0x002A);
    dx = u16(ds + need);
    mem_.set16(dx, 0x0C, need);
    mem_.set16(dx, 0x0E, bx);
    mem_.set16(dx, 0x0A, 0x002A);
    mem_.set16(u16(dx + bx), 0x0C, bx);
    r = release(dx);
    es_out = ds;
    return r;

L0669: // new region
    bx = need;
    cx = avail;
    if (bx >= cx)
        return 1;
    bx = u16(bx + 1);
    {
        const std::uint16_t m = u16(cw(kCsStep) - 1);
        const unsigned t = static_cast<unsigned>(bx) + m;
        if (t > 0xFFFF || u16(t & ~m) >= cx)
            bx = cx;
        else
            bx = u16(t & ~m);
    }
    {
        std::uint16_t blocks = bx, seg = 0;
        if (dos_.alloc(seg, blocks) != 0)
            return 4;
        es = ds = seg;
    }
    mem_.set16(ds, 0, ds);
    mem_.set16(ds, 8, bx);
    mem_.set16(ds, 2, 0);
    mem_.set16(ds, 6, u16(~ds));
    mem_.set16(ds, 0x0A, 0x0045);
    mem_.set16(ds, 0x0C, 0);
    bx = u16(bx - 1);
    mem_.set16(ds, 0x0E, bx);
    cx = cw(kCsRegions);
    set_cw(kCsRegions, ds);
    mem_.set16(ds, 4, cx);
    if (cx != 0)
        mem_.set16(cx, 2, es);
    ds = u16(es + bx); // end block
    mem_.set16(ds, 0x0A, 0x0055);
    mem_.set16(ds, 0x0C, bx);
    mem_.set16(ds, 0x0E, es);
    es_out = es;
    if (need == bx)
        return 0;
    bx = u16(bx - need);
    mem_.set16(es, 0x0E, need);
    mem_.set16(ds, 0x0C, bx);
    ds = u16(es + need);
    mem_.set16(ds, 0x0E, bx);
    mem_.set16(ds, 0x0C, need);
    mem_.set16(ds, 0x0A, 0x002A);
    result = release(ds);
    return result;
}

// orig: XP01 307D:0750 mem_alloc – first call: setup (then CS:0756 = 9090h).
FarPtr Heap::alloc(std::uint16_t size)
{
    if (mem_.u16(cs(), kAllocPatch) != 0x9090) {
        setup();
        mem_.set16(cs(), kAllocPatch, 0x9090);
    }
    if (size == 0)
        return hook(0);
    std::uint16_t es = 0;
    const std::uint16_t ax = alloc_internal(size, 0, es);
    if (ax != 0)
        return hook(ax);
    return {0, u16(es + 1)};
}

// orig: XP01 307D:0790 mem_alloc_fill – fills size·16 − 6 bytes (10 beyond the block, sic).
FarPtr Heap::alloc_fill(std::uint16_t size)
{
    if (size == 0)
        return hook(0);
    std::uint16_t es = 0;
    const std::uint16_t ax = alloc_internal(size, 0, es);
    if (ax != 0)
        return hook(ax);
    const auto seg = u16(es + 1);
    const std::uint16_t fill = cw(kCsFill);
    std::uint16_t words = u16((mem_.u16(es, 0x0E) << 3) - 3);
    for (std::uint16_t di = 0; words != 0; --words, di = u16(di + 2))
        mem_.set16(seg, di, fill);
    return {0, seg};
}

// orig: XP01 307D:07D0 mem_alloc_huge_fill – fills (size−1)·16 + 0Ah bytes, 64 KB pieces.
FarPtr Heap::alloc_huge_fill(std::uint32_t size)
{
    const auto lo = u16(size), hi = u16(size >> 16);
    if ((lo | hi) == 0)
        return hook(0);
    std::uint16_t es = 0;
    const std::uint16_t ax = alloc_internal(lo, hi, es);
    if (ax != 0)
        return hook(ax);
    const auto seg = u16(es + 1);
    const std::uint16_t fill = cw(kCsFill);
    std::uint16_t cx = u16(mem_.u16(es, 0x0E) - 1);
    cx = u16(cx << 4 | cx >> 12);
    std::uint16_t chunks = cx & 0x0F;
    cx = u16((cx & 0xFF00) | (((cx & 0xF0) + 0x0A) & 0xFF));
    std::uint16_t s = seg;
    for (; chunks != 0; --chunks, s = u16(s + 0x1000))
        for (unsigned i = 0; i < 0x8000; ++i)
            mem_.set16(s, u16(i * 2), fill);
    for (std::uint16_t w = u16(cx >> 1), di = 0; w != 0; --w, di = u16(di + 2))
        mem_.set16(s, di, fill);
    return {0, seg};
}

// orig: XP01 307D:0720 mem_free
int Heap::free(FarPtr p)
{
    const std::uint16_t ax = check(p, cs());
    if (ax != 0) {
        hook(ax);
        return ax;
    }
    return release(u16(p.seg - 1));
}

// orig: XP01 307D:0840 mem_free2 – like mem_free, but 0 after the release.
int Heap::free2(FarPtr p)
{
    const std::uint16_t ax = check(p, cs());
    if (ax != 0) {
        hook(ax);
        return ax;
    }
    release(u16(p.seg - 1));
    return 0;
}

// orig: XP01 307D:0870 mem_max_free – max(largest free-list block, DOS rest − 2) → bytes.
std::uint32_t Heap::max_free()
{
    if (check({}, 0) != 0)
        return 0;
    std::uint16_t bx = 0x20, list = 0;
    while (bx != 0) {
        bx = u16(bx - 2);
        const std::uint16_t h = cw(u16(kCsLists + bx));
        if (h != 0) {
            list = size(h);
            break;
        }
    }
    std::uint16_t blocks = 0xFFFF, seg = 0;
    if (dos_.alloc(seg, blocks) != 8) {
        hook(4);
        return 0;
    }
    std::uint16_t ax = list;
    if (blocks >= 2 && ax <= u16(blocks - 2))
        ax = u16(blocks - 2);
    if (ax == 0)
        return 0;
    return static_cast<std::uint32_t>(ax - 1) * 16 + 6;
}

} // namespace bifi::core
