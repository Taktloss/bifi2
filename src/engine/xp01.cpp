// Bi-Fi 2 source port – XP01 engine object and the probe table for differential tests.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdio>
#include "engine/xp01.h"

namespace bifi::engine {

Xp01::Xp01(core::DosMemory& m, core::Dos* d)
    : Program(m, d, kDosFilesXp01), ds(m, core::ghidra_seg(0x350A)), heap(m),
      dirty(m.span({0, core::ghidra_seg(0x2C3C)}, 0x2000).data())
{
}

namespace {
FarPtr fp(const std::vector<std::uint16_t>& a, std::size_t i) { return {a.at(i), a.at(i + 1)}; }
std::uint32_t dw(const std::vector<std::uint16_t>& a, std::size_t i)
{
    return a.at(i) | static_cast<std::uint32_t>(a.at(i + 1)) << 16;
}
std::uint32_t ret(FarPtr p) { return p.off | static_cast<std::uint32_t>(p.seg) << 16; }
} // namespace

// Word arguments exactly as they are pushed for the original (cdecl, far pointers off, seg);
// the result is DX:AX.
const std::map<std::string, Xp01::ProbeFn>& Xp01::probe_functions()
{
    if (!probes_.empty())
        return probes_;
    auto& p = probes_;
    p["10D7:0147"] = [this](const auto& a) { return reloc_offset_list(fp(a, 0)); };
    p["10D7:018C"] = [this](const auto& a) { reloc_offsets(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["10D7:01C9"] = [this](const auto& a) { reloc_offsets_nz(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["10D7:020D"] = [](const auto& a) { return ret(ptr_normalize(fp(a, 0))); };
    p["10D7:0220"] = [](const auto& a) { return ret(ptr_add(fp(a, 0), dw(a, 2))); };
    p["10D7:0243"] = [this](const auto& a) { mem_copy_huge(fp(a, 0), fp(a, 2), dw(a, 4)); return 0u; };
    p["306F:0000"] = [this](const auto& a) { mem_set(fp(a, 0), static_cast<std::uint8_t>(a.at(2)), a.at(3)); return 0u; };
    p["306F:001E"] = [this](const auto& a) { mem_copy(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["306F:0042"] = [this](const auto& a) {
        return static_cast<std::uint32_t>(static_cast<std::uint16_t>(mem_cmp_len(fp(a, 0), fp(a, 2), static_cast<std::int16_t>(a.at(4)))));
    };
    p["307D:0750"] = [this](const auto& a) { return ret(mem_alloc(a.at(0))); };
    p["307D:0790"] = [this](const auto& a) { return ret(mem_alloc_fill(a.at(0))); };
    p["307D:07D0"] = [this](const auto& a) { return ret(mem_alloc_huge_fill(dw(a, 0))); };
    p["307D:0720"] = [this](const auto& a) { return static_cast<std::uint32_t>(mem_free(fp(a, 0))); };
    p["307D:0840"] = [this](const auto& a) { return static_cast<std::uint32_t>(mem_free2(fp(a, 0))); };
    p["307D:0870"] = [this](const auto&) { return mem_max_free(); };
    p["307D:0081"] = [this](const auto&) { heap.init(); return 0u; };
    p["3044:000C"] = [this](const auto& a) { return wstrlen(fp(a, 0)); };
    p["3044:0032"] = [this](const auto& a) { return ret(str_rfind(fp(a, 0), static_cast<std::uint8_t>(a.at(2)))); };
    p["3044:0062"] = [this](const auto& a) { return ret(str_find(fp(a, 0), static_cast<std::uint8_t>(a.at(2)))); };
    p["3044:00BA"] = [this](const auto& a) { str_copy_n(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["3044:00E8"] = [this](const auto& a) { str_copy(fp(a, 0), fp(a, 2)); return 0u; };
    p["3044:0296"] = [this](const auto& a) { return str_len(fp(a, 0)); };
    p["2E84:0000"] = [this](const auto& a) { rib_unpack(fp(a, 0), dw(a, 2), dw(a, 4)); return 0u; };
    p["10D7:0073"] = [this](const auto& a) { return static_cast<std::uint16_t>(file_read_huge(a.at(0), fp(a, 1), dw(a, 3))); };
    p["1104:09C0"] = [this](const auto& a) { return ret(unpack_in_memory(fp(a, 0), dw(a, 2), fp(a, 4), dw(a, 6))); };
    p["1104:0CE7"] = [this](const auto& a) { path_make(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["1104:0D58"] = [this](const auto& a) { return file_load_into(fp(a, 0), fp(a, 2), dw(a, 4)); };
    p["1104:0F42"] = [this](const auto& a) { return ret(xalloc(dw(a, 0))); };
    p["1104:11A9"] = [this](const auto& a) { return ret(fgroup_open(fp(a, 0), fp(a, 2))); };
    p["1104:1556"] = [this](const auto& a) { return ret(fgroup_load(fp(a, 0), a.at(2), fp(a, 3), dw(a, 5))); };
    p["1104:16FC"] = [this](const auto& a) { fgroup_close_file(fp(a, 0)); return 0u; };
    p["1104:172F"] = [this](const auto& a) { return memgroup_size(fp(a, 0), a.at(2)); };
    p["1104:175E"] = [this](const auto& a) { return ret(memgroup_get(fp(a, 0), a.at(2), fp(a, 3), dw(a, 5))); };
    p["1104:17A5"] = [this](const auto& a) { return memgroup_reloc(fp(a, 0)); };
    p["3044:014C"] = [this](const auto& a) { return ret(str_cat(fp(a, 0), fp(a, 2))); };
    p["1104:0AE4"] = [this](const auto& a) { file_load(fp(a, 0)); return 0u; };
    p["1104:1045"] = [this](const auto& a) { return static_cast<std::uint16_t>(file_exists(fp(a, 0))); };
    p["206F:0092"] = [this](const auto& a) { return ret(res_load(fp(a, 0), fp(a, 2))); };
    p["206F:006C"] = [this](const auto& a) { return ret(res_load_tmp(fp(a, 0), fp(a, 2))); };
    auto sdw = [](const auto& a, std::size_t i) { return static_cast<std::int32_t>(dw(a, i)); };
    p["1E5C:0009"] = [this](const auto& a) {
        p2l_open(static_cast<std::int16_t>(a.at(0)), static_cast<std::int16_t>(a.at(1)));
        return 0u;
    };
    p["1E5C:0119"] = [this](const auto&) { p2l_close(); return 0u; };
    p["1E5C:0191"] = [this, sdw](const auto& a) { return ret(p2l_get_b(sdw(a, 0), fp(a, 2), sdw(a, 4))); };
    p["1E5C:0210"] = [this, sdw](const auto& a) { return ret(p2l_get_a(sdw(a, 0), fp(a, 2), sdw(a, 4))); };
    p["1E5C:028F"] = [this, sdw](const auto& a) { return ret(p2l_get_song(sdw(a, 0), fp(a, 2), sdw(a, 4))); };
    auto sw = [](const auto& a, std::size_t i) { return static_cast<std::int16_t>(a.at(i)); };
    p["2EA0:0E1E"] = [this](const auto&) { return ret(sprite_target_state()); };
    p["2EA0:0E24"] = [this, sw](const auto& a) {
        sprite_set_target(sw(a, 0), sw(a, 1), sw(a, 2), sw(a, 3), a.at(4), a.at(5), fp(a, 6));
        return 0u;
    };
    p["2EA0:0E5F"] = [this, sw](const auto& a) { return static_cast<std::uint16_t>(sprite_draw_clip(sw(a, 0), sw(a, 1), fp(a, 2))); };
    p["2EA0:0EC3"] = [this, sw](const auto& a) { return static_cast<std::uint16_t>(sprite_draw_clip_tr(sw(a, 0), sw(a, 1), fp(a, 2))); };
    p["2EA0:0F16"] = [this, sw](const auto& a) { sprite_draw(sw(a, 0), sw(a, 1), fp(a, 2)); return 0u; };
    p["1E40:000C"] = [this](const auto& a) { actions_set_global(fp(a, 0)); return 0u; };
    p["1E40:0031"] = [this](const auto& a) { actions_set_room(fp(a, 0)); return 0u; };
    p["1E40:009C"] = [this](const auto& a) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(actions_dispatch(a.at(0)))); };
    p["3044:010E"] = [this](const auto& a) { return static_cast<std::uint16_t>(str_cmp(fp(a, 0), fp(a, 2))); };
    p["3044:0272"] = [this](const auto& a) { return ret(str_upper(fp(a, 0))); };
    p["1104:0E6C"] = [this](const auto& a) { return ret(cmdline_option(fp(a, 0), a.at(2))); };
    p["1060:05BA"] = [this](const auto& a) { return ret(optname_decode(fp(a, 0), fp(a, 2))); };
    p["1060:067C"] = [this](const auto& a) { return static_cast<std::uint32_t>(optname_check(a.at(0), fp(a, 1), fp(a, 3))); };
    p["1060:06C7"] = [this](const auto&) { return static_cast<std::uint32_t>(debug_flags_from_cmdline()); };
    p["1EC8:0005"] = [this, sw](const auto& a) { return ret(sample_file_load(sw(a, 0))); };
    p["1EC8:00AD"] = [this, sw](const auto& a) { return ret(sample_get(sw(a, 0))); };
    p["1EC8:00FA"] = [this, sw](const auto& a) { room_samples_load(sw(a, 0)); return 0u; };
    p["1EC8:0187"] = [this](const auto&) { room_samples_free(); return 0u; };
    p["1EC8:01CC"] = [this](const auto&) { global_samples_load(); return 0u; };
    p["1060:02CF"] = [this](const auto&) { game_init_resources(); return 0u; };
    p["1060:000A"] = [this](const auto&) { xp01_main(); return 0u; };
    p["1060:04BF"] = [this](const auto&) { main_special_state(); return 0u; };
    p["1060:054A"] = [this](const auto& a) { main_room_repeat(a.at(0)); return 0u; }; // near; test: CX as argument
    p["1060:05A3"] = [this](const auto&) { main_room_back(); return 0u; };
    p["29C8:166D"] = [this](const auto& a) { return static_cast<std::uint32_t>(timer_set_base_rate(a.at(0))); };
    p["300F:0026"] = [this](const auto& a) { return static_cast<std::uint32_t>(parse_uint(fp(a, 0))); };
    p["302C:000E"] = [this](const auto& a) { return ret(utoa_static(a.at(0))); };
    p["302C:0036"] = [this](const auto& a) { return ret(itoa_static(static_cast<std::int16_t>(a.at(0)))); };
    p["2FF3:0150"] = [this](const auto& a) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(dos_write_line(a.at(0), fp(a, 1)))); };
    // test helper (no original function): word write between calls of a sequence
    p["POKE:0000"] = [this](const auto& a) { mem.set16(a.at(0), a.at(1), a.at(2)); return 0u; };
    p["12D5:010A"] = [this](const auto&) { room_load(); return 0u; };
    p["12AF:0000"] = [this](const auto& a) { return static_cast<std::uint32_t>(nod_reloc(fp(a, 0))); };
    p["1C59:002E"] = [this, sw](const auto& a) { return ret(room_music_get(sw(a, 0))); };
    p["1F48:082B"] = [this](const auto&) { return static_cast<std::uint32_t>(room_kind()); };
    p["3076:0002"] = [this](const auto& a) { return ret(path_set_ext(fp(a, 0), fp(a, 2))); };
    p["2C3C:1FA4"] = [this](const auto&) { dirty_clear_all(); return 0u; };
    p["2C3C:1FB5"] = [this](const auto&) { dirty_age(); return 0u; };
    p["2C3C:1FC4"] = [this](const auto&) { dirty_mark_all(); return 0u; };
    p["2C3C:2036"] = [this, sw](const auto& a) { dirty_mark(sw(a, 0), sw(a, 1), sw(a, 2), sw(a, 3)); return 0u; };
    p["2C3C:2063"] = [this, sw](const auto& a) { dirty_mark_or(sw(a, 0), sw(a, 1), sw(a, 2), sw(a, 3)); return 0u; };
    p["2C3C:2094"] = [this, sw](const auto& a) { dirty_mark3(sw(a, 0), sw(a, 1), sw(a, 2), sw(a, 3)); return 0u; };
    p["2C3C:20C1"] = [this, sw](const auto& a) { return static_cast<std::uint16_t>(dirty_test(sw(a, 0), sw(a, 1), sw(a, 2), sw(a, 3))); };
    p["2C3C:20F2"] = [this, sw](const auto& a) { return static_cast<std::uint16_t>(dirty_test_spread(sw(a, 0), sw(a, 1), sw(a, 2), sw(a, 3))); };
    p["2C3C:2134"] = [this, sw](const auto& a) { return static_cast<std::uint16_t>(dirty_test_spread_or(sw(a, 0), sw(a, 1), sw(a, 2), sw(a, 3))); };
    p["2C3C:217A"] = [this](const auto& a) { dirty_copy_blocks(fp(a, 0), fp(a, 2)); return 0u; };
    p["2C3C:21EA"] = [this](const auto&) { dirty_build_spans(); return 0u; };
    p["2C3C:226E"] = [this](const auto& a) { dirty_copy_spans(fp(a, 0), fp(a, 2)); return 0u; };
    p["2C3C:22B6"] = [this](const auto& a) { dirty_copy_age(fp(a, 0), fp(a, 2)); return 0u; };
    p["2C3C:2326"] = [this, sw](const auto& a) {
        copy_rect_mark(fp(a, 0), fp(a, 2), sw(a, 4), sw(a, 5), sw(a, 6), sw(a, 7));
        return 0u;
    };
    p["2C3C:23C0"] = [this, sw](const auto& a) {
        return static_cast<std::uint16_t>(dirty_to_tilemap(fp(a, 0), sw(a, 2), sw(a, 3), sw(a, 4), sw(a, 5)));
    };
    p["27C7:0470"] = [this, sw](const auto& a) { return static_cast<std::uint32_t>(sprite_scale(fp(a, 0), fp(a, 2), a.at(4), sw(a, 5), sw(a, 6))); };
    p["27C7:0430"] = [this, sw](const auto& a) {
        scale_block(fp(a, 0), fp(a, 2), a.at(4), a.at(5), a.at(6), sw(a, 7), sw(a, 8), a.at(9));
        return 0u;
    };
    auto b8 = [](const auto& a, std::size_t i) { return static_cast<std::uint8_t>(a.at(i)); };
    p["2B72:0008"] = [this](const auto& a) { surf_get_image(a.at(0), a.at(1), a.at(2), a.at(3), fp(a, 4)); return 0u; };
    p["2B72:0048"] = [this](const auto& a) { surf_put_image(a.at(0), a.at(1), fp(a, 2)); return 0u; };
    p["2B72:0082"] = [this](const auto& a) {
        surf_put_image_part(a.at(0), a.at(1), fp(a, 2), a.at(4), a.at(5), a.at(6), a.at(7));
        return 0u;
    };
    p["2B72:00D2"] = [this, b8](const auto& a) { surf_fill_rect(a.at(0), a.at(1), a.at(2), a.at(3), b8(a, 4)); return 0u; };
    p["2B72:010A"] = [this, b8](const auto& a) { surf_clear(b8(a, 0)); return 0u; };
    p["2B72:0140"] = [this, b8](const auto& a) { surf_hline(a.at(0), a.at(1), a.at(2), b8(a, 3)); return 0u; };
    p["2B72:0170"] = [this, b8](const auto& a) { surf_vline(a.at(0), a.at(1), a.at(2), b8(a, 3)); return 0u; };
    p["2B72:019A"] = [this](const auto& a) { surf_get(fp(a, 0)); return 0u; };
    p["2B72:01BA"] = [this](const auto& a) {
        surf_blit_to_screen(a.at(0), a.at(1), a.at(2), a.at(3), a.at(4), a.at(5));
        return 0u;
    };
    p["2B72:0224"] = [this](const auto& a) { surf_set(fp(a, 0)); return 0u; };
    p["2B72:026A"] = [this, b8](const auto& a) { surf_frame_rect(a.at(0), a.at(1), a.at(2), a.at(3), b8(a, 4)); return 0u; };
    p["10D7:0008"] = [this](const auto& a) { vga_set_palette(fp(a, 0), a.at(2), a.at(3)); return 0u; };
    p["10D7:002B"] = [this](const auto& a) { pal_scale(fp(a, 0), fp(a, 2), a.at(4), a.at(5)); return 0u; };
    p["1104:08D1"] = [this](const auto& a) { pal_set(fp(a, 0), a.at(2), a.at(3)); return 0u; };
    p["1104:090E"] = [this](const auto& a) { pal_load(fp(a, 0)); return 0u; };
    p["12AF:01A0"] = [this](const auto& a) { pal_ramp_build(a.at(0), a.at(1), a.at(2)); return 0u; };
    p["12AF:01EF"] = [this](const auto& a) { pal_ramp_apply(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["1DE4:004E"] = [this](const auto& a) { return static_cast<std::uint32_t>(rect_lerp(fp(a, 0), a.at(2))); };
    p["1DE4:00A0"] = [this](const auto& a) { span_image_blit(fp(a, 0), fp(a, 2)); return 0u; };
    p["1DE4:00D7"] = [this](const auto& a) { checker_fill(a.at(0), a.at(1), a.at(2), a.at(3), fp(a, 4)); return 0u; };
    p["1DE4:0123"] = [this](const auto& a) { rect_set_bit7(a.at(0), a.at(1), a.at(2), a.at(3), fp(a, 4)); return 0u; };
    p["1DE4:0158"] = [this](const auto& a) { image_to_grey(fp(a, 0), a.at(2), fp(a, 3), fp(a, 5)); return 0u; };
    p["1DE4:01B7"] = [this](const auto& a) { image_mosaic(fp(a, 0), fp(a, 2), a.at(4), a.at(5)); return 0u; };
    p["1DE4:0258"] = [this](const auto& a) {
        image_add_rect(fp(a, 0), a.at(2), a.at(3), a.at(4), a.at(5), static_cast<std::uint8_t>(a.at(6)));
        return 0u;
    };
    p["1DE4:0289"] = [this](const auto& a) { copy_band_interlaced(fp(a, 0), fp(a, 2), a.at(4)); return 0u; };
    p["1DE4:02EA"] = [this](const auto& a) { clear_band_interlaced(fp(a, 0), a.at(2)); return 0u; };
    p["1B7E:000E"] = [this](const auto&) { screen_present(); return 0u; };
    p["1B7E:00F0"] = [this](const auto& a) { gfx_state_save(fp(a, 0)); return 0u; };
    p["1B7E:013B"] = [this](const auto& a) { gfx_state_restore(fp(a, 0)); return 0u; };
    p["1B7E:0186"] = [this](const auto& a) {
        draw_frame_bars(fp(a, 0), a.at(2), a.at(3), a.at(4), a.at(5), a.at(6), a.at(7));
        return 0u;
    };
    p["1B7E:0215"] = [this](const auto& a) { room_transition(a.at(0)); return 0u; };
    p["1B7E:039F"] = [this](const auto&) { screen_curtain_in(); return 0u; };
    p["1B7E:053C"] = [this](const auto&) { clip_reset_full(); return 0u; };
    p["1B7E:0C80"] = [this](const auto&) { screen_bands_in(); return 0u; };
    p["1B7E:0D39"] = [this](const auto&) { screen_bands_out(); return 0u; };
    auto u = [](std::uint16_t v) { return static_cast<std::uint32_t>(v); };
    p["2819:0000"] = [this, sw](const auto& a) { cursor_set_pos(sw(a, 0), sw(a, 1)); return 0u; };
    p["2819:01A2"] = [this](const auto&) { return ret(input_peek_event()); };
    p["2819:01B0"] = [this](const auto&) { return ret(input_get_event()); };
    p["2819:0210"] = [this](const auto& a) { zone_remove(fp(a, 0)); return 0u; };
    p["2819:0233"] = [this](const auto& a) { zone_drop_first(a.at(0)); return 0u; };
    p["2819:03CA"] = [this](const auto& a) { cursor_save_bg_from(fp(a, 0), fp(a, 2)); return 0u; };
    p["2819:0409"] = [this](const auto& a) { cursor_draw_to(fp(a, 0), fp(a, 2)); return 0u; };
    p["2819:0544"] = [this](const auto&) { kbd_restore(); return 0u; };
    p["2819:055F"] = [this](const auto& a) { kbd_set_keymap(fp(a, 0)); return 0u; };
    p["2819:0590"] = [this, sw, u](const auto& a) { return u(static_cast<std::uint16_t>(kbd_gamekeys_mode(sw(a, 0)))); };
    p["2819:07E9"] = [this, u](const auto&) { return u(kbd_peek()); };
    p["2819:0843"] = [this, u](const auto&) { return u(kbd_get()); };
    p["2819:0847"] = [this](const auto&) { kbd_flush(); return 0u; };
    p["2819:099D"] = [this](const auto&) { kbd_flush(); return 0u; };
    p["2819:0987"] = [this, u](const auto&) { return u(key_peek_event()); };
    p["2819:098D"] = [this, u](const auto&) { return u(key_next_event()); };
    p["2819:09A1"] = [this, u](const auto& a) { return u(key_translate(a.at(0))); };
    p["2819:09B0"] = [this, u](const auto& a) { return u(zone_remove_checked(fp(a, 0))); };
    p["2819:0AB0"] = [this, u](const auto&) { return u(cursor_show()); };
    p["2819:0B02"] = [this, u](const auto&) { return u(cursor_hide()); };
    p["2819:0B2A"] = [this, u](const auto& a) {
        return u(static_cast<std::uint16_t>(cursor_hide_in_rect(a.at(0), a.at(1), a.at(2), a.at(3))));
    };
    p["2819:0B8A"] = [this, u](const auto&) { return u(cursor_freeze()); };
    p["2819:0B9A"] = [this, u](const auto&) { return u(cursor_unfreeze()); };
    p["2819:0BE0"] = [this](const auto& a) { cursor_define_shape(fp(a, 0), fp(a, 2)); return 0u; };
    p["2819:0C80"] = [this, u](const auto&) { return u(input_init()); };
    p["2819:0CEE"] = [this](const auto&) { input_shutdown(); return 0u; };
    p["2819:0D10"] = [this](const auto& a) { input_timer_slot(a.at(0)); return 0u; };
    p["2819:1297"] = [this](const auto&) { cursor_refresh_shape(); return 0u; };
    p["2819:15B1"] = [this](const auto&) { input_reset(); return 0u; };
    // test helpers: keyboard IRQ (scancode, BIOS word); mouse hardware lives in the probe
    p["KEY:0000"] = [this](const auto& a) { kbd_irq(static_cast<std::uint8_t>(a.at(0)), a.at(1)); return 0u; };
    p["MOUSE:0000"] = [this](const auto& a) {
        mouse.mx = static_cast<std::int16_t>(mouse.mx + static_cast<std::int16_t>(a.at(0)));
        mouse.my = static_cast<std::int16_t>(mouse.my + static_cast<std::int16_t>(a.at(1)));
        mouse.buttons = a.at(2);
        return 0u;
    };
    p["12AF:0217"] = [this](const auto& a) {
        pal_ramp_apply3(fp(a, 0), fp(a, 2), a.at(4), a.at(5), a.at(6), a.at(7));
        return 0u;
    };
    p["2EA0:0F74"] = [this, sw](const auto& a) { text_draw_char(sw(a, 0), sw(a, 1), static_cast<std::uint8_t>(a.at(2))); return 0u; };
    p["2EA0:0F8F"] = [this, sw](const auto& a) { text_draw(sw(a, 0), sw(a, 1), fp(a, 2)); return 0u; };
    p["2EA0:100D"] = [this](const auto& a) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(text_width(fp(a, 0)))); };
    p["2EA0:1062"] = [this](const auto& a) {
        return static_cast<std::uint32_t>(static_cast<std::uint16_t>(char_width(static_cast<std::uint8_t>(a.at(0)))));
    };
    p["2EA0:1175"] = [this](const auto& a) { sprite_recolor(fp(a, 0), static_cast<std::uint8_t>(a.at(2))); return 0u; };
    p["173C:0007"] = [this](const auto&) { panels_load(); return 0u; };
    p["173C:012D"] = [this](const auto& a) { panels_palette(a.at(0)); return 0u; };
    p["1751:000D"] = [this](const auto&) { panel_init(); return 0u; };
    p["1751:0067"] = [this](const auto&) { panel_draw(); return 0u; };
    p["1751:04A2"] = [this](const auto&) { panel_draw_dimmed(); return 0u; };
    p["1751:057D"] = [this](const auto& a) { panel_mode_set(a.at(0)); return 0u; };
    p["1751:05D6"] = [this](const auto& a) { panel_reset(a.at(0)); return 0u; };
    p["1751:0635"] = [this](const auto& a) { panel_hide(a.at(0)); return 0u; };
    p["1751:0655"] = [this](const auto& a) { panel_show(a.at(0)); return 0u; };
    p["1751:0673"] = [this](const auto&) { return static_cast<std::uint32_t>(panel_hit()); };
    p["1751:089B"] = [this](const auto&) { return static_cast<std::uint32_t>(inv_hit()); };
    p["1751:090E"] = [this](const auto& a) { return static_cast<std::uint32_t>(inv_add(a.at(0))); };
    p["1751:099D"] = [this](const auto& a) { return static_cast<std::uint32_t>(inv_remove(a.at(0))); };
    p["1751:0A43"] = [this](const auto& a) { inv_replace(a.at(0), a.at(1)); return 0u; };
    p["1751:0A58"] = [this](const auto& a) { return static_cast<std::uint32_t>(inv_scroll(a.at(0))); };
    p["1751:0ACD"] = [this](const auto& a) { return static_cast<std::uint32_t>(inv_has(a.at(0))); };
    p["1751:0B06"] = [this](const auto& a) { return ret(panel_text(fp(a, 0), a.at(2))); };
    p["13F7:0001"] = [this](const auto& a) { sprite_mark_dirty(fp(a, 0)); return 0u; };
    p["13F7:02D0"] = [this, sw](const auto& a) { sprites_update(sw(a, 0)); return 0u; };
    p["13F7:03A0"] = [this, sw](const auto& a) { sprite_set_frame(fp(a, 0), sw(a, 2)); return 0u; };
    p["13F7:1CF9"] = [this](const auto& a) { sprite_play_seq(fp(a, 0), a.at(2)); return 0u; };
    p["13F7:1DAE"] = [this](const auto& a) { return static_cast<std::uint32_t>(sprite_play_seq_any(fp(a, 0), a.at(2))); };
    p["1F48:009F"] = [this](const auto& a) { return static_cast<std::uint32_t>(ani_find_for_sprite(fp(a, 0))); };
    p["15DC:0AE9"] = [this](const auto& a) { actor_sync_step(fp(a, 0)); return 0u; };
    {
        auto r16 = [](auto v) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(v)); };
        p["15DC:000E"] = [this, r16](const auto& a) { return r16(nod_find_node(a.at(0))); };
        p["15DC:0039"] = [this](const auto& a) { sprite_layer_unlink(fp(a, 0)); return 0u; };
        p["15DC:0164"] = [this](const auto& a) { sprite_layer_link(fp(a, 0)); return 0u; };
        p["15DC:01C3"] = [this, sw](const auto& a) { actor_set_dir_frames(fp(a, 0), sw(a, 2)); return 0u; };
        p["15DC:025E"] = [this, sw](const auto& a) { actor_set_mirror(fp(a, 0), sw(a, 2)); return 0u; };
        p["15DC:02C6"] = [this, sw](const auto& a) { actor_face(fp(a, 0), sw(a, 2)); return 0u; };
        p["15DC:0300"] = [this](const auto& a) { nod_relax(a.at(0), a.at(1)); return 0u; };
        p["15DC:03D1"] = [this, r16](const auto& a) { return r16(walk_next_edge(fp(a, 0))); };
        p["15DC:05C8"] = [this, sw, r16](const auto& a) { return r16(walk_start(fp(a, 0), a.at(2), sw(a, 3))); };
        p["15DC:0838"] = [this, sw](const auto& a) { walk_update(sw(a, 0)); return 0u; };
        p["15DC:0B56"] = [this, sw](const auto& a) { walk_stop(fp(a, 0), sw(a, 2)); return 0u; };
        p["15DC:0B92"] = [this, sw, r16](const auto& a) { return r16(walk_to(fp(a, 0), a.at(2), sw(a, 3))); };
        p["15DC:0D6A"] = [this](const auto& a) { actor_relink(fp(a, 0)); return 0u; };
        p["15DC:0D95"] = [this](const auto& a) { actor_detach(fp(a, 0)); return 0u; };
        p["15DC:0DB4"] = [this, sw](const auto& a) {
            return static_cast<std::uint32_t>(actor_place_on_graph(fp(a, 0), sw(a, 2), a.at(3), sw(a, 4)));
        };
        p["15DC:0E45"] = [this](const auto& a) { actor_remove_from_graph(fp(a, 0)); return 0u; };
        p["15DC:0EAF"] = [this](const auto& a) { nod_set_edge_flags(a.at(0), a.at(1)); return 0u; };
        p["15DC:0EFD"] = [this](const auto& a) { nod_block(fp(a, 0), a.at(2)); return 0u; };
        p["15DC:0F57"] = [this](const auto& a) { nod_unblock(fp(a, 0), a.at(2)); return 0u; };
        p["15DC:0FB0"] = [this](const auto& a) { actor_halt(fp(a, 0)); return 0u; };
        p["15DC:0FF2"] = [this, sw](const auto& a) { return static_cast<std::uint32_t>(walk_to_node(sw(a, 0))); };
        p["15DC:105F"] = [this](const auto&) { player_ani_reset(); return 0u; };
        p["12AF:0035"] = [this, sw, r16](const auto& a) { return r16(walk_advance(fp(a, 0), sw(a, 2))); };
        p["3177:0040"] = [this, r16](const auto& a) {
            std::vector<std::uint16_t> rest(a.begin() + 4, a.end());
            return r16(tc_sprintf(fp(a, 0), fp(a, 2), rest));
        };
        p["3177:0068"] = [this, r16](const auto& a) { return r16(tc_vsprintf(fp(a, 0), fp(a, 2), fp(a, 4))); };
        p["1000:01E2"] = [](const auto& a) {
            return tc_ldiv(static_cast<std::uint32_t>(a.at(0) | a.at(1) << 16), static_cast<std::uint32_t>(a.at(2) | a.at(3) << 16));
        };
    }
    p["19B6:184D"] = [this](const auto& a) { sfx_play_id(a.at(0)); return 0u; };
    p["303D:0024"] = [this](const auto& a) { return static_cast<std::uint32_t>(rnd_range(a.at(0), a.at(1))); };
    p["303D:0006"] = [this](const auto& a) { return rnd_seed(dw(a, 0)); };
    p["1104:069C"] = [this, sw](const auto& a) { snd_play_music(fp(a, 0), sw(a, 2)); return 0u; };
    p["1104:0798"] = [this, sw](const auto& a) { snd_fade_music(sw(a, 0)); return 0u; };
    p["1104:07E9"] = [this](const auto&) { snd_stop_music(); return 0u; };
    p["1104:080B"] = [this](const auto& a) { snd_play_sfx(fp(a, 0), a.at(2), a.at(3)); return 0u; };
    p["1104:0837"] = [this](const auto&) { snd_stop_sfx(); return 0u; };
    p["2975:0283"] = [this](const auto& a) { return static_cast<std::uint32_t>(psm_mus_init(fp(a, 0), a.at(2))); };
    p["2975:02D4"] = [this](const auto&) { psm_mus_shutdown(); return 0u; };
    for (std::uint16_t i = 0; i < 15; ++i) { // MUS stubs (jmp far into the linked module)
        char key[16];
        const auto off = static_cast<std::uint16_t>(0x021C + 5 * i);
        std::snprintf(key, sizeof key, "2975:%04X", off);
        p[key] = [this, off](const auto& a) { return snd_stub(off, a); };
    }
    p["2975:0469"] = [this](const auto& a) {
        return static_cast<std::uint32_t>(psm_dma_init(fp(a, 0), a.at(2), a.at(3), a.at(4), a.at(5)));
    };
    p["2975:050B"] = [this](const auto&) { psm_dma_shutdown(); return 0u; };
    for (std::uint16_t i = 0; i < 25; ++i) { // DMA stubs (jmp far into the linked module)
        char key[16];
        const auto off = static_cast<std::uint16_t>(0x03DC + 5 * i);
        std::snprintf(key, sizeof key, "2975:%04X", off);
        p[key] = [this, off](const auto& a) { return snd_stub(off, a); };
    }
    p["HWTIME:0000"] = [this](const auto& a) { // test step: device time += ticks (lo, hi), IRQs at the block ends
        if (!pchw)
            throw std::logic_error("HWTIME without emulated hardware");
        pchw->sb.run_until(pchw->sb.now() + (a.at(0) | static_cast<std::uint64_t>(a.at(1)) << 16));
        return 0u;
    };
    p["SERVICE:0000"] = [this](const auto& a) { // service chain with registers AX BX CX DX ES DI
        DrvRegs r;
        r.ax = a.at(0);
        r.bx = a.at(1);
        r.cx = a.at(2);
        r.dx = a.at(3);
        r.es = a.at(4);
        r.di = a.at(5);
        psm_service(r);
        return static_cast<std::uint32_t>(r.ax | r.cx << 16);
    };
    // MUS timer routine, called like the timer core does (CS = module segment from the stub)
    p["MUSTICK:0000"] = [this](const auto&) {
        mus_timer(mem.u16(core::ghidra_seg(0x2975), 0x021F));
        return 0u;
    };
    auto u32 = [](std::uint32_t v) { return v; };
    p["1E17:002D"] = [this, u32](const auto& a) { return u32(text_expand(fp(a, 0), fp(a, 2), fp(a, 4), a.at(6))); };
    p["1E17:00B5"] = [this, u32](const auto& a) { return u32(text_copy_to_cr(fp(a, 0), fp(a, 2), a.at(4))); };
    p["1E17:0100"] = [this, u32](const auto& a) { return u32(text_copy_line(fp(a, 0), fp(a, 2), a.at(4))); };
    p["1E17:014F"] = [this, u32](const auto& a) { return u32(text_copy_word(fp(a, 0), fp(a, 2), a.at(4))); };
    p["1E17:01A0"] = [this, sw, u32](const auto& a) { return u32(text_measure(fp(a, 0), a.at(2), sw(a, 3))); };
    p["1E17:01FB"] = [this](const auto& a) { text_flatten(fp(a, 0)); return 0u; };
    p["1D22:0008"] = [this, sw](const auto& a) {
        rect_clamp_into(sw(a, 0), sw(a, 1), sw(a, 2), sw(a, 3), fp(a, 4));
        return 0u;
    };
    p["1D22:0082"] = [this, sw](const auto& a) {
        return static_cast<std::uint16_t>(bubble_layout(fp(a, 0), sw(a, 2), sw(a, 3), fp(a, 4), a.at(6), fp(a, 7)));
    };
    p["1D22:01AF"] = [this](const auto& a) { return static_cast<std::uint16_t>(bubble_draw(fp(a, 0))); };
    p["1D22:0303"] = [this](const auto& a) { menu_clear(fp(a, 0)); return 0u; };
    p["1D22:0345"] = [this](const auto& a) { menu_draw(fp(a, 0)); return 0u; };
    p["1D22:048B"] = [this](const auto& a) { return static_cast<std::uint32_t>(menu_add_option(fp(a, 0), fp(a, 2))); };
    p["1D22:0558"] = [this, sw](const auto& a) { return static_cast<std::uint32_t>(text_wrap_len(fp(a, 0), sw(a, 2))); };
    p["180C:0006"] = [this](const auto& a) { dlg_slot_invalidate(a.at(0)); return 0u; };
    p["180C:003A"] = [this](const auto&) { dlg_dirty_panel(); return 0u; };
    p["180C:004D"] = [this](const auto&) { dlg_dirty_choices(); return 0u; };
    p["180C:008C"] = [this](const auto& a) { return static_cast<std::uint32_t>(dlg_tree_speakers(a.at(0), fp(a, 1))); };
    p["180C:01B6"] = [this](const auto& a) { return static_cast<std::uint16_t>(dlg_text_ctrl(a.at(0), fp(a, 1))); };
    p["180C:02A4"] = [this](const auto& a) { return static_cast<std::uint32_t>(dlg_bubble_pos(a.at(0), a.at(1))); };
    p["180C:048F"] = [this](const auto& a) { dlg_bubble_follow(a.at(0)); return 0u; };
    p["180C:0549"] = [this](const auto& a) { dlg_slot_clear(a.at(0)); return 0u; };
    p["180C:0579"] = [this, sw](const auto& a) { return static_cast<std::uint32_t>(dlg_start_tree(sw(a, 0), a.at(1))); };
    p["180C:05F8"] = [this](const auto& a) { dlg_set_mode(a.at(0)); return 0u; };
    p["180C:0616"] = [this](const auto&) { dlg_mode_default(); return 0u; };
    p["180C:0628"] = [this](const auto& a) { dlg_slot_stop(a.at(0)); return 0u; };
    p["180C:0666"] = [this](const auto& a) { return static_cast<std::uint16_t>(dlg_count_chars(fp(a, 0))); };
    p["180C:069D"] = [this](const auto& a) { return static_cast<std::uint16_t>(dlg_next_bubble(a.at(0))); };
    p["180C:086D"] = [this](const auto& a) { dlg_prepare_text(a.at(0), a.at(1), a.at(2), fp(a, 3)); return 1u; };
    p["180C:0932"] = [this](const auto& a) { return static_cast<std::uint32_t>(dlg_step(a.at(0), a.at(1))); };
    p["180C:0E47"] = [this](const auto&) { dlg_choose(); return 0u; };
    p["180C:0EAB"] = [this](const auto& a) { dlg_init(a.at(0)); return 0u; };
    p["180C:0F22"] = [this](const auto&) { return static_cast<std::uint16_t>(dlg_input()); };
    p["180C:1109"] = [this, sw](const auto& a) { return static_cast<std::uint16_t>(dialog_update(sw(a, 0))); };
    p["180C:1482"] = [this](const auto& a) { dlg_slot_draw(a.at(0)); return 0u; };
    p["180C:154C"] = [this](const auto&) { dlg_menu_draw(); return 0u; };
    p["180C:15F2"] = [this](const auto&) { return static_cast<std::uint16_t>(dialog_draw()); };
    p["180C:164C"] = [this, sw](const auto& a) { return static_cast<std::uint32_t>(dlg_say(sw(a, 0))); };
    p["180C:169E"] = [this, sw](const auto& a) { return static_cast<std::uint32_t>(dlg_say_queued(sw(a, 0))); };
    p["180C:172D"] = [this](const auto& a) {
        return static_cast<std::uint32_t>(dlg_show_text(fp(a, 0), a.at(2), a.at(3), a.at(4), a.at(5), a.at(6)));
    };
    p["180C:17D9"] = [this](const auto& a) { return static_cast<std::uint32_t>(dlg_player_text(fp(a, 0))); };
    p["180C:185C"] = [this, sw](const auto& a) { return static_cast<std::uint32_t>(dlg_say_slot1(sw(a, 0), a.at(1))); };
    p["180C:18B5"] = [this](const auto& a) {
        return static_cast<std::uint32_t>(dlg_say_slot1_random(a.at(0), a.at(1), a.at(2)));
    };
    p["180C:191F"] = [this](const auto& a) { return static_cast<std::uint32_t>(dlg_slot_end(a.at(0))); };
    p["180C:193F"] = [this](const auto& a) { dlg_slot_pause(a.at(0)); return 0u; };
    p["180C:1950"] = [this](const auto& a) { dlg_slot_resume(a.at(0)); return 0u; };
    p["180C:1972"] = [this](const auto& a) { speaker_set_object(a.at(0), a.at(1), fp(a, 2)); return 0u; };
    p["180C:19B4"] = [this](const auto& a) { speaker_set_object2(a.at(0), a.at(1), fp(a, 2)); return 0u; };
    p["180C:19F8"] = [this](const auto& a) { speaker_set(a.at(0), a.at(1), a.at(2), a.at(3)); return 0u; };
    p["180C:1A24"] = [this](const auto& a) { speaker_set_kind(a.at(0), a.at(1)); return 0u; };
    p["180C:1A39"] = [this](const auto&) { return static_cast<std::uint32_t>(dlg_active_speakers()); };
    p["180C:1A5B"] = [this](const auto& a) { dlg_set_event_callback(fp(a, 0)); return 0u; };
    p["180C:1A6D"] = [this](const auto& a) { dlg_enable(a.at(0)); return 0u; };
    p["180C:1A86"] = [this](const auto& a) { dlg_set_1ec2(a.at(0)); return 0u; };
    p["1104:0640"] = [this](const auto& a) { return static_cast<std::uint32_t>(cursor_set_select(a.at(0))); };
    p["1F48:01A1"] = [this](const auto& a) { ani_sprite_reset(fp(a, 0)); return 0u; };
    p["1F48:0260"] = [this](const auto& a) { ani_room_bind(fp(a, 0)); return 0u; };
    p["1F48:06B9"] = [this](const auto& a) { sprite_sync_zone(fp(a, 0)); return 0u; };
    p["1B73:0003"] = [this, sw](const auto& a) { player_load(a.at(0), sw(a, 1)); return 0u; };
    p["1B73:007F"] = [this](const auto& a) { player_free(a.at(0)); return 0u; };
    p["19B6:0004"] = [this](const auto&) { room_enter(); return 0u; };
    p["19B6:0042"] = [this](const auto&) { verb_state_reset(); return 0u; };
    p["19B6:00BB"] = [this](const auto&) { room_show(); return 0u; };
    p["19B6:0202"] = [this](const auto&) { frame_present(); return 0u; };
    p["19B6:13FA"] = [this](const auto&) { status_line_build(); return 0u; };
    p["19B6:018E"] = [this](const auto&) { room_leave(); return 0u; };
    p["19B6:01E9"] = [this](const auto&) { game_frame(); return 0u; };
    p["19B6:0212"] = [this, sw](const auto& a) { room_setup(a.at(0), sw(a, 1)); return 0u; };
    auto rp = [](FarPtr q) { return static_cast<std::uint32_t>(q.seg) << 16 | q.off; };
    p["12D5:0D62"] = [this](const auto&) { room_unload(); return 0u; };
    p["1F48:0611"] = [this](const auto& a) { return static_cast<std::uint32_t>(ani_save_state(fp(a, 0))); };
    p["19B6:064B"] = [this](const auto& a) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(verb_cancel_running(a.at(0)))); };
    p["19B6:068A"] = [this](const auto& a) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(walk_to_object(a.at(0), fp(a, 1)))); };
    p["19B6:0768"] = [this](const auto&) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(verb_check_second())); };
    p["19B6:07EF"] = [this](const auto&) { verb_start_walk(); return 0u; };
    p["19B6:085E"] = [this](const auto& a) { verb_apply_result(a.at(0)); return 0u; };
    p["19B6:08A7"] = [this](const auto&) { verb_on_arrival(); return 0u; };
    p["19B6:098D"] = [this, sw](const auto& a) { verb_poll(sw(a, 0)); return 0u; };
    p["19B6:0A2F"] = [this](const auto& a) { object_hover(a.at(0), fp(a, 1)); return 0u; };
    p["19B6:0C7A"] = [this](const auto& a) { object_select(a.at(0), fp(a, 1)); return 0u; };
    p["19B6:0DB0"] = [this](const auto& a) { return static_cast<std::uint32_t>(room_exit_index(a.at(0))); };
    p["19B6:0DE4"] = [this, rp](const auto& a) { return rp(zone_find_by_id(a.at(0))); };
    p["19B6:0E40"] = [this, rp](const auto& a) { return rp(zone_next_nonexit(fp(a, 0))); };
    p["19B6:0E8E"] = [this](const auto&) { cursor_next_zone(); return 0u; };
    p["19B6:0FB3"] = [this](const auto&) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(input_process())); };
    p["19B6:13D6"] = [this](const auto&) { seq_pending_reset(); return 0u; };
    p["19B6:17D4"] = [this](const auto&) { panel_lock(); return 0u; };
    p["19B6:17E2"] = [this](const auto&) { panel_unlock(); return 0u; };
    p["19B6:186C"] = [this](const auto& a) { return static_cast<std::uint32_t>(room_dialog_event(a.at(0), a.at(1), a.at(2))); };
    p["19B6:1BD2"] = [](const auto&) { return 0u; }; // room_handler_null: retf (AX unchanged, UNVERIFIED)
    p["19B6:1A75"] = [this](const auto& a) { return static_cast<std::uint32_t>(room_ani_event(fp(a, 0), a.at(2))); };
    p["19B6:15DB"] = [this](const auto& a) {
        std::vector<std::uint16_t> trees(a.begin() + 2, a.end());
        return static_cast<std::uint32_t>(dlg_say_next(fp(a, 0), trees));
    };
    p["19B6:164D"] = [this](const auto& a) {
        std::vector<std::uint16_t> trees(a.begin() + 4, a.end());
        return static_cast<std::uint32_t>(dlg_say_next_obj(static_cast<std::int16_t>(a.at(0)),
                                                           static_cast<std::int16_t>(a.at(1)), fp(a, 2), trees));
    };
    for (std::uint16_t h : {0x0001, 0x0029, 0x007B, 0x009D, 0x00B3, 0x00CD, 0x00FD, 0x0131, 0x017B,
                            0x01A5, 0x01C7, 0x01E9, 0x0212, 0x024B, 0x025B, 0x026B, 0x027B, 0x028B}) {
        char k[16];
        std::snprintf(k, sizeof k, "2117:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room05_act(h)); };
    }
    p["1284:0001"] = [this](const auto& a) { return static_cast<std::uint32_t>(roll_seek(static_cast<std::int16_t>(a.at(0)))); };
    p["1284:0079"] = [this](const auto&) { roll_draw(); return 0u; };
    p["1284:015E"] = [this](const auto&) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(roll_build())); };
    p["1284:029A"] = [this](const auto&) { roll_free(); return 0u; };
    for (std::uint16_t h : {0x000F, 0x0043, 0x007D, 0x00FA, 0x012A, 0x0152, 0x0172, 0x0192, 0x01A2,
                            0x01BD, 0x01CD, 0x01DD, 0x01ED, 0x0208}) {
        char k[16];
        std::snprintf(k, sizeof k, "21B0:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room07_act(h)); };
    }
    p["21B0:0223"] = [this](const auto&) { room07_main(); return 0u; };
    p["21B0:0662"] = [this](const auto& a) { room07_ani_event(a.at(2)); return 0u; };
    p["21B0:06B4"] = [this](const auto& a) { room07_dialog_event(a.at(0), a.at(1)); return 0u; };
    p["2340:0008"] = [this](const auto&) { return static_cast<std::uint32_t>(room10_act(0x0008)); };
    p["2340:0018"] = [this](const auto&) { room10_main(); return 0u; };
    p["2340:012A"] = [this](const auto& a) { room10_dialog_event(a.at(0), a.at(1), a.at(2)); return 0u; };
    p["2379:0005"] = [this](const auto&) { return static_cast<std::uint32_t>(room11_act(0x0005)); };
    p["2379:0015"] = [this](const auto&) { room11_main(); return 0u; };
    p["2379:0175"] = [this](const auto& a) { room11_ani_event(a.at(2)); return 0u; };
    p["2379:01CE"] = [this](const auto& a) { room11_dialog_event(a.at(0), a.at(1)); return 0u; };
    p["23CD:0009"] = [this](const auto&) { room12_main(); return 0u; };
    p["23CD:00FF"] = [this](const auto& a) { room12_ani_event(a.at(2)); return 0u; };
    p["23CD:0172"] = [this](const auto& a) { room12_dialog_event(a.at(0), a.at(1), a.at(2)); return 0u; };
    p["207A:0008"] = [this](const auto& a) { return static_cast<std::uint32_t>(room01_cb(a.at(0))); };
    p["207A:0020"] = [this](const auto&) { room01_main(); return 0u; };
    p["207A:01AA"] = [this](const auto& a) { room01_dialog_event(a.at(0), a.at(1), a.at(2)); return 0u; };
    p["209A:0001"] = [this](const auto&) { room02_main(); return 0u; };
    p["209A:0097"] = [this](const auto& a) { room02_ani_event(a.at(2)); return 0u; };
    p["20A7:000A"] = [this](const auto&) { room03_main(); return 0u; };
    p["20A7:0106"] = [this](const auto& a) { room03_ani_event(a.at(2)); return 0u; };
    p["2187:0005"] = [this](const auto&) { room06_main(); return 0u; };
    p["2187:017A"] = [this](const auto& a) { room06_ani_event(a.at(2)); return 0u; };
    p["23FA:0008"] = [this](const auto&) { room13_main(); return 0u; };
    p["23FA:008F"] = [this](const auto& a) { room13_ani_event(a.at(2)); return 0u; };
    p["272B:0009"] = [this](const auto&) { room39_main(); return 0u; };
    p["272B:0118"] = [this](const auto& a) { room39_ani_event(a.at(2)); return 0u; };
    p["2746:0006"] = [this](const auto&) { return static_cast<std::uint32_t>(maze_act_look()); };
    p["2746:0016"] = [this](const auto&) { return static_cast<std::uint32_t>(maze_hint()); };
    p["2746:006E"] = [this](const auto&) { return static_cast<std::uint32_t>(maze_enter_prison()); };
    p["2746:00A4"] = [this](const auto& a) { return static_cast<std::uint32_t>(maze_relax_exit(a.at(0), a.at(1), a.at(2))); };
    p["2746:00F6"] = [this](const auto& a) { maze_flood(a.at(0)); return 0u; };
    p["2746:0188"] = [this](const auto&) { maze_compute_dirs(); return 0u; };
    p["2746:01FE"] = [this](const auto&) { maze_init(); return 0u; };
    p["2746:0226"] = [this](const auto&) { maze_room_main(); return 0u; };
    p["2746:02DE"] = [this](const auto& a) { room79_dialog_event(a.at(0), a.at(1)); return 0u; };
    p["1B7E:0570"] = [this](const auto& a) {
        text_draw_centered(static_cast<std::int16_t>(a.at(0)), static_cast<std::int16_t>(a.at(1)), fp(a, 2));
        return 0u;
    };
    p["1B7E:059C"] = [this](const auto& a) {
        text_draw_centered_xy(static_cast<std::int16_t>(a.at(0)), static_cast<std::int16_t>(a.at(1)), fp(a, 2));
        return 0u;
    };
    p["1C5E:0009"] = [this](const auto&) { options_draw_frame(); return 0u; };
    p["1C5E:00BD"] = [this](const auto& a) { return static_cast<std::uint32_t>(options_confirm(fp(a, 0))); };
    p["1C5E:0436"] = [this](const auto&) { return static_cast<std::uint32_t>(options_menu()); };
    p["1EE6:000E"] = [this](const auto& a) { return cfg_checksum(fp(a, 0)); };
    p["1EE6:0079"] = [this](const auto&) { savegame_load_all(); return 0u; };
    p["1EE6:023F"] = [this](const auto&) { savegame_write(); return 0u; };
    p["1EE6:0371"] = [this](const auto&) { cfg_write(); return 0u; };
    p["1EE6:0444"] = [this](const auto&) { savegame_save(); return 0u; };
    p["1EE6:050F"] = [this](const auto&) { savegame_goto_loaded(); return 0u; };
    p["1EE6:0523"] = [this](const auto&) { savegame_restore(); return 0u; };
    p["1EE6:05D3"] = [this](const auto&) { mouse_speed_apply(); return 0u; };
    p["1B7E:0A70"] = [this](const auto&) { palette_fade_out(); return 0u; };
    p["1D84:0008"] = [this](const auto&) { outro_play(); return 0u; };
    p["2776:0002"] = [this](const auto&) { return static_cast<std::uint32_t>(room41_act(0x0002)); };
    p["2776:0012"] = [this](const auto&) { return static_cast<std::uint32_t>(room41_act(0x0012)); };
    p["2776:0022"] = [this](const auto&) { room41_main(); return 0u; };
    p["2776:01C0"] = [this](const auto& a) { room41_dialog_event(a.at(0), a.at(1)); return 0u; };
    p["27A9:0005"] = [this](const auto&) { return static_cast<std::uint32_t>(room46_act(0x0005)); };
    p["27A9:004A"] = [this](const auto&) { return static_cast<std::uint32_t>(room46_act(0x004A)); };
    p["27A9:008F"] = [this](const auto&) { room46_main(); return 0u; };
    p["27A9:0192"] = [this](const auto& a) { room46_dialog_event(a.at(0), a.at(1)); return 0u; };
    p["19B6:1826"] = [this](const auto&) { cursor_disable(); return 0u; };
    p["2258:0005"] = [this](const auto&) { room08_main(); return 0u; };
    p["2258:0252"] = [this](const auto& a) { room08_ani_event(a.at(2)); return 0u; };
    p["2258:035E"] = [this](const auto& a) { room08_dialog_event(a.at(0), a.at(1), a.at(2)); return 0u; };
    for (std::uint16_t h : {0x0007, 0x003F, 0x0077, 0x00AF, 0x00E7, 0x011F, 0x0134, 0x0152}) {
        char k[16];
        std::snprintf(k, sizeof k, "22C1:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room09_act(h)); };
    }
    p["22C1:0162"] = [this](const auto&) { room09_main(); return 0u; };
    p["22C1:060B"] = [this](const auto& a) { room09_dialog_event(a.at(0), a.at(1), a.at(2)); return 0u; };
    for (std::uint16_t h : {0x000A, 0x0052, 0x00CA, 0x011B, 0x013B, 0x0165, 0x018C, 0x01AC, 0x01D4,
                            0x0202, 0x0254, 0x026F, 0x0289}) {
        char k[16];
        std::snprintf(k, sizeof k, "256B:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room22_act(h)); };
    }
    p["256B:02A5"] = [this](const auto&) { room22_main(); return 0u; };
    p["256B:0379"] = [this](const auto& a) { room22_dialog_event(a.at(0), a.at(1)); return 0u; };
    for (std::uint16_t h : {0x0007, 0x004C, 0x0072, 0x0098, 0x00C7, 0x00FB, 0x0121, 0x013C}) {
        char k[16];
        std::snprintf(k, sizeof k, "2624:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room25_act(h)); };
    }
    p["2624:0157"] = [this](const auto&) { room25_main(); return 0u; };
    p["2624:0281"] = [this](const auto& a) { room25_ani_event(a.at(2)); return 0u; };
    p["2624:032D"] = [this](const auto& a) { room25_dialog_event(a.at(0), a.at(1)); return 0u; };
    for (std::uint16_t h : {0x0003, 0x0029, 0x004F, 0x006A}) {
        char k[16];
        std::snprintf(k, sizeof k, "267B:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room26_act(h)); };
    }
    p["267B:0085"] = [this](const auto&) { room26_main(); return 0u; };
    p["267B:015B"] = [this](const auto& a) { room26_roll_cb(a.at(2)); return 0u; };
    p["267B:01FE"] = [this](const auto& a) { room26_dialog_event(a.at(0), a.at(1)); return 0u; };
    for (std::uint16_t h : {0x000C, 0x0027, 0x0042, 0x0084, 0x0092, 0x00C9}) {
        char k[16];
        std::snprintf(k, sizeof k, "26A0:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room27_act(h)); };
    }
    p["26A0:00E9"] = [this](const auto&) { room27_main(); return 0u; };
    p["26A0:025C"] = [this](const auto& a) { room27_ani_event(a.at(2)); return 0u; };
    p["26A0:0271"] = [this](const auto& a) { room27_dialog_event(a.at(0), a.at(1)); return 0u; };
    for (std::uint16_t h : {0x0009, 0x0033, 0x0059, 0x0074, 0x0082}) {
        char k[16];
        std::snprintf(k, sizeof k, "26D7:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room28_act(h)); };
    }
    p["26D7:00AA"] = [this](const auto&) { room28_main(); return 0u; };
    p["26D7:0130"] = [this](const auto& a) { room28_dialog_event(a.at(0), a.at(1)); return 0u; };
    for (std::uint16_t h : {0x000D, 0x0028, 0x003D}) {
        char k[16];
        std::snprintf(k, sizeof k, "26EB:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room29_act(h)); };
    }
    p["26EB:0058"] = [this](const auto&) { room29_main(); return 0u; };
    p["26EB:010B"] = [this](const auto& a) { room29_ani_event(a.at(2)); return 0u; };
    p["26EB:014B"] = [this](const auto& a) { room29_dialog_event(a.at(0), a.at(1), a.at(2)); return 0u; };
    for (std::uint16_t h : {0x000F, 0x002D, 0x005B, 0x00AE, 0x00D7}) {
        char k[16];
        std::snprintf(k, sizeof k, "2407:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room14_act(h)); };
    }
    p["2407:0067"] = [this](const auto& a) { return static_cast<std::uint32_t>(room14_cb(a.at(0))); };
    p["2407:00E5"] = [this](const auto&) { room14_main(); return 0u; };
    p["2407:0205"] = [this](const auto& a) { room14_ani_event(a.at(2)); return 0u; };
    p["2407:02C0"] = [this](const auto& a) { room14_dialog_event(a.at(0), a.at(1), a.at(2)); return 0u; };
    for (std::uint16_t h : {0x000D, 0x006E, 0x00C0, 0x00D1}) {
        char k[16];
        std::snprintf(k, sizeof k, "245B:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room15_act(h)); };
    }
    p["245B:00F1"] = [this](const auto&) { room15_main(); return 0u; };
    p["245B:019E"] = [this](const auto& a) { room15_dialog_event(a.at(0), a.at(1)); return 0u; };
    for (std::uint16_t h : {0x0000, 0x001B, 0x0027}) {
        char k[16];
        std::snprintf(k, sizeof k, "24DE:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room17_act(h)); };
    }
    p["24DE:0059"] = [this](const auto&) { room17_main(); return 0u; };
    p["24DE:0133"] = [this](const auto& a) { room17_dialog_event(a.at(0), a.at(1)); return 0u; };
    for (std::uint16_t h : {0x000B, 0x0020, 0x0056, 0x00BF}) {
        char k[16];
        std::snprintf(k, sizeof k, "2485:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room16_act(h)); };
    }
    p["2485:00D0"] = [this](const auto&) { room16_main(); return 0u; };
    p["2485:0255"] = [this](const auto& a) { room16_ani_event(a.at(2)); return 0u; };
    p["2485:02C8"] = [this](const auto& a) { room16_dialog_event(a.at(0), a.at(1), a.at(2)); return 0u; };
    p["2523:0009"] = [this](const auto& a) { return static_cast<std::uint32_t>(room20_cb(a.at(0))); };
    p["2523:0053"] = [this](const auto&) { return static_cast<std::uint32_t>(room20_act(0x0053)); };
    p["2523:00AF"] = [this](const auto&) { return static_cast<std::uint32_t>(room20_act(0x00AF)); };
    p["2523:00C0"] = [this](const auto&) { room20_main(); return 0u; };
    p["2523:01DA"] = [this](const auto& a) { room20_dialog_event(a.at(0), a.at(1)); return 0u; };
    p["254F:0005"] = [this](const auto&) { return static_cast<std::uint32_t>(room21_act(0x0005)); };
    p["254F:0059"] = [this](const auto&) { return static_cast<std::uint32_t>(room21_act(0x0059)); };
    p["254F:00BD"] = [this](const auto&) { room21_main(); return 0u; };
    p["254F:0146"] = [this](const auto& a) { room21_dialog_event(a.at(0), a.at(1)); return 0u; };
    p["25A5:0006"] = [this](const auto&) { return static_cast<std::uint32_t>(room23_act(0x0006)); };
    p["25A5:0055"] = [this](const auto&) { return static_cast<std::uint32_t>(room23_act(0x0055)); };
    p["25A5:0093"] = [this](const auto&) { room23_main(); return 0u; };
    p["25A5:0254"] = [this](const auto& a) { room23_dialog_event(a.at(0), a.at(1)); return 0u; };
    for (std::uint16_t h : {0x000F, 0x0064, 0x008A}) {
        char k[16];
        std::snprintf(k, sizeof k, "25EB:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room24_act(h)); };
    }
    p["25EB:00B8"] = [this](const auto&) { room24_main(); return 0u; };
    p["25EB:0226"] = [this](const auto& a) { room24_ani_event(a.at(2)); return 0u; };
    p["25EB:0243"] = [this](const auto& a) { room24_dialog_event(a.at(0), a.at(1)); return 0u; };
    p["2117:02A6"] = [this](const auto&) { room05_main(); return 0u; };
    p["2117:048F"] = [this](const auto& a) { room05_ani_event(a.at(2)); return 0u; };
    p["2117:050A"] = [this](const auto& a) { room05_dialog_event(a.at(0), a.at(1)); return 0u; };
    p["19B6:16C4"] = [this](const auto& a) {
        return static_cast<std::uint32_t>(verb_set_target(static_cast<std::int16_t>(a.at(0)),
                                                          static_cast<std::int16_t>(a.at(1)),
                                                          static_cast<std::int16_t>(a.at(2))));
    };
    p["20BC:000E"] = [this](const auto&) { return static_cast<std::uint32_t>(room04_act_000E()); };
    for (std::uint16_t h : {0x009B, 0x00AB, 0x0144, 0x0162}) {
        char k[16];
        std::snprintf(k, sizeof k, "20BC:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room04_act_simple(h)); };
    }
    p["20BC:00C9"] = [this](const auto&) { return static_cast<std::uint32_t>(room04_act_00C9()); };
    p["20BC:0120"] = [this](const auto&) { return static_cast<std::uint32_t>(room04_act_0120()); };
    p["20BC:0173"] = [this](const auto&) { return static_cast<std::uint32_t>(room04_act_0173()); };
    p["20BC:0196"] = [this](const auto&) { room04_main(); return 0u; };
    p["20BC:02F7"] = [this](const auto& a) { room04_ani_event(a.at(2)); return 0u; };
    p["20BC:030C"] = [this](const auto& a) { room04_dialog_event(a.at(0), a.at(1)); return 0u; };
    for (std::uint16_t h : {0x0003, 0x0035, 0x007A, 0x0095, 0x00A5, 0x00B5, 0x00D0}) {
        char k[16];
        std::snprintf(k, sizeof k, "24F9:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(room18_act(h)); };
    }
    p["24F9:00EB"] = [this](const auto&) { rooms18_main(); return 0u; };
    p["24F9:01B4"] = [this](const auto& a) { return static_cast<std::uint32_t>(rooms18_door_cb(a.at(0))); };
    p["24F9:01E8"] = [this](const auto& a) { rooms18_ani_event(fp(a, 0), a.at(2)); return 0u; };
    p["2715:0007"] = [this](const auto&) { return static_cast<std::uint32_t>(room36_act_0007()); };
    p["2715:0079"] = [this](const auto&) { ds.set16(0x2D38, 0x0D); return 5u; };
    p["2715:0087"] = [this](const auto&) { ds.set16(0x2D38, 0x0D); return 1u; };
    p["2715:0095"] = [this](const auto&) { room36_main(); return 0u; };
    p["2715:0164"] = [](const auto&) { return 0u; }; // room36_ani_event: push bp; mov bp, sp; pop bp; retf
    p["19B6:1820"] = [this](const auto&) { action_mark_skippable(); return 0u; };
    p["1FE3:000E"] = [this](const auto& a) { return static_cast<std::uint32_t>(exit_pass_cb(a.at(0))); };
    p["1FE3:0112"] = [this](const auto&) { return static_cast<std::uint32_t>(glob_act_0112()); };
    for (std::uint16_t h : {0x013E, 0x014E, 0x0172, 0x0180, 0x0190, 0x01AC, 0x01BC, 0x01D7, 0x01F3, 0x020F, 0x0233,
                            0x02E6, 0x030A, 0x0318, 0x0326, 0x06FD, 0x0718, 0x083A}) {
        char k[16];
        std::snprintf(k, sizeof k, "1FE3:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(glob_act_simple(h)); };
    }
    for (std::uint16_t h : {0x0334, 0x037D, 0x03BB, 0x05F6, 0x063F}) {
        char k[16];
        std::snprintf(k, sizeof k, "1FE3:%04X", h);
        p[k] = [this, h](const auto&) { return static_cast<std::uint32_t>(glob_act_text(h)); };
    }
    p["1FE3:0257"] = [this](const auto&) { return static_cast<std::uint32_t>(glob_act_0257()); };
    p["1FE3:02B1"] = [this](const auto&) { return static_cast<std::uint32_t>(glob_act_02B1()); };
    p["1FE3:0404"] = [this](const auto&) { return static_cast<std::uint32_t>(glob_act_0404()); };
    p["1FE3:04AE"] = [this](const auto&) { return static_cast<std::uint32_t>(glob_act_04AE()); };
    p["1FE3:0518"] = [this](const auto&) { return static_cast<std::uint32_t>(glob_act_0518()); };
    p["1FE3:068F"] = [this](const auto&) { return static_cast<std::uint32_t>(glob_act_068F()); };
    p["1FE3:0733"] = [this](const auto&) { return static_cast<std::uint32_t>(glob_act_0733()); };
    p["1FE3:07D2"] = [this](const auto&) { return static_cast<std::uint32_t>(glob_act_07D2()); };
    p["1FE3:0848"] = [this](const auto& a) { return static_cast<std::uint32_t>(exit_walk_cancel(a.at(0))); };
    p["1FE3:088A"] = [this](const auto& a) { exit_walk_start(a.at(0)); return 0u; };
    p["19B6:0465"] = [this](const auto& a) { return static_cast<std::uint32_t>(action_escape(a.at(0))); };
    p["19B6:1588"] = [this, sw](const auto& a) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(world_update(sw(a, 0)))); };
    p["16E3:0005"] = [this](const auto& a) { sprite_draw_entry(fp(a, 0)); return 0u; };
    p["16E3:01E1"] = [this](const auto&) { room_redraw(); return 0u; };
    p["16E3:047E"] = [this, rp](const auto& a) { return rp(room_find_layer_sprite(a.at(0))); };
    p["16E3:04EF"] = [this, rp](const auto& a) { return rp(room_find_object(a.at(0))); };
    p["1F48:074B"] = [this](const auto& a) { return static_cast<std::uint32_t>(layer_is_open(a.at(0))); };
    p["1F48:0784"] = [this, rp](const auto& a) { return rp(layer_group_show(a.at(0))); };
    p["1F48:08AA"] = [this, rp](const auto& a) { return rp(layer_group_hide(a.at(0))); };
    p["1F48:096E"] = [this, rp, sw](const auto& a) { return rp(layer_set_frame(a.at(0), sw(a, 1))); };
    p["2FF3:0005"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_open(fp(a, 0), static_cast<std::uint8_t>(a.at(2)))); };
    p["2FF3:003A"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_create(fp(a, 0), static_cast<std::uint8_t>(a.at(2)))); };
    p["2FF3:00BE"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_write(a.at(0), fp(a, 1), a.at(3))); };
    p["2FF3:0071"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_close(a.at(0))); };
    p["2FF3:009F"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_read(a.at(0), fp(a, 1), a.at(3))); };
    p["2FF3:01AA"] = [this](const auto& a) { return static_cast<std::uint32_t>(dos_seek(a.at(0), static_cast<std::int32_t>(dw(a, 1)))); };
    p["3017:0015"] = [this](const auto& a) { return static_cast<std::uint32_t>(dos_file_size(fp(a, 0))); };
    return probes_;
}

} // namespace bifi::engine
