// Bi-Fi 2 source port – XP01 module 180C: the dialog machine (speech bubble slots 0 and 1,
// dialog trees, choice menu, events to the room via DS:1EAC). Slot i at DS:1E18 + 4Ah·i
// (slot 0 = player/choices). All slot loops start with "mov si, 2" and decrement first, so
// only slots 1 and 0 exist (a slot 2 would overlap DS:1EAC). Speaker table DS:1DD0 (6 bytes
// each). Doc: docs/modules/dialog.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

namespace {
// Slot fields (relative to DS:1E18 + 4Ah·slot).
constexpr std::uint16_t kTimer = 0x00, kState = 0x02, kSpeaker = 0x04, kX = 0x06, kY = 0x08, kPending = 0x0A,
                        kFixed = 0x0C, kPendX = 0x0E, kPendY = 0x10, kMode = 0x12, kPause = 0x14, kRedraw = 0x16,
                        kMask = 0x18, kFlags = 0x1A, kTreeLo = 0x1C, kTreeHi = 0x1E, kBuf = 0x20, kColours = 0x24,
                        kCursor = 0x28, kTree = 0x2C, kRect = 0x30, kNode = 0x42, kNext = 0x46;
} // namespace

FarPtr Xp01::dlg_slot(std::uint16_t s) const
{
    return {static_cast<std::uint16_t>(0x1E18 + 0x4A * s), ds.seg()};
}

void Xp01::dlg_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot)
{
    if (!ds.ptr(0x1EAC).null())
        far_call(ds.ptr(0x1EAC), {type, a, slot});
}

// orig: XP01 180C:0006 dlg_slot_invalidate (near) – the bubble rectangle becomes dirty.
void Xp01::dlg_slot_invalidate(std::uint16_t s)
{
    const FarPtr r = dlg_slot(s) + kRect;
    dirty_mark(static_cast<std::int16_t>(w(r, 2)), static_cast<std::int16_t>(w(r, 4)), static_cast<std::int16_t>(w(r, 6)),
               static_cast<std::int16_t>(w(r, 8)));
}

// orig: XP01 180C:003A dlg_dirty_panel (near)
void Xp01::dlg_dirty_panel()
{
    dirty_mark(0, 0x80, 0x140, 0x48);
}

// orig: XP01 180C:004D dlg_dirty_choices (near) – menu rectangle down to the highest used line
// among 0…4 (332F:003C; line 5 is not looked at).
void Xp01::dlg_dirty_choices()
{
    const FarPtr t{0x3C, core::ghidra_seg(0x332F)};
    std::int16_t cx = 5;
    for (;;) {
        const std::int16_t ax = cx--;
        if (ax == 0)
            break;
        if (w(t, static_cast<std::uint16_t>(cx << 1)) != 0)
            break;
    }
    if (cx < 0)
        return;
    dirty_mark(static_cast<std::int16_t>(ds.u16(0x58E)), static_cast<std::int16_t>(ds.u16(0x590)),
               static_cast<std::int16_t>(ds.u16(0x592)), static_cast<std::int16_t>(ds.u16(0x594) * (cx + 1)));
}

// orig: XP01 180C:008C dlg_tree_speakers(slot, tree) (near) – speaker mask of the tree (also
// re-arms consumed 9FF0h nodes); the other slot sharing a speaker are stopped (event 6), a
// busy slot 0 or a slot with flag 2 refuses (0). Then event 0; slot 0 dims the panel.
std::uint16_t Xp01::dlg_tree_speakers(std::uint16_t slot, FarPtr tree)
{
    std::uint16_t di = 0;
    FarPtr node = tree + 4;
    for (std::uint16_t n = w(tree, 2); n != 0; --n) {
        const std::uint16_t dx = w(node);
        if (dx & 0xF)
            di |= static_cast<std::uint16_t>(1u << ((dx & 0xF) - 1));
        else if ((dx & 0x9FF0) == 0x9FF0)
            setw(node, 0, dx & 0x7FFF);
        node.off = static_cast<std::uint16_t>(node.off + 8);
    }
    setw(dlg_slot(slot), kMask, di);
    for (std::uint16_t si = 2; si-- != 0;) {
        if (si == slot)
            continue;
        const FarPtr o = dlg_slot(si);
        if (static_cast<std::int16_t>(w(o, kState)) <= 0 || !(w(o, kMask) & di))
            continue;
        if (si == 0 || (w(o, kFlags) & 2))
            return 0;
        dlg_slot_invalidate(si);
        setptr(o, kNode, {});
        setw(o, kState, 0);
        setw(o, kPending, 0);
        setw(o, kTimer, 0);
        dlg_event(6, w(o, kMask), si);
    }
    dlg_event(0, di, slot);
    if (slot == 0)
        panel_mode_set(1);
    return 1;
}

// orig: XP01 180C:01B6 dlg_text_ctrl(slot, text) (near) – control codes of one bubble (up to
// \0 or \r): event 8 at the start, 9 at the end; 03 1/03 2 flags of slot 0 (DS:1E32), 03 3/4
// reading speed ±1 (returned), 03 n otherwise DS:1766 = n and event 7.
std::int16_t Xp01::dlg_text_ctrl(std::uint16_t slot, FarPtr text)
{
    std::int16_t di = 0;
    if (slot == 0)
        ds.set16(0x1E32, 0);
    dlg_event(8, w(dlg_slot(slot), kSpeaker), slot);
    for (;;) {
        const std::uint8_t c = b(text);
        text.off = static_cast<std::uint16_t>(text.off + 1);
        if (c > 0xD)
            continue;
        switch (c) {
        case 0:
        case 0xD:
            dlg_event(9, w(dlg_slot(slot), kSpeaker), slot);
            return di;
        case 1:
        case 2:
            text.off = static_cast<std::uint16_t>(text.off + 1);
            break;
        case 3: {
            const std::uint8_t n = b(text);
            text.off = static_cast<std::uint16_t>(text.off + 1);
            switch (n) {
            case 1:
                if (slot == 0) {
                    ds.set16(0x1EC2, 0);
                    ds.set16(0x1E32, ds.u16(0x1E32) | 1);
                }
                break;
            case 2:
                if (slot == 0)
                    ds.set16(0x1E32, ds.u16(0x1E32) | 2);
                break;
            case 3:
                ++di;
                break;
            case 4:
                --di;
                break;
            default:
                ds.set16(0x1766, n);
                dlg_event(7, ds.u16(0x1766), slot);
                break;
            }
            break;
        }
        default:
            break;
        }
    }
}

