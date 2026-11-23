// Bi-Fi 2 source port – XP01 module 15DC: walking on the NOD graphs (shortest path, walking
// along the edges, layer of the depth sorting, facing direction) and placing actors. The
// current graph is kept in DS:1D3E (graph), DS:1D3A (edges, 16 bytes) and DS:1D36 (nodes,
// 16 bytes). Format: docs/formats/room.md; doc: docs/modules/walk.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include <stdexcept>

namespace bifi::engine {

namespace {
// Graph fields (docs/formats/room.md "NOD").
constexpr std::uint16_t gState = 0x10, gEdge = 0x12, gNode = 0x14, gTarget = 0x16, gStep = 0x18, gProg = 0x1A,
                        gStartX = 0x1C, gDiffX = 0x1E, gStartY = 0x20, gDiffY = 0x22, gStartZ = 0x24, gDiffZ = 0x26,
                        gPosX = 0x28, gPosY = 0x2A, gPosZ = 0x2C;
// Actor (object sprite, 30h bytes) fields used here.
constexpr std::uint16_t aGraph = 0x24, aNodeId = 0x28, aLayer = 0x2A, aDirFrame = 0x2C, aDir = 0x2E, aNext = 0x20;
} // namespace

FarPtr Xp01::nod_node(std::uint16_t n) const
{
    return ds.ptr(0x1D36) + static_cast<std::uint16_t>(n << 4);
}

FarPtr Xp01::nod_edge(std::uint16_t e) const
{
    return ds.ptr(0x1D3A) + static_cast<std::uint16_t>(e << 4);
}

// DS:1D3E = graph of the actor (+24), DS:1D3A/1D36 = its edges/nodes (repeated in 15DC).
void Xp01::nod_select(FarPtr actor)
{
    ds.set_ptr(0x1D3E, ptr(actor, aGraph));
    const FarPtr g = ds.ptr(0x1D3E);
    ds.set_ptr(0x1D3A, ptr(g, 8));
    ds.set_ptr(0x1D36, ptr(g, 4));
}

// orig: XP01 15DC:000E nod_find_node(id) (near) – index of the node with id (+8), searched
// from the last one; −1 if none.
std::int16_t Xp01::nod_find_node(std::uint16_t id)
{
    auto dx = static_cast<std::int16_t>(w(ds.ptr(0x1D3E)));
    while (dx-- != 0)
        if (w(nod_node(static_cast<std::uint16_t>(dx)), 8) == id)
            return dx;
    return dx;
}

// orig: XP01 15DC:0039 sprite_layer_unlink(actor) (near) – removes the actor from the object
// list (+10, chained by +20) of its layer (+2A); if it is not there (or the layer is out of
// range), all layers are searched.
void Xp01::sprite_layer_unlink(FarPtr actor)
{
    const FarPtr rdo = ds.ptr(0x2CFC);
    const std::uint16_t count = w(rdo, 0xC);
    auto unlink_in = [&](FarPtr layer) {
        if (ptr(layer, 0x10) == actor) {
            setptr(layer, 0x10, ptr(actor, aNext));
            return true;
        }
        for (FarPtr p = ptr(layer, 0x10); !p.null(); p = ptr(p, aNext)) {
            if (ptr(p, aNext) == actor) {
                setptr(p, aNext, ptr(actor, aNext));
                return true;
            }
        }
        return false;
    };
    const std::uint16_t cx = w(actor, aLayer);
    if (count > cx && unlink_in(ptr(rdo, 0x18) + static_cast<std::uint16_t>(cx * 0x14)))
        return;
    FarPtr layer = ptr(rdo, 0x18);
    for (std::uint16_t n = count; n != 0; --n) {
        if (unlink_in(layer))
            return;
        layer = layer + 0x14;
    }
}

// orig: XP01 15DC:0164 sprite_layer_link(actor) (near) – at the head of its layer's object
// list (nothing if the layer is out of range).
void Xp01::sprite_layer_link(FarPtr actor)
{
    const FarPtr rdo = ds.ptr(0x2CFC);
    const std::uint16_t cx = w(actor, aLayer);
    if (w(rdo, 0xC) <= cx)
        return;
    const FarPtr layer = ptr(rdo, 0x18) + static_cast<std::uint16_t>(cx * 0x14);
    setptr(actor, aNext, ptr(layer, 0x10));
    setptr(layer, 0x10, actor);
}

// orig: XP01 15DC:01C3 actor_set_dir_frames(actor, dir) (near) – frame block of direction
// dir−3 (n = frames per direction +15, +1); dir < 3: the opposite of the current block
// ((+2C / n) ^ 2). Blocks beyond 2n are the mirrored ones (flag 40h).
void Xp01::actor_set_dir_frames(FarPtr actor, std::int16_t dir)
{
    const auto n = static_cast<std::int16_t>(b(actor, 0x15) + 1);
    auto si = static_cast<std::int16_t>(dir - 3);
    if (si < 0)
        si = static_cast<std::int16_t>((static_cast<std::int16_t>(w(actor, aDirFrame)) / n) ^ 2);
    si = static_cast<std::int16_t>(si * n);
    const auto di = static_cast<std::int16_t>(n * 2);
    const auto cur = static_cast<std::int16_t>(w(actor, aDirFrame));
    if (cur == si)
        return;
    sprite_mark_dirty(actor);
    auto dx = static_cast<std::int16_t>(si - cur);
    if (si > di) {
        setb(actor, 2, static_cast<std::uint8_t>(b(actor, 2) | 0x40));
        dx = static_cast<std::int16_t>(dx - di);
    } else if (cur > di) {
        setb(actor, 2, static_cast<std::uint8_t>(b(actor, 2) & 0xBF));
        dx = static_cast<std::int16_t>(dx + di);
    }
    setw(actor, 0xA, static_cast<std::uint16_t>(w(actor, 0xA) + dx));
    setw(actor, 0xC, static_cast<std::uint16_t>(w(actor, 0xC) + dx));
    setw(actor, aDirFrame, static_cast<std::uint16_t>(si));
    sprite_mark_dirty(actor);
}

// orig: XP01 15DC:025E actor_set_mirror(actor, dir) (near) – directions 3/4 unmirrored, 5/6
// mirrored, anything else toggles (table CS:02BE).
void Xp01::actor_set_mirror(FarPtr actor, std::int16_t dir)
{
    std::uint16_t dx;
    switch (dir) {
    case 3:
    case 4:
        dx = 0;
        break;
    case 5:
    case 6:
        dx = 0x40;
        break;
    default:
        dx = static_cast<std::uint16_t>(~b(actor, 2) & 0x40);
        break;
    }
    if ((b(actor, 2) & 0x40) == dx)
        return;
    sprite_mark_dirty(actor);
    setb(actor, 2, static_cast<std::uint8_t>(b(actor, 2) ^ 0x40));
    sprite_mark_dirty(actor);
}

// orig: XP01 15DC:02C6 actor_face(actor, dir) (near) – type 3: frame blocks per direction;
// types 6/7: mirroring only; other types unchanged.
void Xp01::actor_face(FarPtr actor, std::int16_t dir)
{
    switch (b(actor, 0)) {
    case 3:
        actor_set_dir_frames(actor, dir);
        break;
    case 6:
    case 7:
        actor_set_mirror(actor, dir);
        break;
    default:
        break;
    }
}

// orig: XP01 15DC:0300 nod_relax(dist, node) (near, recursive) – relaxes the edges of node
// (cost (+8 | +A) + dist + 10, 16 bit, overflow → FFFFh); the edge loop ends when it is back
// at the first edge or when the node's own distance changed during the recursion.
void Xp01::nod_relax(std::uint16_t d, std::uint16_t n)
{
    std::uint16_t si = w(nod_node(n), 0xA);
    for (;;) {
        const FarPtr e = nod_edge(si);
        auto cx = static_cast<std::uint16_t>((w(e, 8) | w(e, 0xA)) + d + 10);
        if (cx < d)
            cx = 0xFFFF;
        std::uint16_t nb;
        std::uint16_t next;
        if (w(e) == n) {
            nb = w(e, 2);
            next = 4;
        } else {
            nb = w(e);
            next = 6;
        }
        const FarPtr nn = nod_node(nb);
        if (w(nn, 0xE) > cx) {
            setw(nn, 0xE, cx);
            setw(nn, 0xC, si);
            nod_relax(cx, nb);
        }
        si = w(nod_edge(si), next);
        const FarPtr me = nod_node(n);
        if (w(me, 0xA) == si || w(me, 0xE) != d)
            return;
    }
}

// orig: XP01 15DC:03D1 walk_next_edge(actor) (near) – takes the edge towards the target (pred
// +C of the current node): 0 = arrived (no edge), −1 = edge blocked (+8 ≠ 0), else the walk
// direction 3..6 (edge flag +C: 3/5 by y, otherwise 4/6 by x). Sets start point, doubled
// differences, step 2A000h / (tempo·length) (negative from end b), state 2, walk mode 6 and
// the layer of the edge.
std::int16_t Xp01::walk_next_edge(FarPtr actor)
{
    const FarPtr g = ds.ptr(0x1D3E);
    const std::uint16_t di = w(g, gNode);
    const std::uint16_t si = w(nod_node(di), 0xC);
    setw(g, gEdge, si);
    if (static_cast<std::int16_t>(si) < 0)
        return 0;
    const FarPtr e = nod_edge(si);
    if (w(e, 8) != 0)
        return -1;
    const std::uint16_t bn = w(e, 2);
    const std::uint16_t from = bn == di ? w(e) : di;
    const FarPtr fn = nod_node(from);
    const FarPtr tn = nod_node(bn);
    setw(g, gStartX, w(fn));
    setw(g, gStartY, w(fn, 2));
    setw(g, gStartZ, w(fn, 4));
    setw(g, gDiffX, static_cast<std::uint16_t>((w(tn) - w(g, gStartX)) << 1));
    setw(g, gDiffY, static_cast<std::uint16_t>((w(tn, 2) - w(g, gStartY)) << 1));
    setw(g, gDiffZ, static_cast<std::uint16_t>((w(tn, 4) - w(g, gStartZ)) << 1));
    const auto len = static_cast<std::int16_t>(b(ptr(g, 0xC), 0x14) * static_cast<std::int16_t>(w(e, 0xA)));
    setw(g, gStep, static_cast<std::uint16_t>(tc_ldiv(0x2A000, static_cast<std::uint32_t>(static_cast<std::int32_t>(len)))));
    if (bn == di) {
        setw(g, gStep, static_cast<std::uint16_t>(-static_cast<std::int16_t>(w(g, gStep))));
        setw(g, gProg, 0x7FFF);
    } else {
        setw(g, gProg, 0);
    }
    setw(g, gState, 2);
    setw(actor, aNodeId, 0xFFFF);
    if (b(actor, 0x12) != 6) {
        setb(actor, 0x12, 6);
        setw(actor, 0xA, w(actor, 0xC));
        setb(actor, 9, 0);
    }
    const std::uint16_t layer = w(e, 0xE);
    if (w(actor, aLayer) != layer) {
        sprite_layer_unlink(actor);
        setw(actor, aLayer, layer);
        sprite_layer_link(actor);
    }
    if (w(e, 0xC) != 0)
        return static_cast<std::int16_t>(w(g, gDiffY) ^ w(g, gStep)) < 0 ? 3 : 5;
    return static_cast<std::int16_t>(w(g, gDiffX) ^ w(g, gStep)) < 0 ? 6 : 4;
}

// Shortest-path tree towards node di (15DC:067D…06B2 and 07A0…07D5).
void Xp01::nod_search(std::uint16_t di)
{
    for (auto si = static_cast<std::uint16_t>(w(ds.ptr(0x1D3E))); si-- != 0;) {
        setw(nod_node(si), 0xC, 0xFFFF);
        setw(nod_node(si), 0xE, 0xFFFF);
    }
    setw(nod_node(di), 0xE, 0);
    nod_relax(0, di);
}

// orig: XP01 15DC:05C8 walk_start(actor, id, dir) – walk to the node with id, then face
// dir + 3. 0: no graph/unknown node/stopped at once; −1: first edge blocked; 1: already heading
// there; 2: started (or turned around: direction 2 = the opposite frame block).
std::int16_t Xp01::walk_start(FarPtr actor, std::uint16_t id, std::int16_t dir)
{
    if (ds.ptr(0x2D10).null())
        return 0;
    ani_sprite_reset(actor);
    if (w(actor, aNodeId) == id) {
        actor_face(actor, static_cast<std::int16_t>(dir + 3));
        return 2;
    }
    nod_select(actor);
    const std::int16_t di = nod_find_node(id);
    if (di < 0)
        return 0;
    setw(actor, aDir, static_cast<std::uint16_t>(dir));
    const FarPtr g = ds.ptr(0x1D3E);
    const auto node = static_cast<std::uint16_t>(di);
    auto reverse = [&] {
        setw(g, gStep, static_cast<std::uint16_t>(-static_cast<std::int16_t>(w(g, gStep))));
        actor_face(actor, 2);
        return std::int16_t{2};
    };
    switch (w(g, gState)) {
    case 0:
    case 1: {
        nod_search(node);
        setw(g, gTarget, node);
        const std::int16_t r = walk_next_edge(actor);
        if (r < 3 || r > 6)
            return r;
        sprite_mark_dirty(actor);
        actor_face(actor, r);
        return 2;
    }
    case 2: {
        if (w(g, gTarget) == node)
            return 1;
        setw(g, gTarget, node);
        const FarPtr e = nod_edge(w(g, gEdge));
        const std::uint16_t a = w(e), bn = w(e, 2);
        const auto step = static_cast<std::int16_t>(w(g, gStep));
        if (a == node || bn == node) {
            setw(nod_node(a), 0xC, 0xFFFF);
            setw(nod_node(bn), 0xC, 0xFFFF);
            if (a == node)
                return step < 0 ? 1 : reverse();
            return step > 0 ? 1 : reverse();
        }
        nod_search(node);
        if (w(nod_node(a), 0xE) < w(nod_node(bn), 0xE))
            return step >= 0 ? reverse() : 1;
        return step <= 0 ? reverse() : 1;
    }
    default:
        return 0;
    }
}

// orig: XP01 15DC:0838 walk_update(dt) – all visible actors with a graph (not in mode 0Ah),
// layer by layer: state 1 = arrived (stand frame, node id, layer of the node, face +2E);
// state 2 = walk_advance, at the end of an edge onto the node and the next edge (0: arrived,
// −1: blocked → +2E = 2). The next actor is read after the body (+20 may change on relink).
void Xp01::walk_update(std::int16_t dt)
{
    if (ds.ptr(0x2D10).null())
        return;
    const FarPtr rdo = ds.ptr(0x2CFC);
    FarPtr layer = ptr(rdo, 0x18);
    for (std::uint16_t n = w(rdo, 0xC); n != 0; --n, layer = layer + 0x14) {
        for (FarPtr p = ptr(layer, 0x10); !p.null(); p = ptr(p, aNext)) {
            ds.set_ptr(0x1D3E, ptr(p, aGraph));
            if (!(b(p, 2) & 1) || ds.ptr(0x1D3E).null() || b(p, 0x12) == 0xA)
                continue;
            const FarPtr g = ds.ptr(0x1D3E);
            ds.set_ptr(0x1D3A, ptr(g, 8));
            ds.set_ptr(0x1D36, ptr(g, 4));
            const std::uint16_t state = w(g, gState);
            if (state == 1) {
                sprite_mark_dirty(p);
                const FarPtr nd = nod_node(w(g, gNode));
                const std::uint16_t si = b(nd, 6);
                setw(p, aNodeId, w(nd, 8));
                if (w(p, aLayer) != si) {
                    sprite_layer_unlink(p);
                    setw(p, aLayer, si);
                    sprite_layer_link(p);
                }
                setb(p, 0x12, 0);
                if (b(p, 0) == 6) {
                    setw(p, 0xA, w(p, 0xC));
                    setb(p, 9, 0);
                } else {
                    setw(p, 0xA, static_cast<std::uint16_t>(w(p, 0xC) + b(p, 0x15)));
                    setb(p, 9, b(p, 0x15));
                }
                setw(p, 0x16, 0);
                setw(g, gState, 0);
                if (static_cast<std::int16_t>(w(p, aDir)) >= 0)
                    actor_face(p, static_cast<std::int16_t>(w(p, aDir) + 3));
                else
                    sprite_mark_dirty(p);
            } else if (state == 2) {
                if (walk_advance(p, dt) != 1)
                    continue;
                sprite_mark_dirty(p);
                const FarPtr e = nod_edge(w(g, gEdge));
                const std::uint16_t si = static_cast<std::int16_t>(w(g, gStep)) < 0 ? w(e) : w(e, 2);
                setw(g, gNode, si);
                const FarPtr nd = nod_node(si);
                const std::uint16_t z = w(nd, 4);
                setw(p, 4, w(nd));
                setw(p, 6, w(nd, 2));
                setw(p, 0xE, z);
                setw(p, 0x10, z);
                sprite_mark_dirty(p);
                const std::int16_t r = walk_next_edge(p);
                switch (r) { // table CS:0AD9
                case -1:
                    setw(p, aDir, 2);
                    setw(ds.ptr(0x1D3E), gState, 1);
                    break;
                case 0:
                    setw(ds.ptr(0x1D3E), gState, 1);
                    break;
                case 1:
                    break;
                case 2:
                case 3:
                case 4:
                case 5:
                case 6:
                    actor_face(p, r);
                    break;
                default:
                    break;
                }
            }
        }
    }
}

// orig: XP01 15DC:0B56 walk_stop(actor, dir) – step sound 2, animation of the actor and of
// the player reset, face dir + 3.
void Xp01::walk_stop(FarPtr actor, std::int16_t dir)
{
    if (ds.ptr(0x2D10).null())
        return;
    sfx_play_id(2);
    ani_sprite_reset(actor);
    player_ani_reset();
    actor_face(actor, static_cast<std::int16_t>(dir + 3));
}

// orig: XP01 15DC:0B92 walk_to(actor, id, dir) – places the actor on the node with id (stand
// frame, visible, layer of the node), facing dir + 3. dir < 0: direction of the MBX zone
// whose id (+10 low byte) is id (bits 12–13; dir < −2 takes it as is, else ^ 2); no zone: 2.
// 0 if there is no graph or node (the actor stays unlinked then – original behaviour).
std::int16_t Xp01::walk_to(FarPtr actor, std::uint16_t id, std::int16_t dir)
{
    if (ds.ptr(0x2D10).null())
        return 0;
    ani_sprite_reset(actor);
    std::int16_t si = dir;
    if (si < 0) {
        std::int16_t cx = si;
        const FarPtr mbx = ds.ptr(0x2D04);
        if (!mbx.null()) {
            FarPtr z = ptr(mbx);
            for (std::uint16_t n = w(mbx, 6); n != 0; --n, z = z + 0x2E) {
                if ((w(z, 0x10) & 0xFF) == id) {
                    cx = static_cast<std::int16_t>((static_cast<std::int16_t>(w(z, 0x10)) >> 12) & 3);
                    break;
                }
            }
        }
        if (cx < 0)
            si = 2;
        else if (si < -2)
            si = cx;
        else
            si = static_cast<std::int16_t>(cx ^ 2);
    }
    nod_select(actor);
    const FarPtr g = ds.ptr(0x1D3E);
    sprite_layer_unlink(actor);
    const std::int16_t n = nod_find_node(id);
    if (n < 0)
        return 0;
    const FarPtr nd = nod_node(static_cast<std::uint16_t>(n));
    setw(actor, 4, w(nd));
    setw(g, gPosX, w(nd));
    setw(actor, 6, w(nd, 2));
    setw(g, gPosY, w(nd, 2));
    setw(actor, 0x10, w(nd, 4));
    setw(actor, 0xE, w(nd, 4));
    setw(g, gPosZ, w(nd, 4));
    setb(actor, 2, static_cast<std::uint8_t>((b(actor, 2) | 0x81) & 0xFD));
    setw(actor, aLayer, b(nd, 6));
    setw(actor, aNodeId, id);
    setw(g, gNode, static_cast<std::uint16_t>(n));
    setw(g, gEdge, 0xFFFF);
    setw(g, gTarget, 0xFFFF);
    setw(g, gState, 0);
    setw(g, gProg, 0);
    sprite_layer_link(actor);
    actor_face(actor, static_cast<std::int16_t>(si + 3));
    setb(actor, 0x12, 0);
    setb(actor, 9, b(actor, 0x15));
    setw(actor, 0xA, static_cast<std::uint16_t>(w(actor, 0xC) + b(actor, 0x15)));
    sprite_mark_dirty(actor);
    return 1;
}

// orig: XP01 15DC:0D6A actor_relink(actor) – animation reset, out of its layer and back in.
void Xp01::actor_relink(FarPtr actor)
{
    ani_sprite_reset(actor);
    sprite_layer_unlink(actor);
    sprite_layer_link(actor);
}

// orig: XP01 15DC:0D95 actor_detach(actor) – animation reset, out of its layer.
void Xp01::actor_detach(FarPtr actor)
{
    ani_sprite_reset(actor);
    sprite_layer_unlink(actor);
}

// orig: XP01 15DC:0DB4 actor_place_on_graph(actor, graph, id, dir) – leaves the old graph,
// binds graph (index into the NOD of the room, graph +0C = actor) and walk_to(id, dir).
// Returns AX as left by the original (walk_to's result, else see below).
std::uint16_t Xp01::actor_place_on_graph(FarPtr actor, std::int16_t graph, std::uint16_t id, std::int16_t dir)
{
    const FarPtr nod = ds.ptr(0x2D10);
    if (nod.null())
        return 0;
    ani_sprite_reset(actor);
    if (!ptr(actor, aGraph).null())
        actor_remove_from_graph(actor);
    const FarPtr nod2 = ds.ptr(0x2D10);
    if (static_cast<std::int16_t>(w(nod2)) <= graph)
        return nod2.seg; // AX = DS:2D12 (loaded at 0DED)
    const FarPtr g = nod2 + static_cast<std::uint16_t>(graph * 0x2E + 4);
    setptr(actor, aGraph, g);
    setptr(g, 0xC, actor);
    return static_cast<std::uint16_t>(walk_to(actor, id, dir));
}

// orig: XP01 15DC:0E45 actor_remove_from_graph(actor) – animation reset, dirty, graph of the
// actor made current (also if it has none: then DS:1D3A/1D36 come from 0000:0008/0004), out
// of its layer. +24 stays set.
void Xp01::actor_remove_from_graph(FarPtr actor)
{
    if (ds.ptr(0x2D10).null())
        return;
    ani_sprite_reset(actor);
    sprite_mark_dirty(actor);
    nod_select(actor);
    sprite_layer_unlink(actor);
}

// orig: XP01 15DC:0EAF nod_set_edge_flags(node, v) (near) – +8 of all edges of the node.
// Original: a node without edges (first edge −1) runs over edge −1 and its garbage links; the
// port stops after 10000h edges.
void Xp01::nod_set_edge_flags(std::uint16_t n, std::uint16_t v)
{
    const std::uint16_t first = w(nod_node(n), 0xA);
    std::uint16_t dx = first;
    for (std::uint32_t guard = 0;; ++guard) {
        if (guard > 0xFFFF)
            throw std::logic_error("nod_set_edge_flags: edge list does not return (original hangs)");
        const FarPtr e = nod_edge(dx);
        setw(e, 8, v);
        dx = w(e) == n ? w(e, 4) : w(e, 6);
        if (dx == first)
            return;
    }
}

// orig: XP01 15DC:0EFD nod_block(actor, id) – edges at the node with id get 3FFh (blocked).
void Xp01::nod_block(FarPtr actor, std::uint16_t id)
{
    if (ds.ptr(0x2D10).null())
        return;
    nod_select(actor);
    const std::int16_t n = nod_find_node(id);
    if (n >= 0)
        nod_set_edge_flags(static_cast<std::uint16_t>(n), 0x3FF);
}

// orig: XP01 15DC:0F57 nod_unblock(actor, id) – edges at the node with id free again (0).
void Xp01::nod_unblock(FarPtr actor, std::uint16_t id)
{
    if (ds.ptr(0x2D10).null())
        return;
    nod_select(actor);
    const std::int16_t n = nod_find_node(id);
    if (n >= 0)
        nod_set_edge_flags(static_cast<std::uint16_t>(n), 0);
}

// orig: XP01 15DC:0FB0 actor_halt(actor) – walk_to(its node id +28, direction +2C / (+15 + 1)):
// stands where it is.
void Xp01::actor_halt(FarPtr actor)
{
    if (ds.ptr(0x2D10).null())
        return;
    ani_sprite_reset(actor);
    const auto n = static_cast<std::int16_t>(b(actor, 0x15) + 1);
    walk_to(actor, w(actor, aNodeId), static_cast<std::int16_t>(static_cast<std::int16_t>(w(actor, aDirFrame)) / n));
}

// orig: XP01 15DC:0FF2 walk_to_node(mode) – (name kept; it plays a player sequence) player
// (DS:176E) on a node (+28 ≠ −1): mode 1 sequence 0 if facing block 0 (+2C = 0), mode 2
// sequence 1, mode 3 sequence 1 if +2C = 0, other modes sequence 0; step sound 2. 1 if played.
std::uint16_t Xp01::walk_to_node(std::int16_t mode)
{
    if (ds.ptr(0x2D10).null() || ds.u16(0x1796) == 0xFFFF)
        return 0;
    const FarPtr player{0x176E, ds.seg()};
    ani_sprite_reset(player);
    std::uint16_t si = 0;
    switch (mode) {
    case 1:
        if (ds.u16(0x179A) != 0)
            return 0;
        break;
    case 2:
        si = 1;
        break;
    case 3:
        si = 1;
        if (ds.u16(0x179A) != 0)
            return 0;
        break;
    default:
        break;
    }
    sfx_play_id(2);
    sprite_play_seq_any(player, si);
    return 1;
}

// orig: XP01 15DC:105F player_ani_reset – ani_sprite_reset(player DS:176E) if there is a NOD.
void Xp01::player_ani_reset()
{
    if (!ds.ptr(0x2D10).null())
        ani_sprite_reset({0x176E, ds.seg()});
}

// orig: XP01 12AF:0035 walk_advance(actor, dt) – progress += dt·step on the current edge;
// 1 = end of the edge (imul overflow or the sum negative as int16); else the position
// +28/+2A/+2C = start + (progress·doubled diff) >> 16 rounded by bit 15, −1. dt = 0 or no
// actor/graph: 0.
std::int16_t Xp01::walk_advance(FarPtr actor, std::int16_t dt)
{
    if (dt == 0 || actor.null())
        return 0;
    const FarPtr g = ptr(actor, aGraph);
    if (g.null())
        return 0;
    const std::int32_t t = static_cast<std::int32_t>(dt) * static_cast<std::int16_t>(w(g, gStep));
    if (t != static_cast<std::int16_t>(t))
        return 1;
    const auto sum = static_cast<std::int16_t>(static_cast<std::uint16_t>(t) + w(g, gProg));
    if (sum < 0)
        return 1;
    setw(g, gProg, static_cast<std::uint16_t>(sum));
    auto interp = [&](std::uint16_t diff, std::uint16_t start) {
        const std::int32_t p = static_cast<std::int32_t>(sum) * static_cast<std::int16_t>(diff);
        const auto lo = static_cast<std::uint16_t>(p);
        const auto hi = static_cast<std::uint16_t>(static_cast<std::uint32_t>(p) >> 16);
        return static_cast<std::uint16_t>(hi + start + (lo >> 15));
    };
    setw(g, gPosX, interp(w(g, gDiffX), w(g, gStartX)));
    setw(g, gPosY, interp(w(g, gDiffY), w(g, gStartY)));
    setw(g, gPosZ, interp(w(g, gDiffZ), w(g, gStartZ)));
    return -1;
}

} // namespace bifi::engine
