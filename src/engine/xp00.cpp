// Bi-Fi 2 source port – XP00 object and its probe table for differential tests.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp00.h"

namespace bifi::engine {

Xp00::Xp00(core::DosMemory& m, core::Dos* d)
    : mem(m), dos(d), ds(m, core::ghidra_seg(0x1DD7)), heap(m, core::kHeapXp00)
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
    p["1D4F:0081"] = [this](const auto&) { heap.init(); return 0u; };
    p["1D4F:0750"] = [this](const auto& a) { return ret(mem_alloc(a.at(0))); };
    p["1D4F:0790"] = [this](const auto& a) { return ret(mem_alloc_huge_fill(dw(a, 0))); };
    p["1D4F:0720"] = [this](const auto& a) { return ret16(mem_free(fp(a, 0))); };
    p["1D4F:0800"] = [this](const auto& a) { return ret16(mem_free2(fp(a, 0))); };
    return probes_;
}

} // namespace bifi::engine
