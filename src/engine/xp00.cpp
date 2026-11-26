// Bi-Fi 2 source port – XP00 object and its probe table for differential tests.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp00.h"

namespace bifi::engine {

Xp00::Xp00(core::DosMemory& m, core::Dos* d)
    : Program(m, d, kLayoutXp00)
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
    p["1D22:021C"] = [this](const auto& a) { return ret(str_upper(fp(a, 0))); };
    p["1076:0DF9"] = [this](const auto& a) { return ret(cmdline_option(fp(a, 0), a.at(2))); };
    p["1CB1:026E"] = [this](const auto& a) { return dos_handlers_install(a.at(0)); };
    p["1076:05FE"] = [this](const auto& a) { return static_cast<std::uint32_t>(cursor_style(a.at(0))); };
    // DOS wrappers 1CEC/1D03 (engine::DosFiles, = XP01 2FF3/3017)
    p["1CEC:0003"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_open(fp(a, 0), static_cast<std::uint8_t>(a.at(2)))); };
    p["1CEC:0038"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_create(fp(a, 0), static_cast<std::uint8_t>(a.at(2)))); };
    p["1CEC:00BC"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_write(a.at(0), fp(a, 1), a.at(3))); };
    p["1CEC:006F"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_close(a.at(0))); };
    p["1CEC:009D"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_read(a.at(0), fp(a, 1), a.at(3))); };
    p["1CEC:014C"] = [this](const auto& a) { return static_cast<std::uint32_t>(dos_seek(a.at(0), static_cast<std::int32_t>(a.at(1) | static_cast<std::uint32_t>(a.at(2)) << 16))); };
    add_p2l_probes(p, "147F", 5);
    add_fx_probes(p, "1248", 0x143);
    add_img_probes(p, "1215", 2);
    auto s16 = [](const auto& a, std::size_t i) { return static_cast<std::int16_t>(a.at(i)); };
    p["1248:09CD"] = [this](const auto&) { input_restart(); return 0u; };
    p["1311:0002"] = [this](const auto&) { return static_cast<std::uint32_t>(intro_poll_abort()); };
    p["1311:001E"] = [this](const auto& a) { intro_fade_step(fp(a, 0), fp(a, 2), a.at(4), a.at(5)); return 0u; };
    p["1311:0056"] = [this, s16](const auto& a) { intro_fade(fp(a, 0), a.at(2), s16(a, 3), s16(a, 4), s16(a, 5)); return 0u; };
    p["1311:00DD"] = [this, s16](const auto& a) { intro_fade_dir(fp(a, 0), a.at(2), s16(a, 3)); return 0u; };
    p["1311:010B"] = [this](const auto& a) { intro_wait(a.at(0)); return 0u; };
    p["1311:0134"] = [this](const auto& a) { intro_play_frames(fp(a, 0)); return 0u; };
    p["1311:0243"] = [this, s16](const auto& a) { intro_show_still(fp(a, 0), fp(a, 2), a.at(4), s16(a, 5)); return 0u; };
    p["1311:02C1"] = [this, s16](const auto& a) { intro_show_entry(fp(a, 0), a.at(2), a.at(3), s16(a, 4)); return 0u; };
    p["1311:0342"] = [this](const auto&) { return static_cast<std::uint32_t>(main_menu()); };
    p["1311:059D"] = [this](const auto&) { return static_cast<std::uint32_t>(intro_sequence()); };
    p["1311:0789"] = [this](const auto&) { jukebox(); return 0u; };
    p["1311:0BB5"] = [this](const auto&) { jukebox_run(); return 0u; };
    p["1840:0430"] = [this](const auto& a) {
        scale_block(fp(a, 0), fp(a, 2), a.at(4), a.at(5), a.at(6), static_cast<std::int16_t>(a.at(7)),
                    static_cast<std::int16_t>(a.at(8)), a.at(9));
        return 0u;
    };
    p["1D03:0007"] = [this](const auto& a) { return static_cast<std::uint32_t>(dos_file_size(fp(a, 0))); };
    p["1D03:0150"] = [this](const auto& a) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(files.remove(fp(a, 0)))); };
    p["1076:1136"] = [this](const auto& a) { return ret(fgroup_open(fp(a, 0), fp(a, 2))); };
    p["1076:1496"] = [this](const auto& a) { return ret(fgroup_load(fp(a, 0), a.at(2), fp(a, 3), dw(a, 5))); };
    p["1076:161E"] = [this](const auto& a) { fgroup_close_file(fp(a, 0)); return 0u; };
    p["105C:00E4"] = [this](const auto&) { load_cfg(); return 0u; };
    p["1076:0FD2"] = [this](const auto& a) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(file_exists(fp(a, 0)))); };
    p["1076:088F"] = [this](const auto& a) { pal_set(fp(a, 0), a.at(2), a.at(3)); return 0u; };
    p["1076:08CC"] = [this](const auto& a) { pal_load(fp(a, 0)); return 0u; };
    p["1076:107E"] = [this](const auto&) { version_check(); return 0u; };
    p["1076:0907"] = [this](const auto& a) { return ptrlist_append(fp(a, 0), dw(a, 2)); };
    p["11E8:006F"] = [this](const auto& a) { return static_cast<std::uint16_t>(file_read_huge(a.at(0), fp(a, 1), dw(a, 3))); };
    p["1A97:0000"] = [this](const auto& a) { rib_unpack(fp(a, 0), dw(a, 2), dw(a, 4)); return 0u; };
    // 1076 (engine/xp00_m1076.cpp)
    p["1076:094D"] = [this](const auto& a) { return ret(unpack_in_memory(fp(a, 0), dw(a, 2), fp(a, 4), dw(a, 6))); };
    auto sw = [](const auto& a, std::size_t i) { return static_cast<std::int16_t>(a.at(i)); };
    p["1076:065A"] = [this, sw](const auto& a) { snd_play_music(fp(a, 0), sw(a, 2)); return 0u; };
    p["1076:0756"] = [this, sw](const auto& a) { snd_fade_music(sw(a, 0)); return 0u; };
    p["1076:07A7"] = [this](const auto&) { snd_stop_music(); return 0u; };
    p["1076:07C9"] = [this](const auto& a) { snd_play_sfx(fp(a, 0), a.at(2), a.at(3)); return 0u; };
    p["1076:07F5"] = [this](const auto&) { snd_stop_sfx(); return 0u; };
    p["1076:0A71"] = [this](const auto& a) { file_load(fp(a, 0)); return 0u; };
    p["1076:0C0E"] = [this](const auto& a) { fileinfo_alloc(fp(a, 0), dw(a, 2)); return 0u; };
    p["1076:0C74"] = [this](const auto& a) { path_make(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["1076:0CE5"] = [this](const auto& a) { return file_load_into(fp(a, 0), fp(a, 2), dw(a, 4)); };
    p["1076:0ECF"] = [this](const auto& a) { return ret(xalloc(dw(a, 0))); };
    p["1076:1029"] = [this](const auto& a) { return ret(res_load_from_group(fp(a, 0), a.at(2))); };
    p["1076:1651"] = [this](const auto& a) { return memgroup_size(fp(a, 0), a.at(2)); };
    add_psm_probes(p, "1AB4");
    add_sprite_probes(p, "14EB"); // 14EB = XP01 2EA0 − 2
    add_input_probes(p);          // 1888 = XP01 2819 from 00C0 on
    add_surf_probes(p, "19D4");   // 19D4: part of XP01 2B72 // 1AB4 = XP01 2975 (engine/program.cpp)
    p["1D4F:0081"] = [this](const auto&) { heap.init(); return 0u; };
    p["1D4F:0750"] = [this](const auto& a) { return ret(mem_alloc(a.at(0))); };
    p["1D4F:0790"] = [this](const auto& a) { return ret(mem_alloc_huge_fill(dw(a, 0))); };
    p["1D4F:0720"] = [this](const auto& a) { return ret16(mem_free(fp(a, 0))); };
    p["1D4F:0800"] = [this](const auto& a) { return ret16(mem_free2(fp(a, 0))); };
    return probes_;
}

} // namespace bifi::engine