// orig: XP01 180C:02A4 dlg_bubble_pos(slot, speaker) (near) – anchor of the speaker (table
// DS:1DD0: kind & 0Fh: 0 fixed x/y, 1/2 sprite (top centre, scaled), 3 mouse; & 30h: 00
// above, 10h below the sprite, 20h above (mode 1), 30h centred); 1 if it moved.
std::uint16_t Xp01::dlg_bubble_pos(std::uint16_t slot, std::uint16_t speaker)
{
    const FarPtr e{static_cast<std::uint16_t>(0x1DD0 + 6 * speaker), ds.seg()};
    // UNVERIFIED: for kind > 3 the original uses stale registers/locals; the port keeps the
    // values of the previous call.
    std::int16_t& x = dlg_pos_x;
    std::int16_t& y = dlg_pos_y;
    std::int16_t& h = dlg_pos_h;
    switch (w(e) & 0xF) {
    case 0:
        x = static_cast<std::int16_t>(w(e, 2));
        y = static_cast<std::int16_t>(w(e, 4));
        h = 0;
        break;
    case 1:
    case 2: {
        const FarPtr spr = ptr(e, 2);
        x = static_cast<std::int16_t>(w(spr, 4));
        y = static_cast<std::int16_t>(w(spr, 6));
        const FarPtr tbl = ds.ptr(static_cast<std::uint16_t>(0x2D24 + (b(spr, 8) << 2)));
        const FarPtr img = ptr(tbl, static_cast<std::uint16_t>(w(spr, 0xA) << 2));
        auto iw = static_cast<std::int16_t>(w(img));
        h = static_cast<std::int16_t>(w(img, 2));
        auto scale = [](std::int16_t v, std::uint16_t s) {
            const auto p = tc_lxmul(static_cast<std::uint32_t>(static_cast<std::int32_t>(v)), s);
            return static_cast<std::int16_t>(tc_lxrsh(p, 8) & 0xFFFF);
        };
        if (w(spr, 0xE) != 0 && w(spr, 0xE) != 0x100)
            iw = scale(iw, w(spr, 0xE));
        if (w(spr, 0x10) != 0 && w(spr, 0x10) != 0x100)
            h = scale(h, w(spr, 0x10));
        switch (b(spr, 3)) {
        case 0:
            x = static_cast<std::int16_t>(x + (iw >> 1));
            break;
        case 1:
            y = static_cast<std::int16_t>(y - (h >> 1));
            break;
        case 2:
            y = static_cast<std::int16_t>(y - h);
            break;
        default:
            break;
        }
        break;
    }
    case 3:
        x = static_cast<std::int16_t>(ds.u16(0x19AC));
        y = static_cast<std::int16_t>(ds.u16(0x19AE));
        h = 0;
        break;
    default:
        break;
    }
    const FarPtr s = dlg_slot(slot);
    switch (w(e) & 0x30) { // table CS:0477
    case 0x00:
        setw(s, kMode, 0);
        break;
    case 0x10:
        y = static_cast<std::int16_t>(y + h);
        setw(s, kMode, 2);
        break;
    case 0x20:
        setw(s, kMode, 1);
        break;
    case 0x30:
        y = static_cast<std::int16_t>(y + (h >> 1));
        setw(s, kMode, 3);
        break;
    default:
        break;
    }
    const std::uint16_t moved = (w(s, kX) != static_cast<std::uint16_t>(x) || w(s, kY) != static_cast<std::uint16_t>(y)) ? 1 : 0;
    setw(s, kX, static_cast<std::uint16_t>(x));
    setw(s, kY, static_cast<std::uint16_t>(y));
    return moved;
}

// orig: XP01 180C:048F dlg_bubble_follow(slot) (near) – a moving speaker (kind 1/2) drags
// its bubble along. Original quirk: the bubble is laid out again from the start of the text
// buffer (+20), not from the current bubble.
void Xp01::dlg_bubble_follow(std::uint16_t slot)
{
    const FarPtr s = dlg_slot(slot);
    if (static_cast<std::int16_t>(w(s, kState)) < 3)
        return;
    const std::uint16_t k = ds.u16(static_cast<std::uint16_t>(0x1DD0 + 6 * w(s, kSpeaker))) & 0xF;
    if (k != 1 && k != 2)
        return;
    dlg_slot_invalidate(slot);
    if (dlg_bubble_pos(slot, w(s, kSpeaker)) == 0)
        return;
    bubble_layout(ptr(s, kBuf), static_cast<std::int16_t>(w(s, kX)), static_cast<std::int16_t>(w(s, kY)), ptr(s, kColours),
                  w(s, kMode), s + kRect);
    rect_clamp_into(0, 0, 0x140, 0x80, s + kRect);
    dlg_slot_invalidate(slot);
}

// orig: XP01 180C:0549 dlg_slot_clear (near) – no tree; slot 0 also drops the choice zone.
void Xp01::dlg_slot_clear(std::uint16_t slot)
{
    setptr(dlg_slot(slot), kTree, {});
    if (slot == 0) {
        zone_remove_checked({0x2A, core::ghidra_seg(0x332F)});
        cursor_refresh_shape();
    }
}

// orig: XP01 180C:0579 dlg_start_tree(tree, slot) (near) – tree >= 0: room DLG (DS:2D00);
// ~tree < 4000h: DIALOG 1 (DS:1F46); else DIALOG 0 (DS:1F42) entry ~tree − 4000h.
std::uint16_t Xp01::dlg_start_tree(std::int16_t tree, std::uint16_t slot)
{
    dlg_slot_clear(slot);
    FarPtr tbl;
    std::uint16_t idx;
    if (tree >= 0) {
        idx = static_cast<std::uint16_t>(tree);
        tbl = ds.ptr(0x2D00);
    } else {
        const auto t = static_cast<std::uint16_t>(~tree);
        if (static_cast<std::int16_t>(t) >= 0x4000) {
            idx = static_cast<std::uint16_t>(t + 0xC000);
            tbl = ds.ptr(0x1F42);
        } else {
            idx = t;
            tbl = ds.ptr(0x1F46);
        }
    }
    const FarPtr s = dlg_slot(slot);
    setptr(s, kTree, ptr(tbl, static_cast<std::uint16_t>(idx << 2)));
    if (ptr(s, kTree).null())
        return 0;
    return dlg_tree_speakers(slot, ptr(s, kTree));
}

