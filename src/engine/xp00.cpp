// Bi-Fi 2 source port – XP00 object and its probe table for differential tests.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp00.h"

namespace bifi::engine {

Xp00::Xp00(core::DosMemory& m, core::Dos* d)
    : Program(m, d, kDosFilesXp00), ds(m, core::ghidra_seg(0x1DD7)), heap(m, core::kHeapXp00)
{
}

namespace {
FarPtr fp(const std::vector<std::uint16_t>& a, std::size_t i) { return {a.at(i), a.at(i + 1)}; }
std::uint32_t dw(const std::vector<std::uint16_t>& a, std::size_t i)
{
    return a.at(i) | static_cast<std::uint32_t>(a.at(i + 1)) << 16;
}
std::uint32_t ret(FarPtr p) { return p.off | static_cast<std::uint32_t>(p.seg) << 16; }
std::uint32_t ret16(std::int16_t v) { return static_cast<std::uint16_t>(v); }
} // namespace

const std::map<std::string, Xp00::ProbeFn>& Xp00::probe_functions()
{
    if (!probes_.empty())
        return probes_;
    auto& p = probes_;
    p["POKE:0000"] = [this](const auto& a) { mem.set16(a.at(0), a.at(1), a.at(2)); return 0u; };
    // shared with XP01 (engine/program.h)
    p["11E8:0143"] = [this](const auto& a) { return reloc_offset_list(fp(a, 0)); };
    p["11E8:01C5"] = [this](const auto& a) { reloc_offsets_nz(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["11E8:021C"] = [](const auto& a) { return ret(ptr_add(fp(a, 0), dw(a, 2))); };
    p["11E8:023F"] = [this](const auto& a) { mem_copy_huge(fp(a, 0), fp(a, 2), dw(a, 4)); return 0u; };
    p["11E8:0004"] = [this](const auto& a) { vga_set_palette(fp(a, 0), a.at(2), a.at(3)); return 0u; };
    p["11E8:0027"] = [this](const auto& a) { pal_scale(fp(a, 0), fp(a, 2), a.at(4), a.at(5)); return 0u; };
    p["1D47:000A"] = [this](const auto& a) { mem_set(fp(a, 0), static_cast<std::uint8_t>(a.at(2)), a.at(3)); return 0u; };
    p["1D47:0028"] = [this](const auto& a) { mem_copy(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["1D47:004C"] = [this](const auto& a) {
        return static_cast<std::uint32_t>(static_cast<std::uint16_t>(mem_cmp_len(fp(a, 0), fp(a, 2), static_cast<std::int16_t>(a.at(4)))));
    };
    p["1D22:000A"] = [this](const auto& a) { return wstrlen(fp(a, 0)); };
    p["1D22:0030"] = [this](const auto& a) { return ret(str_rfind(fp(a, 0), static_cast<std::uint8_t>(a.at(2)))); };
    p["1D22:008A"] = [this](const auto& a) { str_copy_n(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["1D22:00B8"] = [this](const auto& a) { str_copy(fp(a, 0), fp(a, 2)); return 0u; };
    p["1D22:00DE"] = [this](const auto& a) { return static_cast<std::uint16_t>(str_cmp(fp(a, 0), fp(a, 2))); };
    p["1D22:0240"] = [this](const auto& a) { return str_len(fp(a, 0)); };
    p["1076:0907"] = [this](const auto& a) { return ptrlist_append(fp(a, 0), dw(a, 2)); };
    p["11E8:006F"] = [this](const auto& a) { return static_cast<std::uint16_t>(file_read_huge(a.at(0), fp(a, 1), dw(a, 3))); };
    p["1A97:0000"] = [this](const auto& a) { rib_unpack(fp(a, 0), dw(a, 2), dw(a, 4)); return 0u; };
    // 1076 (engine/xp00_m1076.cpp)
    p["1076:094D"] = [this](const auto& a) { return ret(unpack_in_memory(fp(a, 0), dw(a, 2), fp(a, 4), dw(a, 6))); };
    p["1076:0A71"] = [this](const auto& a) { file_load(fp(a, 0)); return 0u; };
    p["1076:0C0E"] = [this](const auto& a) { fileinfo_alloc(fp(a, 0), dw(a, 2)); return 0u; };
    p["1076:0C74"] = [this](const auto& a) { path_make(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["1076:0CE5"] = [this](const auto& a) { return file_load_into(fp(a, 0), fp(a, 2), dw(a, 4)); };
    p["1076:0ECF"] = [this](const auto& a) { return ret(xalloc(dw(a, 0))); };
    p["1076:1029"] = [this](const auto& a) { return ret(res_load_from_group(fp(a, 0), a.at(2))); };
    p["1076:1651"] = [this](const auto& a) { return memgroup_size(fp(a, 0), a.at(2)); };
    p["1D4F:0081"] = [this](const auto&) { heap.init(); return 0u; };
    p["1D4F:0750"] = [this](const auto& a) { return ret(mem_alloc(a.at(0))); };
    p["1D4F:0790"] = [this](const auto& a) { return ret(mem_alloc_huge_fill(dw(a, 0))); };
    p["1D4F:0720"] = [this](const auto& a) { return ret16(mem_free(fp(a, 0))); };
    p["1D4F:0800"] = [this](const auto& a) { return ret16(mem_free2(fp(a, 0))); };
    return probes_;
}

} // namespace bifi::engine
