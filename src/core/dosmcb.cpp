// Bi-Fi 2 source port – DOS memory blocks after DOSBox-X (see dosmcb.h).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dosmcb.h"

#include <stdexcept>
#include <string>

namespace bifi::core {

namespace {
constexpr std::uint16_t kFree = 0;
constexpr std::uint16_t kErrMcbDestroyed = 7, kErrNoMemory = 8, kErrBadAddress = 9;
} // namespace

void DosMcb::reset(std::uint16_t program_paras, const char* name)
{
    const std::uint16_t env = kFirstMcb, prog = kPspSeg - 1;
    set_type(env, 'M');
    set_owner(env, kPspSeg);
    set_size(env, static_cast<std::uint16_t>(prog - env - 1));
    set_type(prog, 'M');
    set_owner(prog, kPspSeg);
    set_size(prog, program_paras);
    for (std::uint16_t m : {env, prog}) {
        bool end = false;
        for (std::uint16_t i = 0; i < 8; ++i) {
            end = end || name[i] == 0;
            mem_.set8(m, static_cast<std::uint16_t>(8 + i), end ? 0 : static_cast<std::uint8_t>(name[i]));
        }
    }
    const auto rest = static_cast<std::uint16_t>(kPspSeg + program_paras);
    set_type(rest, 'Z');
    set_owner(rest, kFree);
    set_size(rest, static_cast<std::uint16_t>(kTopSeg - rest - 1));
}

void DosMcb::set_name_from_psp(std::uint16_t m)
{
    // DOSBox-X: strncpy of the PSP block's name (at most 8 characters, rest zero).
    bool end = false;
    for (std::uint16_t i = 0; i < 8; ++i) {
        std::uint8_t c = mem_.u8(kPspSeg - 1, static_cast<std::uint16_t>(8 + i));
        if (end || c == 0) {
            end = true;
            c = 0;
        }
        mem_.set8(m, static_cast<std::uint16_t>(8 + i), c);
    }
}

// DOSBox-X DOS_CompressMemory: join consecutive free blocks (from `first_segment` on).
void DosMcb::compress(std::uint16_t first_segment)
{
    std::uint16_t m = kFirstMcb;
    for (unsigned guard = 0; !last(m); ++guard) {
        const auto next = static_cast<std::uint16_t>(m + size(m) + 1);
        if (!valid(next) || guard > 0x10000)
            throw std::runtime_error("DOS: MCB-Kette zerstört bei " + std::to_string(m) + " -> " + std::to_string(next));
        if (m >= first_segment && owner(m) == kFree && owner(next) == kFree) {
            set_size(m, static_cast<std::uint16_t>(size(m) + size(next) + 1));
            set_type(m, type(next));
        } else {
            m = next;
        }
    }
}

// DOSBox-X DOS_AllocateMemory, strategy 0 (first fit), no UMBs.
std::uint16_t DosMcb::alloc(std::uint16_t& seg, std::uint16_t& blocks)
{
    compress();
    std::uint16_t bigsize = 0;
    for (std::uint16_t m = kFirstMcb;; m = static_cast<std::uint16_t>(m + size(m) + 1)) {
        if (owner(m) == kFree) {
            const std::uint16_t block_size = size(m);
            if (block_size < blocks) {
                if (bigsize < block_size)
                    bigsize = block_size;
            } else if (block_size == blocks) {
                set_owner(m, kPspSeg); // name stays as it is
                seg = static_cast<std::uint16_t>(m + 1);
                return 0;
            } else {
                const auto next = static_cast<std::uint16_t>(m + blocks + 1);
                set_owner(next, kFree);
                set_type(next, type(m));
                set_size(next, static_cast<std::uint16_t>(block_size - blocks - 1));
                set_size(m, blocks);
                set_type(m, 'M');
                set_owner(m, kPspSeg);
                set_name_from_psp(m);
                seg = static_cast<std::uint16_t>(m + 1);
                return 0;
            }
        }
        if (last(m)) {
            blocks = bigsize;
            return kErrNoMemory;
        }
    }
}

// DOSBox-X DOS_FreeMemory (no joining here).
std::uint16_t DosMcb::free(std::uint16_t seg)
{
    const auto m = static_cast<std::uint16_t>(seg - 1);
    if (!valid(m))
        return kErrBadAddress;
    set_owner(m, kFree);
    return 0;
}

// DOSBox-X DOS_ResizeMemory (+ INT 21h 4Ah: BX = maximum unless error 7).
std::uint16_t DosMcb::resize(std::uint16_t seg, std::uint16_t& blocks)
{
    const auto m = static_cast<std::uint16_t>(seg - 1);
    if (!valid(m))
        return kErrMcbDestroyed;
    // freed_mcb_allocate_on_resize = true (DOSBox-X default): a free block may be resized.
    compress(m);
    std::uint16_t total = size(m);
    const auto next = static_cast<std::uint16_t>(seg + total);
    if (blocks <= total) {
        if (blocks == total) {
            if (owner(m) == kFree)
                set_owner(m, kPspSeg);
            return 0;
        }
        const auto new_next = static_cast<std::uint16_t>(seg + blocks);
        set_size(m, blocks);
        set_type(new_next, type(m));
        if (last(m))
            set_type(m, 'M');
        set_size(new_next, static_cast<std::uint16_t>(total - blocks - 1));
        set_owner(new_next, kFree);
        set_owner(m, kPspSeg);
        compress();
        return 0;
    }
    if (!last(m) && owner(next) == kFree)
        total = static_cast<std::uint16_t>(total + size(next) + 1);
    if (blocks < total) {
        if (!last(m))
            set_type(m, type(next));
        set_size(m, blocks);
        const auto rest = static_cast<std::uint16_t>(seg + blocks);
        set_size(rest, static_cast<std::uint16_t>(total - blocks - 1));
        set_type(rest, type(m));
        set_owner(rest, kFree);
        set_type(m, 'M');
        set_owner(m, kPspSeg);
        return 0;
    }
    if (owner(next) == kFree && !last(m))
        set_type(m, type(next));
    set_size(m, total);
    if (blocks == total) {
        set_owner(m, kPspSeg);
        return 0;
    }
    blocks = total;
    return kErrNoMemory;
}

} // namespace bifi::core