// orig: XP01 180C:05F8 dlg_set_mode(m) (near) – cursor shape m in three frames (DS:1EB8).
void Xp01::dlg_set_mode(std::uint16_t m)
{
    if (ds.u16(0x1EBC) != m && ds.u16(0x1EBA) != m) {
        ds.set16(0x1EBA, m);
        ds.set16(0x1EB8, 3);
    }
}

// orig: XP01 180C:0616 dlg_mode_default (near)
void Xp01::dlg_mode_default()
{
    dlg_set_mode(ds.u16(0x1EC0) != 0 ? 1 : 2);
}

// orig: XP01 180C:0628 dlg_slot_stop (near) – slot idle; slot 0 brings the panel back.
void Xp01::dlg_slot_stop(std::uint16_t slot)
{
    const FarPtr s = dlg_slot(slot);
    setptr(s, kNode, {});
    setw(s, kState, 0);
    setw(s, kTimer, 0);
    if (slot == 0) {
        panel_show(1);
        dlg_mode_default();
    }
}

// orig: XP01 180C:0666 dlg_count_chars(text) (near) – characters of the bubble (lines up to
// \n, spacing 1) plus line breaks − 1.
std::int16_t Xp01::dlg_count_chars(FarPtr text)
{
    std::int16_t si = -1;
    for (;;) {
        const auto ax = static_cast<std::uint16_t>(text_measure(text, 0xFFFF, 1));
        text.off = static_cast<std::uint16_t>(text.off + ax);
        si = static_cast<std::int16_t>(si + ax + 1);
        const std::uint8_t c = b(text);
        text.off = static_cast<std::uint16_t>(text.off + 1);
        if (c != 0x0A)
            return si;
    }
}

// orig: XP01 180C:069D dlg_next_bubble(slot) (near) – next bubble of the slot text (up to
// \r): layout, clamp into 320×128, display time (docs/formats/resources.md); \r alone = an
// empty pause bubble of DS:175C. 0 at the end of the text.
std::int16_t Xp01::dlg_next_bubble(std::uint16_t slot)
{
    const FarPtr s = dlg_slot(slot);
    setw(s, kPause, 0);
    if (b(ptr(s, kCursor)) == 0)
        return 0;
    if (b(ptr(s, kCursor)) == 0x0D) {
        setw(s, kCursor, static_cast<std::uint16_t>(w(s, kCursor) + 1));
        if (b(ptr(s, kCursor)) == 0)
            return 0;
        setw(s, kPause, 1);
        setw(s, kTimer, ds.u16(0x175C));
        return 1;
    }
    const std::int16_t speed = dlg_text_ctrl(slot, ptr(s, kCursor));
    dlg_bubble_pos(slot, w(s, kSpeaker));
    std::int16_t di = bubble_layout(ptr(s, kCursor), static_cast<std::int16_t>(w(s, kX)), static_cast<std::int16_t>(w(s, kY)),
                                    ptr(s, kColours), w(s, kMode), s + kRect);
    if (di == 0)
        return 0;
    rect_clamp_into(0, 0, 0x140, 0x80, s + kRect);
    std::int16_t n2 = dlg_count_chars(ptr(s, kCursor));
    if (w(s, kFixed) != 0) {
        setw(s, kTimer, w(s, kFixed));
    } else {
        if (slot == 0)
            panel_mode_set(1);
        if (n2 > 1000)
            n2 = 1000;
        const auto c0 = static_cast<std::int16_t>(ds.u16(0x175C));
        di = static_cast<std::int16_t>(static_cast<std::int16_t>(ds.u16(0x175E)) * di + c0);
        di = static_cast<std::int16_t>(di + (static_cast<std::int16_t>(static_cast<std::int16_t>(ds.u16(0x1760)) * n2) >> 5));
        if (speed > -8)
            di = static_cast<std::int16_t>(static_cast<std::int16_t>(di * static_cast<std::int16_t>(speed + 8)) >> 3);
        else
            di = c0;
        if (di > static_cast<std::int16_t>(ds.u16(0x1762)))
            di = static_cast<std::int16_t>(ds.u16(0x1762));
        if (di < c0)
            di = c0;
        setw(s, kTimer, static_cast<std::uint16_t>(di));
    }
    setw(s, kCursor, static_cast<std::uint16_t>(w(s, kCursor) + n2));
    if (b(ptr(s, kCursor)) == 0x0D)
        setw(s, kCursor, static_cast<std::uint16_t>(w(s, kCursor) + 1));
    setw(s, kRedraw, w(s, kRedraw) | 1);
    return n2;
}

// orig: XP01 180C:086D dlg_prepare_text(slot, speaker, flags, text) (near) – flag 2000h sets
// the marker DS:2BEA[(flags & FF0h) >> 4]; text expanded into the slot buffer (DS:1EC4 bytes);
// colours 332F:(9 + 3·speaker); state 4.
void Xp01::dlg_prepare_text(std::uint16_t slot, std::uint16_t speaker, std::uint16_t flags, FarPtr text)
{
    const FarPtr s = dlg_slot(slot);
    if ((flags & 0x3000) == 0x2000)
        ds.set8(static_cast<std::uint16_t>(0x2BEA + ((flags & 0xFF0) >> 4)), 1);
    std::uint16_t n = 0;
    if (!text.null())
        n = static_cast<std::uint16_t>(text_expand({0x1768, ds.seg()}, text, ptr(s, kBuf), ds.u16(0x1EC4)) >> 16);
    setb(ptr(s, kBuf) + n, 0, 0);
    setptr(s, kColours, {static_cast<std::uint16_t>(speaker * 3 + 9), core::ghidra_seg(0x332F)});
    setptr(s, kCursor, ptr(s, kBuf));
    setw(s, kSpeaker, speaker);
    setw(s, kState, 4);
    setw(s, kMode, 0);
    dlg_bubble_pos(slot, speaker);
}

