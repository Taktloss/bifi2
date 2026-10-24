// Bi-Fi 2 source port – XP01 engine object and the probe table for differential tests.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

namespace bifi::engine {

Xp01::Xp01(core::DosMemory& m, core::Dos* d)
    : mem(m), dos(d), ds(m, core::ghidra_seg(0x350A)), heap(m),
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
    p["19B6:184D"] = [this](const auto& a) { sfx_play_id(a.at(0)); return 0u; };
    p["303D:0024"] = [this](const auto& a) { return static_cast<std::uint32_t>(rnd_range(a.at(0), a.at(1))); };
    p["303D:0006"] = [this](const auto& a) { return rnd_seed(dw(a, 0)); };
    p["1104:069C"] = [this, sw](const auto& a) { snd_play_music(fp(a, 0), sw(a, 2)); return 0u; };
    p["1104:0798"] = [this, sw](const auto& a) { snd_fade_music(sw(a, 0)); return 0u; };
    p["1104:07E9"] = [this](const auto&) { snd_stop_music(); return 0u; };
    p["1104:080B"] = [this](const auto& a) { snd_play_sfx(fp(a, 0), a.at(2)); return 0u; };
    p["1104:0837"] = [this](const auto&) { snd_stop_sfx(); return 0u; };
    p["1F48:01A1"] = [this](const auto& a) { ani_sprite_reset(fp(a, 0)); return 0u; };
    p["1F48:0260"] = [this](const auto& a) { ani_room_bind(fp(a, 0)); return 0u; };
    p["1F48:06B9"] = [this](const auto& a) { sprite_sync_zone(fp(a, 0)); return 0u; };
    p["1B73:0003"] = [this, sw](const auto& a) { player_load(a.at(0), sw(a, 1)); return 0u; };
    p["1B73:007F"] = [this](const auto& a) { player_free(a.at(0)); return 0u; };
    p["19B6:0004"] = [this](const auto&) { room_enter(); return 0u; };
    p["16E3:0005"] = [this](const auto& a) { sprite_draw_entry(fp(a, 0)); return 0u; };
    p["16E3:01E1"] = [this](const auto&) { room_redraw(); return 0u; };
    p["2FF3:0005"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_open(fp(a, 0), static_cast<std::uint8_t>(a.at(2)))); };
    p["2FF3:0071"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_close(a.at(0))); };
    p["2FF3:009F"] = [this](const auto& a) { return static_cast<std::uint16_t>(dos_read(a.at(0), fp(a, 1), a.at(3))); };
    p["2FF3:01AA"] = [this](const auto& a) { return static_cast<std::uint32_t>(dos_seek(a.at(0), static_cast<std::int32_t>(dw(a, 1)))); };
    p["3017:0015"] = [this](const auto& a) { return static_cast<std::uint32_t>(dos_file_size(fp(a, 0))); };
    return probes_;
}

} // namespace bifi::engine