// orig: XP01 180C:0932 dlg_step(slot, force_player) (near) – processes nodes from +46 until
// a bubble is shown: event 4 for nodes with an event value; choice nodes (speaker 0) offer
// the options of the previous next list DS:1EB0 (consumed/hidden ones skipped; one option is
// taken directly, several build the menu, state 5); the first entry of the node's next list
// is the next node. Returns the slot state (0 if nothing is left).
std::uint16_t Xp01::dlg_step(std::uint16_t slot, std::uint16_t force)
{
    const FarPtr s = dlg_slot(slot);
    auto node_of = [&](std::uint16_t idx) { return ptr(s, kTree) + static_cast<std::uint16_t>((idx << 3) + 4); };
    auto event4 = [&](FarPtr node) {
        if (w(node, 2) != 0) {
            ds.set16(0x1764, w(node, 2));
            dlg_event(4, ds.u16(0x1764), slot);
        }
    };
    auto rel = [&](FarPtr node, std::uint16_t o) { return w(node, o) != 0 ? ptr(s, kTree) + w(node, o) : FarPtr{}; };
    std::uint16_t shown = 0;
    for (;;) {
        setptr(s, kNode, ptr(s, kNext));
        if (ptr(s, kNode).null())
            return 0;
        FarPtr node = ptr(s, kNode);
        std::uint16_t si = w(node);
        if (force != 0)
            si = static_cast<std::uint16_t>((si & 0xFFF0) | 1);
        if (si & 0xF)
            event4(node);
        FarPtr next = rel(node, 6);
        FarPtr text = rel(node, 4);
        bool speak = false;
        std::uint16_t speaker = 0;
        if ((si & 0xF) == 0) {
            const FarPtr list = ds.ptr(0x1EB0);
            if (list.null()) {
                dlg_slot_clear(slot);
                return 0;
            }
            ds.set16(0x1EC6, 0);
            for (std::uint16_t i = 0; static_cast<std::int16_t>(w(list)) > static_cast<std::int16_t>(i); ++i) {
                const FarPtr o = node_of(w(list, static_cast<std::uint16_t>(2 + (i << 1))));
                const std::uint16_t f = w(o);
                if (f & 0x8000)
                    continue;
                if ((f & 0x1000) && ds.u8(static_cast<std::uint16_t>(0x2BEA + ((f & 0xFF0) >> 4))) != 0) {
                    setw(o, 0, w(o) | 0x8000);
                    continue;
                }
                ds.set16(static_cast<std::uint16_t>(0x1D62 + (ds.u16(0x1EC6) << 1)), i);
                ds.set16(0x1EC6, static_cast<std::uint16_t>(ds.u16(0x1EC6) + 1));
            }
            const auto count = static_cast<std::int16_t>(ds.u16(0x1EC6));
            if (count > 1) {
                dlg_event(8, 0xFFFF, slot);
                panel_reset(1);
                FarPtr buf = ptr(s, kBuf);
                std::uint16_t used = 0;
                ds.set16(0x1EC8, 0);
                const FarPtr menu{0x58A, ds.seg()};
                menu_clear(menu);
                for (std::int16_t i = 0; i < static_cast<std::int16_t>(ds.u16(0x1EC6)); ++i) {
                    const std::uint16_t k = w(list, static_cast<std::uint16_t>(2 + (ds.u16(static_cast<std::uint16_t>(0x1D62 + (i << 1))) << 1)));
                    const FarPtr o = ptr(s, kTree) + static_cast<std::uint16_t>(k << 3);
                    const FarPtr t = ptr(s, kTree) + w(o, 8);
                    // Original bug: when the options together exceed DS:1EC4 bytes, the
                    // remaining size wraps to FFFFh and text_expand overruns the buffer.
                    auto n = static_cast<std::uint16_t>(
                        text_expand({0x1768, ds.seg()}, t, buf, static_cast<std::uint16_t>(ds.u16(0x1EC4) - used)) >> 16);
                    setb(buf + n, 0, 0);
                    ++n;
                    menu_add_option(menu, buf);
                    used = static_cast<std::uint16_t>(used + n);
                    buf.off = static_cast<std::uint16_t>(buf.off + n);
                }
                setw(s, kState, 5);
                setw(s, kRedraw, w(s, kRedraw) | 2);
                dlg_event(9, 0xFFFF, slot);
                dlg_event(3, 0, slot);
                zone_remove({0x2A, core::ghidra_seg(0x332F)});
                ++shown;
                if (shown != 0)
                    return w(s, kState);
                continue;
            }
            if (count == 0)
                return 0;
            setptr(s, kNode, node_of(w(list, static_cast<std::uint16_t>(2 + (ds.u16(0x1D62) << 1)))));
            node = ptr(s, kNode);
            si = w(node);
            event4(node);
            next = rel(node, 6);
            text = rel(node, 4);
            if (si == 0x1FF0)
                setw(node, 0, w(node) | 0x8000);
            event4(node);
            speak = true; // 0D5A: the player says the option
        } else if ((si & 0xF) == 1) {
            speak = true;
        }
        std::int16_t r;
        if (speak) {
            dlg_prepare_text(slot, 0, si, text);
            r = dlg_next_bubble(slot);
            if (r != 0) {
                dlg_set_mode(4);
                dlg_event(1, slot, slot);
                ++shown;
            }
        } else {
            speaker = static_cast<std::uint16_t>((si & 0xF) - 1);
            dlg_prepare_text(slot, speaker, si, text);
            r = dlg_next_bubble(slot);
            if (r != 0) {
                if (slot == 0)
                    dlg_set_mode(3);
                dlg_event(2, speaker, slot);
                ++shown;
            }
        }
        ds.set_ptr(0x1EB0, next);
        if (next.null()) {
            setptr(s, kNext, {});
            dlg_slot_clear(slot);
            return w(s, kState);
        }
        setptr(s, kNext, node_of(w(next, 2)));
        if (shown != 0)
            return w(s, kState);
    }
}

// orig: XP01 180C:0E47 dlg_choose (near) – takes option DS:1EC8 (1-based) of the menu: its
// node becomes the next one of slot 0, spoken by the player.
void Xp01::dlg_choose()
{
    zone_remove_checked({0x2A, core::ghidra_seg(0x332F)});
    cursor_refresh_shape();
    const std::uint16_t i = ds.u16(static_cast<std::uint16_t>(0x1D60 + (ds.u16(0x1EC8) << 1)));
    const std::uint16_t k = w(ds.ptr(0x1EB0), static_cast<std::uint16_t>(2 + (i << 1)));
    const FarPtr s = dlg_slot(0);
    const FarPtr node = ptr(s, kTree) + static_cast<std::uint16_t>((k << 3) + 4);
    setptr(s, kNext, node);
    if (w(node) == 0x1FF0)
        setw(node, 0, w(node) | 0x8000);
    panel_mode_set(1);
    dlg_step(0, 1);
}

// orig: XP01 180C:0EAB dlg_init(flag) – DS:1EC0 = flag; text buffers of slots 0/1 at
// *DS:2BE6 + i·(DS:176C / 2); cursor shape default; dialogs disabled.
void Xp01::dlg_init(std::uint16_t flag)
{
    ds.set16(0x1EC0, flag);
    ds.set16(0x1EC4, static_cast<std::uint16_t>(static_cast<std::int16_t>(ds.u16(0x176C)) / 2));
    for (std::uint16_t di = 2; di-- != 0;) {
        dlg_slot_clear(di);
        const FarPtr s = dlg_slot(di);
        setw(s, kState, 0);
        setw(s, kPending, 0);
        FarPtr buf = ds.ptr(0x2BE6);
        buf.off = static_cast<std::uint16_t>(buf.off + static_cast<std::uint16_t>(di * ds.u16(0x1EC4)));
        setptr(s, kBuf, buf);
    }
    dlg_mode_default();
    cursor_set_select(ds.u16(0x1EBA));
    ds.set16(0x1EB8, 0);
    ds.set16(0x1EBE, 0);
}

// orig: XP01 180C:0F22 dlg_input – input while slot 0 talks (state 3/4: a click or key cuts
// the time to 28h unless flags 8003h, key 403h with DS:1F38 bit 1 ends it; 1) or shows the
// menu (state 1/5: hover zone 200h selects, keys 105h/106h move (wrapping, cursor follows),
// space/101h/click choose; 2). 0 without dialog, −1 in state 2.
std::int16_t Xp01::dlg_input()
{
    const std::uint16_t st = ds.u16(0x1E1A);
    const auto ev = static_cast<std::int16_t>(ds.u16(0x19A6));
    if (st == 0)
        return 0;
    if (st == 2)
        return -1;
    if (st == 3 || st == 4) {
        bool shorten = ev >= 5 && ev <= 7;
        if (ev == -1) {
            if ((ds.u16(0x1F38) & 2) && ds.u16(0x19AA) == 0x403)
                dlg_slot_end(0);
            else
                shorten = true;
        }
        if (shorten && !(ds.u16(0x1E32) & 0x8003) && static_cast<std::int16_t>(ds.u16(0x1E18)) > 0x28)
            ds.set16(0x1E18, 0x28);
        ds.set16(0x19A6, 0);
        return 1;
    }
    const FarPtr z = ds.ptr(0x19B8);
    if (!z.null() && w(z, 0x10) == 0x200) {
        const auto line = static_cast<std::int16_t>(static_cast<std::int16_t>(ds.u16(0x19B6)) /
                                                    static_cast<std::int16_t>(ds.u16(0x594)));
        const std::uint16_t dx = w(ds.ptr(0x596), static_cast<std::uint16_t>(line << 1));
        if (dx != ds.u16(0x58C)) {
            ds.set16(0x58C, dx);
            ds.set16(0x1E2E, ds.u16(0x1E2E) | 4);
        }
    } else if (ds.u16(0x58C) != 0) {
        ds.set16(0x58C, 0);
        ds.set16(0x1E2E, ds.u16(0x1E2E) | 4);
    }
    bool moved = false;
    if (ev == -1) {
        switch (ds.u16(0x19AA)) { // table CS:10C9
        case 0x20:
        case 0x101:
            ds.set16(0x1EC8, ds.u16(0x58C));
            break;
        case 0x105:
            moved = true;
            ds.set16(0x58C, static_cast<std::uint16_t>(ds.u16(0x58C) + 1));
            if (static_cast<std::int16_t>(ds.u16(0x58C)) > static_cast<std::int16_t>(ds.u16(0x1EC6)))
                ds.set16(0x58C, 1);
            break;
        case 0x106:
            moved = true;
            ds.set16(0x58C, static_cast<std::uint16_t>(ds.u16(0x58C) - 1));
            if (static_cast<std::int16_t>(ds.u16(0x58C)) <= 0)
                ds.set16(0x58C, ds.u16(0x1EC6));
            break;
        default:
            break;
        }
    } else if (ev >= 5 && ev <= 7) {
        ds.set16(0x1EC8, ds.u16(0x58C));
    }
    ds.set16(0x19A6, 0);
    if (moved) {
        const auto sel = static_cast<std::int16_t>(ds.u16(0x58C));
        auto dx = static_cast<std::int16_t>(ds.u16(0x58A));
        std::int16_t si = dx;
        for (;;) {
            const std::int16_t ax = dx--;
            if (ax == 0)
                break;
            const auto v = static_cast<std::int16_t>(w(ds.ptr(0x596), static_cast<std::uint16_t>(dx << 1)));
            if (v == 0) {
                si = dx;
                continue;
            }
            if (v > sel)
                si = dx;
            if (v < sel)
                break;
        }
        ++dx;
        const auto y = static_cast<std::int16_t>(
            (static_cast<std::int16_t>(static_cast<std::int16_t>(si + dx) * static_cast<std::int16_t>(ds.u16(0x594))) >> 1) +
            static_cast<std::int16_t>(ds.u16(0x590)));
        cursor_set_pos(static_cast<std::int16_t>(ds.u16(0x58E) + ds.u16(0x592) - 3), y);
        ds.set16(0x1E2E, ds.u16(0x1E2E) | 4);
    }
    if (ds.u16(0x1EC8) != 0)
        dlg_choose();
    return 2;
}

// orig: XP01 180C:1109 dialog_update(dt) – cursor shape countdown DS:1EB8; while dialogs are
// disabled (DS:1EBE = 0) only the state of slot 0 is reported. Otherwise slots 1, 0: the
// time runs down (paused slots wait), at 0 per state (table CS:1476) the next bubble/node,
// the end (event 5, queue DS:1D6C/1D6E for slot 0, random tree for slots with flag 1), then
// a pending state is taken over (table CS:146E). Returns 0 / −1 (state 2) / 2 (menu) / 1.
std::int16_t Xp01::dialog_update(std::int16_t dt)
{
    if (ds.u16(0x1EB8) != 0) {
        ds.set16(0x1EB8, static_cast<std::uint16_t>(ds.u16(0x1EB8) - 1));
        if (ds.u16(0x1EB8) == 0)
            cursor_set_select(ds.u16(0x1EBA));
    }
    auto result = [](std::uint16_t st) -> std::int16_t {
        if (st == 0)
            return 0;
        if (st == 2)
            return -1;
        if (st == 5)
            return 2;
        return 1;
    };
    if (ds.u16(0x1EBE) == 0) {
        std::uint16_t dx = ds.u16(0x1E1A);
        if (static_cast<std::int16_t>(dx) < static_cast<std::int16_t>(ds.u16(0x1E22)))
            dx = ds.u16(0x1E22);
        return result(dx);
    }
    for (std::uint16_t si = 2; si-- != 0;) {
        const FarPtr s = dlg_slot(si);
        if ((w(s, kFlags) & 0x8000) && static_cast<std::int16_t>(w(s, kTimer)) > 0)
            continue;
        setw(s, kTimer, static_cast<std::uint16_t>(w(s, kTimer) - dt));
        if (static_cast<std::int16_t>(w(s, kTimer)) <= 0) {
            switch (w(s, kState)) { // table CS:1476
            case 0:
                setw(s, kTimer, 0);
                break;
            case 1:
                break;
            case 2:
                dlg_slot_invalidate(si);
                if (w(s, kPending) != 2)
                    setw(s, kFixed, 0);
                setw(s, kState, 0);
                setw(s, kTimer, 0);
                break;
            case 3:
                dlg_slot_invalidate(si);
                if (w(s, kPending) != 0 || dlg_next_bubble(si) == 0)
                    dlg_slot_stop(si);
                break;
            case 4:
                if (si == 0 && (ds.u16(0x1E32) & 1) && ds.u16(0x1E22) == 0) {
                    ds.set16(0x1E18, 0x7FFF);
                    break;
                }
                dlg_slot_invalidate(si);
                if (w(s, kPending) != 0) {
                    dlg_slot_stop(si);
                    dlg_event(6, si, si);
                    break;
                }
                if (dlg_next_bubble(si) != 0 || dlg_step(si, 0) != 0)
                    break;
                dlg_slot_stop(si);
                dlg_event(5, si, si);
                if (si == 0) {
                    if (ds.u16(0x1D6E) == 0)
                        break;
                    ds.set16(0x1D6E, static_cast<std::uint16_t>(ds.u16(0x1D6E) - 1));
                    const std::uint16_t q = ds.u16(0x1D6C);
                    if (ds.u16(static_cast<std::uint16_t>(0x1D70 + (q << 1))) != 0)
                        break;
                    if (dlg_start_tree(static_cast<std::int16_t>(ds.u16(static_cast<std::uint16_t>(0x1D90 + (q << 2)))), 0) != 0) {
                        setptr(s, kNext, ptr(s, kTree) + 4);
                        setw(s, kPending, 4);
                    }
                    ds.set16(0x1D6C, static_cast<std::uint16_t>((ds.u16(0x1D6C) + 1) & 0xF));
                } else if (w(s, kFlags) & 1) {
                    std::uint16_t t;
                    if (static_cast<std::int16_t>(w(s, kTreeLo)) < static_cast<std::int16_t>(w(s, kTreeHi)))
                        t = rnd_range(w(s, kTreeLo), w(s, kTreeHi));
                    else
                        t = w(s, kTreeLo);
                    if (dlg_start_tree(static_cast<std::int16_t>(t), si) != 0) {
                        setptr(s, kNext, ptr(s, kTree) + 4);
                        setw(s, kPending, 4);
                    }
                }
                break;
            case 5:
                setw(s, kTimer, 0x7FFF);
                break;
            default:
                break;
            }
        }
        const std::uint16_t p = w(s, kPending);
        if (p == 0 || p == w(s, kState))
            continue;
        setw(s, kState, p);
        setw(s, kPending, 0);
        setw(s, kX, w(s, kPendX));
        setw(s, kY, w(s, kPendY));
        setptr(s, kCursor, ptr(s, kBuf));
        switch (p) { // table CS:146E
        case 3:
            if (si == 0) {
                panel_mode_set(1);
                dlg_set_mode(4);
            }
            [[fallthrough]];
        case 2:
            if (dlg_next_bubble(si) == 0)
                dlg_slot_stop(si);
            break;
        case 4:
            setptr(s, kNode, {});
            dlg_step(si, 0);
            break;
        default:
            dlg_slot_stop(si);
            break;
        }
    }
    return result(ds.u16(0x1E1A));
}

// orig: XP01 180C:1482 dlg_slot_draw (near) – the bubble into the engine buffer when marked
// (+16 bit 0) or its area is dirty; not while paused or for a pause bubble.
void Xp01::dlg_slot_draw(std::uint16_t slot)
{
    const FarPtr s = dlg_slot(slot);
    if (w(s, kFlags) & 0x8000)
        return;
    if (w(s, kPause) == 0) {
        const FarPtr r = s + kRect;
        if ((w(s, kRedraw) & 1) ||
            dirty_test(static_cast<std::int16_t>(w(r, 2)), static_cast<std::int16_t>(w(r, 4)),
                       static_cast<std::int16_t>(w(r, 6)), static_cast<std::int16_t>(w(r, 8))) != 0) {
            engine_buffer_reset();
            setw(ds.ptr(0x2CEE), 6, 0x80);
            bubble_draw(r);
        }
        if (w(s, kRedraw) & 1)
            dlg_slot_invalidate(slot);
    }
    setw(s, kRedraw, 0);
}

// orig: XP01 180C:154C dlg_menu_draw (near) – +16 bit 1: dimmed panel and the whole menu;
// bit 2: only the menu (selection changed).
void Xp01::dlg_menu_draw()
{
    const std::uint16_t f = ds.u16(0x1E2E);
    if (f & 2) {
        panel_draw_dimmed();
        engine_buffer_reset();
        setw(ds.ptr(0x2CEE), 6, 0xC8);
        menu_draw({0x58A, ds.seg()});
        dlg_dirty_panel();
    } else if (f & 4) {
        engine_buffer_reset();
        setw(ds.ptr(0x2CEE), 6, 0xC8);
        menu_draw({0x58A, ds.seg()});
        dlg_dirty_choices();
    }
    ds.set16(0x1E2E, 0);
}

// orig: XP01 180C:15F2 dialog_draw – bubbles of slots 1, 0 (not while a state change is
// pending), the menu of slot 0; returns the kind of the last slot drawn (0 / −1 / 2 / 1).
std::int16_t Xp01::dialog_draw()
{
    std::int16_t dx = 0;
    for (std::uint16_t si = 2; si-- != 0;) {
        const FarPtr s = dlg_slot(si);
        if (w(s, kPending) != 0)
            continue;
        switch (w(s, kState)) {
        case 0:
            dx = 0;
            break;
        case 2:
            dlg_slot_draw(si);
            dx = -1;
            break;
        case 5:
            if (si == 0) {
                dlg_menu_draw();
                dx = 2;
            }
            break;
        default:
            dlg_slot_draw(si);
            dx = 1;
            break;
        }
    }
    return dx;
}

// orig: XP01 180C:164C dlg_say(tree) – slot 0 speaks the tree now (queue emptied); returns
// the node count of the tree (read even if it could not be started).
std::uint16_t Xp01::dlg_say(std::int16_t tree)
{
    if (dlg_start_tree(tree, 0) != 0) {
        ds.set16(0x1D6E, 0);
        const FarPtr s = dlg_slot(0);
        setptr(s, kNext, ptr(s, kTree) + 4);
        setw(s, kPending, 4);
        ds.set16(0x1E32, 0);
        setw(s, kTimer, 0);
        setw(s, kFixed, 0);
        dialog_update(0);
    }
    return w(ds.ptr(0x1E44), 2);
}

// orig: XP01 180C:169E dlg_say_queued(tree) – like dlg_say; while slot 0 is busy (state or
// pending >= 4) the tree goes into the ring DS:1D90 (16 entries, −1; 0 if full).
std::uint16_t Xp01::dlg_say_queued(std::int16_t tree)
{
    if (static_cast<std::int16_t>(ds.u16(0x1E1A)) >= 4 || static_cast<std::int16_t>(ds.u16(0x1E22)) >= 4) {
        if (static_cast<std::int16_t>(ds.u16(0x1D6E)) >= 0x10)
            return 0;
        const auto cx = static_cast<std::uint16_t>((ds.u16(0x1D6E) + ds.u16(0x1D6C)) & 0xF);
        ds.set16(0x1D6E, static_cast<std::uint16_t>(ds.u16(0x1D6E) + 1));
        ds.set16(static_cast<std::uint16_t>(0x1D70 + (cx << 1)), 0);
        ds.set16(static_cast<std::uint16_t>(0x1D90 + (cx << 2)), static_cast<std::uint16_t>(tree));
        return 0xFFFF;
    }
    if (dlg_start_tree(tree, 0) != 0) {
        const FarPtr s = dlg_slot(0);
        setptr(s, kNext, ptr(s, kTree) + 4);
        setw(s, kPending, 4);
        setw(s, kTimer, 0);
        setw(s, kFixed, 0);
        ds.set16(0x1E32, 0);
        dialog_update(0);
    }
    return w(ds.ptr(0x1E44), 2);
}

// orig: XP01 180C:172D dlg_show_text(s, mode, …) – text in slot 0 (speaker 11, DS:1E12), shown
// until ended (time 7FFFh); mode 0 at the mouse, 1 at an object (far), 2 at x/y. 0 if slot 0
// is busy (state > 2).
std::uint16_t Xp01::dlg_show_text(FarPtr text, std::uint16_t mode, std::uint16_t a0, std::uint16_t a1, std::uint16_t a2,
                                  std::uint16_t a3)
{
    if (static_cast<std::int16_t>(ds.u16(0x1E1A)) > 2)
        return 0;
    ds.set16(0x1E1C, 0xB);
    switch (mode) {
    case 0:
        ds.set16(0x1E14, ds.u16(0x19AC));
        ds.set16(0x1E16, ds.u16(0x19AE));
        ds.set16(0x1E12, 0x20);
        break;
    case 1:
        ds.set16(0x1E14, a0);
        ds.set16(0x1E16, a1);
        ds.set16(0x1E12, 0x21);
        break;
    case 2:
        ds.set16(0x1E14, a2);
        ds.set16(0x1E16, a3);
        ds.set16(0x1E12, 0x20);
        break;
    default:
        break;
    }
    ds.set16(0x1E22, 2);
    const auto cx = static_cast<std::uint16_t>(text_expand({0x1768, ds.seg()}, text, ds.ptr(0x1E38), ds.u16(0x1EC4)) >> 16);
    setb(ds.ptr(0x1E38) + cx, 0, 0);
    ds.set16(0x1E18, 0);
    ds.set16(0x1E32, 0);
    ds.set16(0x1E24, 0x7FFF);
    ds.set_ptr(0x1E3C, {6, core::ghidra_seg(0x332F)});
    return cx;
}

// orig: XP01 180C:17D9 dlg_player_text(s) – the player figure says the text directly (zone
// texts): above the figure (DS:1772/1774, height DS:177E · 28h >> 8).
std::uint16_t Xp01::dlg_player_text(FarPtr text)
{
    const auto si = static_cast<std::uint16_t>(text_expand({0x1768, ds.seg()}, text, ds.ptr(0x1E38), ds.u16(0x1EC4)) >> 16);
    ds.set16(0x1E1C, 0);
    setb(ds.ptr(0x1E38) + si, 0, 0);
    ds.set_ptr(0x1E3C, {9, core::ghidra_seg(0x332F)});
    ds.set16(0x1E26, ds.u16(0x1772));
    ds.set16(0x1E28, static_cast<std::uint16_t>(ds.u16(0x1774) - (static_cast<std::uint16_t>(ds.u16(0x177E) * 0x28) >> 8)));
    ds.set16(0x1E22, 3);
    ds.set16(0x1E2A, 1);
    ds.set16(0x1E18, 0);
    ds.set16(0x1E24, 0);
    ds.set16(0x1E32, 0);
    dialog_update(0);
    return si;
}

// orig: XP01 180C:185C dlg_say_slot1(tree, flags) – slot 1 speaks the tree (lo = hi = tree
// for the repeat with flag 1); returns the node count or 0.
std::uint16_t Xp01::dlg_say_slot1(std::int16_t tree, std::uint16_t flags)
{
    ds.set16(0x1E7E, static_cast<std::uint16_t>(tree));
    ds.set16(0x1E80, static_cast<std::uint16_t>(tree));
    if (dlg_start_tree(tree, 1) == 0)
        return 0;
    return dlg_slot1_begin(flags);
}

std::uint16_t Xp01::dlg_slot1_begin(std::uint16_t flags)
{
    const FarPtr s = dlg_slot(1);
    setptr(s, kNext, ptr(s, kTree) + 4);
    setw(s, kFlags, flags);
    setw(s, kPending, 4);
    setw(s, kTimer, 0);
    setw(s, kFixed, 0);
    dialog_update(0);
    return w(ptr(s, kTree), 2);
}

// orig: XP01 180C:18B5 dlg_say_slot1_random(lo, hi, flags) – like dlg_say_slot1 with a random
// tree rnd_range(lo, hi) (lo/hi kept for the repeat).
std::uint16_t Xp01::dlg_say_slot1_random(std::uint16_t lo, std::uint16_t hi, std::uint16_t flags)
{
    ds.set16(0x1E7E, lo);
    ds.set16(0x1E80, hi);
    const std::uint16_t t = rnd_range(lo, hi);
    if (dlg_start_tree(static_cast<std::int16_t>(t), 1) == 0)
        return 0;
    return dlg_slot1_begin(flags);
}

// orig: XP01 180C:191F dlg_slot_end(slot) – ends the slot at the next update.
std::uint16_t Xp01::dlg_slot_end(std::uint16_t slot)
{
    setw(dlg_slot(slot), kTimer, 0);
    setw(dlg_slot(slot), kPending, 1);
    return 0;
}

// orig: XP01 180C:193F dlg_slot_pause(slot)
void Xp01::dlg_slot_pause(std::uint16_t slot)
{
    setw(dlg_slot(slot), kFlags, w(dlg_slot(slot), kFlags) | 0x8000);
}

// orig: XP01 180C:1950 dlg_slot_resume(slot)
void Xp01::dlg_slot_resume(std::uint16_t slot)
{
    setw(dlg_slot(slot), kFlags, w(dlg_slot(slot), kFlags) & 0x7FFF);
    setw(dlg_slot(slot), kRedraw, w(dlg_slot(slot), kRedraw) | 1);
    dlg_bubble_follow(slot);
}

// orig: XP01 180C:1972 speaker_set_object(n, kind, obj) – kind + 1 with the object, else kind + 3.
void Xp01::speaker_set_object(std::uint16_t n, std::uint16_t kind, FarPtr obj)
{
    const std::uint16_t e = static_cast<std::uint16_t>(0x1DD0 + 6 * n);
    if (!obj.null()) {
        ds.set16(e, static_cast<std::uint16_t>(kind + 1));
        ds.set_ptr(static_cast<std::uint16_t>(e + 2), obj);
    } else {
        ds.set16(e, static_cast<std::uint16_t>(kind + 3));
    }
}

// orig: XP01 180C:19B4 speaker_set_object2(n, kind, obj) – kind + 2 with the object, else kind + 3.
void Xp01::speaker_set_object2(std::uint16_t n, std::uint16_t kind, FarPtr obj)
{
    const std::uint16_t e = static_cast<std::uint16_t>(0x1DD0 + 6 * n);
    if (!obj.null()) {
        ds.set16(e, static_cast<std::uint16_t>(kind + 2));
        ds.set_ptr(static_cast<std::uint16_t>(e + 2), obj);
    } else {
        ds.set16(e, static_cast<std::uint16_t>(kind + 3));
    }
}

// orig: XP01 180C:19F8 speaker_set(n, flags, x, y)
void Xp01::speaker_set(std::uint16_t n, std::uint16_t flags, std::uint16_t x, std::uint16_t y)
{
    const std::uint16_t e = static_cast<std::uint16_t>(0x1DD0 + 6 * n);
    ds.set16(e, flags);
    ds.set16(static_cast<std::uint16_t>(e + 2), x);
    ds.set16(static_cast<std::uint16_t>(e + 4), y);
}

// orig: XP01 180C:1A24 speaker_set_kind(n, kind) – kind + 3.
void Xp01::speaker_set_kind(std::uint16_t n, std::uint16_t kind)
{
    ds.set16(static_cast<std::uint16_t>(0x1DD0 + 6 * n), static_cast<std::uint16_t>(kind + 3));
}

// orig: XP01 180C:1A39 dlg_active_speakers – speaker mask of slot 1 if it is in state >= 4
// (the loop only reaches slot 1).
std::uint16_t Xp01::dlg_active_speakers()
{
    const FarPtr s = dlg_slot(1);
    return static_cast<std::int16_t>(w(s, kState)) >= 4 ? w(s, kMask) : 0;
}

// orig: XP01 180C:1A5B dlg_set_event_callback(fn)
void Xp01::dlg_set_event_callback(FarPtr fn)
{
    ds.set_ptr(0x1EAC, fn);
}

// orig: XP01 180C:1A6D dlg_enable(on) – DS:1EBE; on: dialog_update(0) at once.
void Xp01::dlg_enable(std::uint16_t on)
{
    ds.set16(0x1EBE, on);
    if (ds.u16(0x1EBE) != 0)
        dialog_update(0);
}

// orig: XP01 180C:1A86 dlg_set_1ec2(v) – DS:1EC2 = v; a slot-0 wait flag (03 1) is cleared
// and its time set to 0. UNVERIFIED: meaning of DS:1EC2.
void Xp01::dlg_set_1ec2(std::uint16_t v)
{
    ds.set16(0x1EC2, v);
    if (ds.u16(0x1E32) & 1) {
        ds.set16(0x1E32, ds.u16(0x1E32) & 0xFFFE);
        ds.set16(0x1E18, 0);
    }
}

// orig: XP01 1104:0640 cursor_set_select(n) – DS:19D6 = n; 1…4 define cursor shape
// DS:02D4/0314/0354/0374 (mask DS:03D4). Returns the previous value.
std::uint16_t Xp01::cursor_set_select(std::uint16_t n)
{
    const std::uint16_t old = ds.u16(0x19D6);
    ds.set16(0x19D6, n);
    static constexpr std::uint16_t kShapes[] = {0x2D4, 0x314, 0x354, 0x374};
    if (n >= 1 && n <= 4)
        cursor_define_shape({kShapes[n - 1], ds.seg()}, {0x3D4, ds.seg()});
    return old;
}

} // namespace bifi::engine
