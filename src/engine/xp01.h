// Bi-Fi 2 source port – XP01 (game engine). Ported functions operate on the emulated DOS
// memory through the original addresses (docs/ARCHITECTURE.md §4). Each function carries an
// "orig:" comment with its Ghidra address; module = source file engine/mSSSS.cpp.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/dos.h"
#include "core/dosmem.h"
#include "core/heap.h"
#include "core/pchw.h"
#include "core/vtime.h"
#include "gfx/dirty.h"
#include "gfx/sprite.h"

namespace bifi::engine {

using core::FarPtr;

struct FatalExit : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Xp01 {
public:
    Xp01(core::DosMemory& mem, core::Dos* dos = nullptr);

    core::DosMemory& mem;
    core::Dos* dos; // file services (nullptr in pure memory tests)
    core::Segment ds; // DGROUP (Ghidra 350A)
    core::Heap heap;  // 307D (see core/heap.h)
    gfx::DirtyMap dirty; // 2C3C, state in its code segment (flags CS:0000, spans CS:0FA0)

    // ---- memory helpers on far pointers ----
    std::uint8_t b(FarPtr p, int o = 0) const { return mem.u8(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    std::uint16_t w(FarPtr p, int o = 0) const { return mem.u16(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    std::uint32_t d(FarPtr p, int o = 0) const { return mem.u32(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    FarPtr ptr(FarPtr p, int o = 0) const { return mem.ptr(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    void setb(FarPtr p, int o, std::uint8_t v) { mem.set8(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setw(FarPtr p, int o, std::uint16_t v) { mem.set16(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setd(FarPtr p, int o, std::uint32_t v) { mem.set32(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setptr(FarPtr p, int o, FarPtr v) { mem.set_ptr(p.seg, static_cast<std::uint16_t>(p.off + o), v); }

    // ---- 10D7: pointers and block copies ----
    std::uint16_t reloc_offset_list(FarPtr table);                       // 10D7:0147
    void reloc_offsets(FarPtr base, FarPtr table, std::uint16_t n);       // 10D7:018C
    void reloc_offsets_nz(FarPtr base, FarPtr table, std::uint16_t n);    // 10D7:01C9
    static FarPtr ptr_normalize(FarPtr p);                                // 10D7:020D
    static FarPtr ptr_add(FarPtr p, std::uint32_t off);                   // 10D7:0220
    void mem_copy_huge(FarPtr src, FarPtr dst, std::uint32_t n);          // 10D7:0243

    // ---- 306F: memory block routines ----
    void mem_set(FarPtr dst, std::uint8_t v, std::uint16_t n);           // 306F:0000
    void mem_copy(FarPtr src, FarPtr dst, std::uint16_t n);              // 306F:001E
    std::int16_t mem_cmp_len(FarPtr a, FarPtr b, std::int16_t n);         // 306F:0042

    // ---- 3044: strings (assembler) ----
    std::uint16_t wstrlen(FarPtr s);                                       // 3044:000C
    FarPtr str_rfind(FarPtr s, std::uint8_t c);                            // 3044:0032
    FarPtr str_find(FarPtr s, std::uint8_t c);                             // 3044:0062
    void str_copy_n(FarPtr src, FarPtr dst, std::uint16_t n);              // 3044:00BA
    void str_copy(FarPtr src, FarPtr dst);                                 // 3044:00E8
    FarPtr str_cat(FarPtr dst, FarPtr src);                                // 3044:014C
    std::int16_t str_cmp(FarPtr a, FarPtr b);                              // 3044:010E
    FarPtr str_upper(FarPtr s);                                            // 3044:0272
    std::uint16_t str_len(FarPtr s);                                       // 3044:0296

    // ---- 2E84: RIB unpacker (assembler) ----
    void rib_unpack(FarPtr buf, std::uint32_t packed, std::uint32_t unpacked); // 2E84:0000

    // ---- 1104 / 10D7: files, groups, allocation with abort ----
    std::int16_t file_read_huge(std::uint16_t handle, FarPtr buf, std::uint32_t n);  // 10D7:0073
    std::int16_t file_write_huge(std::uint16_t handle, FarPtr buf, std::uint32_t n); // 10D7:00DD
    FarPtr unpack_in_memory(FarPtr src, std::uint32_t srclen, FarPtr dst, std::uint32_t dstmax); // 1104:09C0
    void path_make(FarPtr name, FarPtr dst, std::uint16_t max);           // 1104:0CE7
    std::uint32_t file_load_into(FarPtr name, FarPtr buf, std::uint32_t max); // 1104:0D58
    void file_save(FarPtr name, FarPtr buf, std::uint32_t n);             // 1104:0E0D
    FarPtr xalloc(std::uint32_t size);                                    // 1104:0F42
    void sys_init();                                                      // 1104:000A
    std::uint16_t dos_handlers_install(std::uint16_t table_size);        // 2FB8:0270 (memory part)
    std::uint16_t ptrlist_append(FarPtr list, std::uint32_t value);       // 1104:097A
    FarPtr res_load_from_group(FarPtr group, std::uint16_t i);            // 1104:109C (near)
    void version_check();                                                 // 1104:10F1 (near)
    void file_seek_or_die(FarPtr name, std::uint16_t handle, std::uint32_t pos); // 1104:106B
    FarPtr fgroup_open(FarPtr name, FarPtr fg);                           // 1104:11A9
    FarPtr fgroup_load(FarPtr fg, std::uint16_t idx, FarPtr buf, std::uint32_t max); // 1104:1556
    void fgroup_close_file(FarPtr fg);                                    // 1104:16FC
    std::uint32_t memgroup_size(FarPtr table, std::uint16_t i);           // 1104:172F
    FarPtr memgroup_get(FarPtr table, std::uint16_t i, FarPtr buf, std::uint32_t max); // 1104:175E
    std::uint16_t memgroup_reloc(FarPtr table);                            // 1104:17A5
    // ---- 1000: Turbo C runtime ----
    static FarPtr huge_add_assign(FarPtr p, std::int32_t v);              // 1000:02F2
    static FarPtr huge_sub_assign(FarPtr p, std::int32_t v);              // 1000:0336
    static std::uint32_t tc_lxlsh(std::uint32_t v, std::uint8_t cl);      // 1000:0290
    static std::uint32_t tc_lxmul(std::uint32_t a, std::uint32_t b);      // 1000:01C8
    static std::uint32_t tc_ldiv(std::uint32_t a, std::uint32_t b);       // 1000:01E2
    static std::uint32_t tc_lxrsh(std::uint32_t v, std::uint8_t cl);      // 1000:02B1
    // ---- 3110/3122/3177: Turbo C printf family ----
    static std::size_t tc_longtoa_into(std::uint8_t* out, std::uint32_t v, std::uint16_t radix, bool sgn,
                                       std::uint8_t base);                // 3110:0007
    void tc_strputn(FarPtr outp, const std::uint8_t* src, std::uint16_t n); // 3177:000B
    std::int16_t tc_vprinter(FarPtr args, FarPtr fmt, FarPtr outp);       // 3122:0034
    std::int16_t tc_vsprintf(FarPtr buf, FarPtr fmt, FarPtr args);        // 3177:0068
    std::int16_t tc_sprintf(FarPtr buf, FarPtr fmt, std::span<const std::uint16_t> args); // 3177:0040
    std::uint32_t far_call(FarPtr fn, const std::vector<std::uint16_t>& args); // lcall [ptr]
    // Differential tests only: far_call to an unported address holding "mov ax, imm16; retf"
    // (B8 lo hi CB) returns imm16 (test stubs written by the harness). Off in the game.
    bool test_stubs = false;
    // Development mode only (not original behaviour): far calls to unported functions are
    // reported through `on_unported` and return 0 instead of throwing.
    bool lenient_unported = false;
    bool is_ported(FarPtr fn); // a far call to `fn` reaches a ported function
    std::function<void(const std::string&)> on_unported;

    // ---- 1EC8: samples ----
    FarPtr sample_file_load(std::int16_t n);                              // 1EC8:0005
    FarPtr sample_get(std::int16_t slot);                                 // 1EC8:00AD
    void room_samples_load(std::int16_t room);                            // 1EC8:00FA
    void room_samples_free();                                             // 1EC8:0187
    void global_samples_load();                                           // 1EC8:01CC

    FarPtr cmdline_option(FarPtr name, std::uint16_t mode);               // 1104:0E6C

    // ---- 1060: main program ----
    FarPtr optname_decode(FarPtr dst, FarPtr src);                        // 1060:05BA (near)
    std::uint16_t optname_check(std::uint16_t flag, FarPtr a, FarPtr b);  // 1060:067C (near)
    std::uint16_t debug_flags_from_cmdline();                             // 1060:06C7 (near)
    void game_init_resources();                                           // 1060:02CF (near)
    void xp01_main();                                                     // 1060:000A
    void main_special_state();                                            // 1060:04BF
    void main_room_repeat(std::uint16_t cx);                              // 1060:054A (near)
    void main_room_back();                                                // 1060:05A3 (near)
    std::uint16_t timer_set_base_rate(std::uint16_t divisor);             // 29C8:166D
    std::uint16_t parse_uint(FarPtr s);                                   // 300F:0026
    FarPtr utoa_static(std::uint16_t v);                                  // 302C:000E
    FarPtr itoa_static(std::int16_t v);                                   // 302C:0036

    // ---- 12D5: rooms (+ helpers 12AF, 1C59, 1F48, 3076) ----
    void room_load();                                                     // 12D5:010A
    void room_load_devfiles(FarPtr ptrs, FarPtr sizes, FarPtr fi, std::int16_t room, FarPtr digits); // 12D5:0002 (near)
    std::uint16_t nod_reloc(FarPtr nod);                                  // 12AF:0000
    FarPtr song_get(std::int16_t n);                                      // 1C59:0006
    FarPtr room_music_get(std::int16_t room);                             // 1C59:002E
    std::uint16_t room_kind();                                            // 1F48:082B
    FarPtr path_set_ext(FarPtr path, FarPtr ext);                         // 3076:0002
    FarPtr path_find_ext(FarPtr s);                                       // 3076:002A

    // ---- 1E40: action tables ----
    void actions_set_global(FarPtr table);                                // 1E40:000C
    void actions_set_room(FarPtr table);                                  // 1E40:0031
    std::int16_t actions_dispatch(std::uint16_t events);                  // 1E40:009C
    bool actions_match(std::uint16_t seg, std::uint16_t si, std::uint16_t bx, std::uint16_t cx, std::uint16_t dx,
                       std::uint16_t& ax);                                // 1E40:0141 (near)
    std::uint16_t actions_link(FarPtr table);                             // 1E40:005A (near)

    // ---- 2C3C: dirty blocks (gfx::DirtyMap on the memory) ----
    void dirty_clear_all() { dirty.clear_all(); }                                      // 2C3C:1FA4
    void dirty_age() { dirty.age(); }                                                  // 2C3C:1FB5
    void dirty_mark_all() { dirty.mark_all(); }                                        // 2C3C:1FC4
    void dirty_mark(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h);   // 2C3C:2036
    void dirty_mark_or(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h); // 2C3C:2063
    void dirty_mark3(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h);  // 2C3C:2094
    std::int16_t dirty_test(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h); // 2C3C:20C1
    std::int16_t dirty_test_spread(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h); // 2C3C:20F2
    std::int16_t dirty_test_spread_or(std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h); // 2C3C:2134
    void dirty_copy_blocks(FarPtr src, FarPtr dst);                       // 2C3C:217A
    void dirty_build_spans() { dirty.build_spans(); }                     // 2C3C:21EA
    void dirty_copy_spans(FarPtr src, FarPtr dst);                        // 2C3C:226E
    void dirty_copy_age(FarPtr src, FarPtr dst);                          // 2C3C:22B6
    void copy_rect_mark(FarPtr src, FarPtr dst, std::int16_t x, std::int16_t y, std::int16_t w, std::int16_t h); // 2C3C:2326
    std::int16_t dirty_to_tilemap(FarPtr map, std::int16_t tw, std::int16_t th, std::int16_t cols, std::int16_t rows); // 2C3C:23C0

    // ---- palette: 10D7 (DAC), 1104 (shadow DS:19E8), 12AF (ramps CS:00A0) ----
    void vga_set_palette(FarPtr rgb, std::uint16_t start, std::uint16_t count);             // 10D7:0008
    void pal_scale(FarPtr src, FarPtr dst, std::uint16_t count, std::uint16_t factor);      // 10D7:002B
    void pal_set(FarPtr rgb, std::uint16_t start, std::uint16_t count);                     // 1104:08D1
    void pal_load(FarPtr p);                                                                // 1104:090E
    void pal_ramp_build(std::uint16_t ramp, std::uint16_t start, std::uint16_t n);          // 12AF:01A0
    void pal_ramp_apply(FarPtr src, FarPtr dst, std::uint16_t count);                       // 12AF:01EF
    void pal_ramp_apply3(FarPtr src, FarPtr dst, std::uint16_t r, std::uint16_t g, std::uint16_t b,
                         std::uint16_t count);                                                  // 12AF:0217

    // ---- 1DE4: image effects ----
    std::uint16_t rect_lerp(FarPtr r, std::uint16_t t);                                     // 1DE4:004E
    void span_image_blit(FarPtr img, FarPtr surf);                                          // 1DE4:00A0
    void checker_fill(std::uint16_t x, std::uint16_t y, std::uint16_t w, std::uint16_t h, FarPtr surf); // 1DE4:00D7
    void rect_set_bit7(std::uint16_t x, std::uint16_t y, std::uint16_t w, std::uint16_t h, FarPtr surf); // 1DE4:0123
    void image_to_grey(FarPtr rgb, std::uint16_t base, FarPtr src, FarPtr dst);             // 1DE4:0158
    void image_mosaic(FarPtr src, FarPtr dst, std::uint16_t bw, std::uint16_t bh);          // 1DE4:01B7
    void image_add_rect(FarPtr img, std::uint16_t x, std::uint16_t y, std::uint16_t w, std::uint16_t h,
                        std::uint8_t delta);                                                // 1DE4:0258
    void copy_band_interlaced(FarPtr src, FarPtr dst, std::uint16_t w);                     // 1DE4:0289
    void clear_band_interlaced(FarPtr dst, std::uint16_t w);                                // 1DE4:02EA

    // ---- 1B7E: screen output and effects (engine buffer *DS:1D24, screen *DS:02C4) ----
    void screen_present();                                                                  // 1B7E:000E
    void palette_fade_out();                                                                // 1B7E:0A70
    void text_draw_centered(std::int16_t x, std::int16_t y, FarPtr s);                      // 1B7E:0570
    void text_draw_centered_xy(std::int16_t x, std::int16_t y, FarPtr s);                   // 1B7E:059C
    void outro_play();                                                                      // 1D84:0008
    void gfx_state_save(FarPtr buf);                                                        // 1B7E:00F0
    void gfx_state_restore(FarPtr buf);                                                     // 1B7E:013B
    void draw_frame_bars(FarPtr img, std::uint16_t x, std::uint16_t y, std::uint16_t w, std::uint16_t h,
                         std::uint16_t bw, std::uint16_t bh);                               // 1B7E:0186
    void room_transition(std::uint16_t mask);                                               // 1B7E:0215
    void screen_curtain_in();                                                               // 1B7E:039F
    void clip_reset_full();                                                                 // 1B7E:053C
    void screen_bands_in();                                                                 // 1B7E:0C80
    void screen_bands_out();                                                                // 1B7E:0D39

    // ---- 2819: input and mouse cursor (state DS:0394…04A0, 1980…19BC; ring CS:06D0) ----
    void cursor_set_pos(std::int16_t x, std::int16_t y);                                   // 2819:0000
    FarPtr input_peek_event();                                                             // 2819:01A2
    FarPtr input_get_event();                                                              // 2819:01B0
    void zone_remove(FarPtr z);                                                            // 2819:0210
    void zone_drop_first(std::uint16_t n);                                                 // 2819:0233
    void cursor_save_bg_from(FarPtr dst, FarPtr src);                                      // 2819:03CA
    void cursor_draw_to(FarPtr img, FarPtr dst);                                           // 2819:0409
    void kbd_restore();                                                                    // 2819:0544
    void kbd_set_keymap(FarPtr scancodes);                                                 // 2819:055F
    std::int16_t kbd_gamekeys_mode(std::int16_t on);                                       // 2819:0590
    std::uint16_t kbd_peek();                                                              // 2819:07E9
    std::uint16_t kbd_wait();                                                              // 2819:07ED
    std::uint16_t kbd_get();                                                               // 2819:0843
    void kbd_flush();                                                                      // 2819:0847, 099D
    std::uint16_t key_peek_event();                                                        // 2819:0987
    std::uint16_t key_next_event();                                                        // 2819:098D
    std::uint16_t key_wait_event();                                                        // 2819:0993
    std::uint16_t key_translate(std::uint16_t key);                                        // 2819:09A1
    std::uint16_t zone_remove_checked(FarPtr z);                                           // 2819:09B0
    void zone_append(FarPtr z);                                                            // 2819:0A35 (near)
    void zone_insert_before(FarPtr z, FarPtr n);                                           // 2819:0A67 (near)
    void zone_insert_after(FarPtr z, FarPtr n);                                            // 2819:0A8E (near)
    std::uint16_t cursor_show();                                                           // 2819:0AB0
    std::uint16_t cursor_hide();                                                           // 2819:0B02
    std::int16_t cursor_hide_in_rect(std::uint16_t x, std::uint16_t y, std::uint16_t w, std::uint16_t h); // 2819:0B2A
    std::uint16_t cursor_freeze();                                                         // 2819:0B8A
    std::uint16_t cursor_unfreeze();                                                       // 2819:0B9A
    void cursor_define_shape(FarPtr src, FarPtr dst);                                      // 2819:0BE0
    std::uint16_t input_init();                                                            // 2819:0C80
    void input_shutdown();                                                                 // 2819:0CEE
    void input_timer_slot(std::uint16_t ticks);                                            // 2819:0D10
    void cursor_refresh_shape();                                                           // 2819:1297
    void input_reset();                                                                    // 2819:15B1
    // Keyboard IRQ: scancode from port 60h; `bios_word` = what the BIOS INT 9 stores.
    void kbd_irq(std::uint8_t scancode, std::uint16_t bios_word);

    // ---- mouse hardware (INT 33h driver model; the platform fills it) ----
    struct MouseHw {
        bool present = false;
        std::int16_t mx = 0, my = 0;  // mickeys since the last INT 33h/0Bh
        std::uint16_t buttons = 0;    // INT 33h/05h AX
    } mouse;
    bool mouse_reset() { return mouse.present; }                          // INT 33h/00h
    std::pair<std::int16_t, std::int16_t> mouse_read_mickeys()            // INT 33h/0Bh
    {
        auto r = std::pair{mouse.mx, mouse.my};
        mouse.mx = mouse.my = 0;
        return r;
    }
    std::uint16_t mouse_buttons() const { return mouse.buttons; }         // INT 33h/05h

    // ---- 2B72: drawing surface (state CS:02EE far pixels, CS:02F2 w/pitch, CS:02F4 h) ----
    void surf_get_image(std::uint16_t x, std::uint16_t y, std::uint16_t w, std::uint16_t h, FarPtr dst); // 2B72:0008
    void surf_put_image(std::uint16_t x, std::uint16_t y, FarPtr img);                     // 2B72:0048
    void surf_put_image_part(std::uint16_t x, std::uint16_t y, FarPtr img, std::uint16_t sx, std::uint16_t sy,
                             std::uint16_t w, std::uint16_t h);                            // 2B72:0082
    void surf_fill_rect(std::uint16_t x, std::uint16_t y, std::uint16_t w, std::uint16_t h, std::uint8_t c); // 2B72:00D2
    void surf_clear(std::uint8_t c);                                                       // 2B72:010A
    void vga_wait_vretrace();                                                              // 2B72:0130
    void surf_hline(std::uint16_t x, std::uint16_t y, std::uint16_t len, std::uint8_t c);  // 2B72:0140
    void surf_vline(std::uint16_t x, std::uint16_t y, std::uint16_t len, std::uint8_t c);  // 2B72:0170
    void surf_get(FarPtr desc);                                                            // 2B72:019A
    void surf_blit_to_screen(std::uint16_t sx, std::uint16_t sy, std::uint16_t w, std::uint16_t h, std::uint16_t dx,
                             std::uint16_t dy);                                            // 2B72:01BA
    void surf_set(FarPtr desc);                                                            // 2B72:0224
    void surf_frame_rect(std::uint16_t x, std::uint16_t y, std::uint16_t w, std::uint16_t h, std::uint8_t c); // 2B72:026A

    // ---- hardware waits: the platform (core::Machine) lets virtual time pass; the
    // differential tests install the same stubs on both sides ----
    std::array<std::uint8_t, 768> dac{}; // VGA DAC (6-bit RGB), written through ports 3C8h/3C9h
    core::VirtualPit* pit = nullptr;   // timer core 29C8 (set by the runner; tests: none)
    std::function<bool()> hw_vga_present;          // 2B72:02AC vga_detect
    std::function<std::uint16_t()> hw_set_mode13;  // 2B72:020E (returns the old mode)
    std::function<std::uint16_t()> hw_card_detect; // 2975:0343 (> FFh = no card; unset: none)
    std::function<void()> hw_vretrace; // 2B72:0130 (port: next frame boundary)
    std::function<void()> hw_watchdog; // 29C8:1965 inside busy-wait loops (port: virtual CPU time)
    void timer_watchdog() { if (hw_watchdog) hw_watchdog(); } // 29C8:1965
    std::function<void()> hw_spin;     // busy loops without a call (port: virtual CPU time)
    void cpu_spin() { if (hw_spin) hw_spin(); else throw std::logic_error("busy wait without time source"); }

    // ---- 16E3: drawing the room ----
    void sprite_draw_entry(FarPtr e);                                     // 16E3:0005 (near)
    void room_redraw();                                                   // 16E3:01E1
    FarPtr room_find_layer_sprite(std::uint16_t id);                      // 16E3:047E
    FarPtr room_find_object(std::uint16_t id);                            // 16E3:04EF

    // ---- 27C7: scaling ----
    std::uint16_t sprite_scale(FarPtr src, FarPtr dst, std::uint16_t max, std::int16_t sx, std::int16_t sy); // 27C7:0470
    void scale_block(FarPtr src, FarPtr dst, std::uint16_t sw, std::uint16_t sh, std::uint16_t spitch,
                     std::int16_t dw, std::int16_t dh, std::uint16_t dpitch); // 27C7:0430

    // ---- 2EA0: sprites ----
    FarPtr sprite_target_state() const;                                   // 2EA0:0E1E
    void sprite_set_target(std::int16_t cx, std::int16_t cy, std::int16_t cw, std::int16_t ch, std::uint16_t pitch,
                           std::uint16_t u, FarPtr dst);                  // 2EA0:0E24
    std::int16_t sprite_draw_clip(std::int16_t x, std::int16_t y, FarPtr spr);    // 2EA0:0E5F
    std::int16_t sprite_draw_clip_tr(std::int16_t x, std::int16_t y, FarPtr spr); // 2EA0:0EC3
    void sprite_draw(std::int16_t x, std::int16_t y, FarPtr spr);                 // 2EA0:0F16
    void text_draw_char(std::int16_t x, std::int16_t y, std::uint8_t c);         // 2EA0:0F74
    void text_draw(std::int16_t x, std::int16_t y, FarPtr s);                    // 2EA0:0F8F
    std::int16_t text_width(FarPtr s);                                           // 2EA0:100D
    std::int16_t char_width(std::uint8_t c);                                     // 2EA0:1062
    FarPtr font_state() const;                                                   // 2EA0:108C
    void sprite_recolor(FarPtr spr, std::uint8_t delta);                         // 2EA0:1175

    // ---- 13F7: sprite animation, ANIS interpreter ----
    void sprite_mark_dirty(FarPtr spr);                                   // 13F7:0001
    void sprites_update(std::int16_t dt);                                 // 13F7:02D0
    void sprite_set_frame(FarPtr spr, std::int16_t frame);                // 13F7:03A0
    void sprite_play_seq(FarPtr spr, std::uint16_t seq);                  // 13F7:1CF9
    std::uint16_t sprite_play_seq_any(FarPtr spr, std::uint16_t seq);     // 13F7:1DAE
    std::uint16_t ani_find_for_sprite(FarPtr spr);                        // 1F48:009F
    void ani_sprite_reset(FarPtr spr);                                    // 1F48:01A1
    void ani_room_bind(FarPtr save);                                      // 1F48:0260
    void sprite_sync_zone(FarPtr spr);                                    // 1F48:06B9
    std::uint16_t layer_is_open(std::uint16_t id);                        // 1F48:074B
    FarPtr layer_group_show(std::uint16_t id);                            // 1F48:0784
    FarPtr layer_group_hide(std::uint16_t id);                            // 1F48:08AA
    FarPtr layer_set_frame(std::uint16_t id, std::int16_t frame);         // 1F48:096E
    void player_load(std::uint16_t slot, std::int16_t force);             // 1B73:0003
    void player_free(std::uint16_t slot);                                 // 1B73:007F
    void room_unload();                                                   // 12D5:0D62
    FarPtr unload_stale_rec{};       // uninitialised local of 12D5:0D62 (type 7 → 7), see m12d5.cpp
    std::uint16_t ani_save_state(FarPtr buf);                             // 1F48:0611
    void room_enter();                                                    // 19B6:0004
    void verb_state_reset();                                              // 19B6:0042 (near)
    void room_show();                                                     // 19B6:00BB
    void frame_present();                                                 // 19B6:0202
    void room_leave();                                                    // 19B6:018E
    void game_frame();                                                    // 19B6:01E9
    void room_setup(std::uint16_t room, std::int16_t arg);                // 19B6:0212
    void status_line_build();                                             // 19B6:13FA (near)
    std::int16_t world_update(std::int16_t dt);                           // 19B6:1588
    std::int16_t verb_cancel_running(std::uint16_t arg);                  // 19B6:064B (near)
    std::int16_t walk_to_object(std::uint16_t id, FarPtr zone);           // 19B6:068A (near)
    std::int16_t verb_check_second();                                     // 19B6:0768 (near)
    void verb_start_walk();                                               // 19B6:07EF (near)
    void verb_apply_result(std::uint16_t r);                              // 19B6:085E (near)
    void verb_on_arrival();                                               // 19B6:08A7 (near)
    void verb_poll(std::int16_t dlg);                                     // 19B6:098D (near)
    void object_hover(std::uint16_t id, FarPtr zone);                     // 19B6:0A2F (near)
    void object_select(std::uint16_t id, FarPtr zone);                    // 19B6:0C7A (near)
    std::uint16_t room_exit_index(std::uint16_t id);                      // 19B6:0DB0 (near)
    FarPtr zone_find_by_id(std::uint16_t id);                             // 19B6:0DE4 (near)
    FarPtr zone_next_nonexit(FarPtr p);                                   // 19B6:0E40 (near)
    void cursor_next_zone();                                              // 19B6:0E8E (near)
    std::int16_t input_process();                                         // 19B6:0FB3

    std::uint16_t room_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t b); // 19B6:186C
    std::uint16_t room_ani_event(FarPtr spr, std::uint16_t value);        // 19B6:1A75
    std::uint16_t dlg_say_next(FarPtr counter, const std::vector<std::uint16_t>& trees); // 19B6:15DB
    std::uint16_t verb_set_target(std::int16_t obj, std::int16_t dir, std::int16_t tree); // 19B6:16C4
    std::uint16_t dlg_say_next_obj(std::int16_t obj, std::int16_t dir, FarPtr counter,
                                   const std::vector<std::uint16_t>& trees); // 19B6:164D
    void room_main_loop(); // common end of the room handlers (e.g. 20BC:02C3…02F6)

    // ---- 2117: room 5 (docs/modules/rooms/room05.md) ----
    std::uint16_t room05_act(std::uint16_t addr);                         // 2117:0001…028B
    void room05_main();                                                   // 2117:02A6
    void room05_ani_event(std::uint16_t value);                           // 2117:048F
    void room05_dialog_event(std::uint16_t type, std::uint16_t a);        // 2117:050A

    // ---- 1284: scrolling text (docs/modules/textroll.md) ----
    std::uint16_t roll_seek(std::int16_t pos);                            // 1284:0001
    void roll_draw();                                                     // 1284:0079
    std::int16_t roll_build();                                            // 1284:015E
    void roll_free();                                                     // 1284:029A

    // ---- 207A: room 1 (docs/modules/rooms/room01.md) ----
    std::uint16_t room01_cb(std::uint16_t arg);                           // 207A:0008
    void room01_main();                                                   // 207A:0020
    void room01_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot); // 207A:01AA

    // ---- 209A / 20A7: rooms 2 and 3 (docs/modules/rooms/room02.md) ----
    void room02_main();                                                   // 209A:0001
    void room02_ani_event(std::uint16_t value);                           // 209A:0097
    void room03_main();                                                   // 20A7:000A
    void room03_ani_event(std::uint16_t value);                           // 20A7:0106

    // ---- 2187 / 23FA / 272B: rooms 6, 13, 39 (docs/modules/rooms/room06.md) ----
    void room06_main();                                                   // 2187:0005
    void room06_ani_event(std::uint16_t value);                           // 2187:017A
    void room13_main();                                                   // 23FA:0008
    void room13_ani_event(std::uint16_t value);                           // 23FA:008F
    void room39_main();                                                   // 272B:0009
    void room39_ani_event(std::uint16_t value);                           // 272B:0118

    // ---- 2746: maze, cells 40–90 (docs/modules/rooms/maze.md) ----
    std::uint8_t maze_t(std::uint16_t room);
    void maze_set_t(std::uint16_t room, std::uint8_t v);
    std::uint8_t maze_exit(std::uint16_t room, std::uint16_t dir);
    std::uint16_t maze_act_look();                                        // 2746:0006
    std::uint16_t maze_hint();                                            // 2746:0016
    std::uint16_t maze_enter_prison();                                    // 2746:006E
    std::uint16_t maze_relax_exit(std::uint16_t room, std::uint16_t dir, std::uint16_t dist); // 2746:00A4
    void maze_flood(std::uint16_t room);                                  // 2746:00F6
    void maze_compute_dirs();                                             // 2746:0188
    void maze_init();                                                     // 2746:01FE
    void maze_room_main();                                                // 2746:0226
    void room79_dialog_event(std::uint16_t type, std::uint16_t a);        // 2746:02DE

    // ---- 1C5E: options menu (docs/modules/options.md) ----
    FarPtr options_item(std::uint16_t i) const;                           // DS:1506[i]
    FarPtr options_item_text(FarPtr item) const;
    std::uint16_t options_hover_id() const;                               // *DS:19B8 + 10h
    void options_draw_frame();                                            // 1C5E:0009
    std::uint16_t options_confirm(FarPtr texts);                          // 1C5E:00BD
    std::uint16_t options_menu();                                         // 1C5E:0436

    // ---- 1EE6: savegame and options file (docs/formats/savegame.md) ----
    FarPtr savegame_buffer() const;                                       // far segment 3374:0000
    std::uint32_t cfg_checksum(FarPtr cfg);                               // 1EE6:000E (near)
    void savegame_load_all();                                             // 1EE6:0079
    void savegame_write();                                                // 1EE6:023F (near)
    void cfg_write();                                                     // 1EE6:0371
    void savegame_save();                                                 // 1EE6:0444
    void savegame_goto_loaded();                                          // 1EE6:050F
    void savegame_restore();                                              // 1EE6:0523 (room 91)
    void mouse_speed_apply();                                             // 1EE6:05D3

    // ---- 2776 / 27A9: maze cells 41 and 46 (docs/modules/rooms/room41.md) ----
    std::uint16_t room41_act(std::uint16_t addr);                         // 2776:0002, 0012
    void room41_main();                                                   // 2776:0022
    void room41_dialog_event(std::uint16_t type, std::uint16_t a);        // 2776:01C0
    std::uint16_t room46_act(std::uint16_t addr);                         // 27A9:0005, 004A
    void room46_main();                                                   // 27A9:008F
    void room46_dialog_event(std::uint16_t type, std::uint16_t a);        // 27A9:0192

    // ---- 21B0: room 7 (docs/modules/rooms/room07.md) ----
    std::uint16_t room07_act(std::uint16_t addr);                         // 21B0:000F…0208
    void room07_main();                                                   // 21B0:0223
    void room07_ani_event(std::uint16_t value);                           // 21B0:0662
    void room07_dialog_event(std::uint16_t type, std::uint16_t a);        // 21B0:06B4

    // ---- 2258: room 8 (docs/modules/rooms/room08.md) ----
    void room08_main();                                                   // 2258:0005
    void room08_ani_event(std::uint16_t value);                           // 2258:0252
    void room08_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot); // 2258:035E

    // ---- 22C1: room 9 (docs/modules/rooms/room09.md) ----
    std::uint16_t room09_act(std::uint16_t addr);                         // 22C1:0007…0152
    void room09_main();                                                   // 22C1:0162
    void room09_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot); // 22C1:060B

    // ---- 2340: room 10 (docs/modules/rooms/room10.md) ----
    std::uint16_t room10_act(std::uint16_t addr);                         // 2340:0008
    void room10_main();                                                   // 2340:0018
    void room10_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot); // 2340:012A

    // ---- 2379: room 11 (docs/modules/rooms/room11.md) ----
    std::uint16_t room11_act(std::uint16_t addr);                         // 2379:0005
    void room11_main();                                                   // 2379:0015
    void room11_ani_event(std::uint16_t value);                           // 2379:0175
    void room11_dialog_event(std::uint16_t type, std::uint16_t a);        // 2379:01CE

    // ---- 23CD: room 12 (docs/modules/rooms/room12.md) ----
    void room12_main();                                                   // 23CD:0009
    void room12_ani_event(std::uint16_t value);                           // 23CD:00FF
    void room12_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot); // 23CD:0172

    // ---- 256B: room 22 (docs/modules/rooms/room22.md) ----
    std::uint16_t room22_act(std::uint16_t addr);                         // 256B:000A…0289
    void room22_main();                                                   // 256B:02A5
    void room22_dialog_event(std::uint16_t type, std::uint16_t a);        // 256B:0379

    // ---- 2624: room 25 (docs/modules/rooms/room25.md) ----
    std::uint16_t room25_act(std::uint16_t addr);                         // 2624:0007…013C
    void room25_main();                                                   // 2624:0157
    void room25_ani_event(std::uint16_t value);                           // 2624:0281
    void room25_dialog_event(std::uint16_t type, std::uint16_t a);        // 2624:032D

    // ---- 267B: room 26 (docs/modules/rooms/room26.md) ----
    std::uint16_t room26_act(std::uint16_t addr);                         // 267B:0003…006A
    void room26_main();                                                   // 267B:0085
    void room26_roll_cb(std::uint16_t phase);                             // 267B:015B
    void room26_dialog_event(std::uint16_t type, std::uint16_t a);        // 267B:01FE

    // ---- 26A0: room 27 (docs/modules/rooms/room27.md) ----
    std::uint16_t room27_act(std::uint16_t addr);                         // 26A0:000C…00C9
    void room27_main();                                                   // 26A0:00E9
    void room27_ani_event(std::uint16_t value);                           // 26A0:025C
    void room27_dialog_event(std::uint16_t type, std::uint16_t a);        // 26A0:0271

    // ---- 26D7: room 28 (docs/modules/rooms/room28.md) ----
    std::uint16_t room28_act(std::uint16_t addr);                         // 26D7:0009…0082
    void room28_main();                                                   // 26D7:00AA
    void room28_dialog_event(std::uint16_t type, std::uint16_t a);        // 26D7:0130

    // ---- 26EB: room 29 (docs/modules/rooms/room29.md) ----
    std::uint16_t room29_act(std::uint16_t addr);                         // 26EB:000D/0028/003D
    void room29_main();                                                   // 26EB:0058
    void room29_ani_event(std::uint16_t value);                           // 26EB:010B
    void room29_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot); // 26EB:014B

    // ---- 2407: room 14 (docs/modules/rooms/room14.md) ----
    std::uint16_t room14_cb(std::uint16_t arg);                           // 2407:0067
    std::uint16_t room14_act(std::uint16_t addr);                         // 2407:000F…00D7
    void room14_main();                                                   // 2407:00E5
    void room14_ani_event(std::uint16_t value);                           // 2407:0205
    void room14_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot); // 2407:02C0

    // ---- 245B: room 15 (docs/modules/rooms/room15.md) ----
    std::uint16_t room15_act(std::uint16_t addr);                         // 245B:000D…00D1
    void room15_main();                                                   // 245B:00F1
    void room15_dialog_event(std::uint16_t type, std::uint16_t a);        // 245B:019E

    // ---- 24DE: room 17 (docs/modules/rooms/room17.md) ----
    std::uint16_t room17_act(std::uint16_t addr);                         // 24DE:0000/001B/0027
    void room17_main();                                                   // 24DE:0059
    void room17_dialog_event(std::uint16_t type, std::uint16_t a);        // 24DE:0133

    // ---- 2485: room 16 (docs/modules/rooms/room16.md) ----
    std::uint16_t room16_act(std::uint16_t addr);                         // 2485:000B…00BF
    void room16_main();                                                   // 2485:00D0
    void room16_ani_event(std::uint16_t value);                           // 2485:0255
    void room16_dialog_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot); // 2485:02C8

    // ---- 2523: room 20 (docs/modules/rooms/room20.md) ----
    std::uint16_t room20_cb(std::uint16_t arg);                           // 2523:0009
    std::uint16_t room20_act(std::uint16_t addr);                         // 2523:0053/00AF
    void room20_main();                                                   // 2523:00C0
    void room20_dialog_event(std::uint16_t type, std::uint16_t a);        // 2523:01DA

    // ---- 254F: room 21 (docs/modules/rooms/room21.md) ----
    std::uint16_t room21_act(std::uint16_t addr);                         // 254F:0005/0059
    void room21_main();                                                   // 254F:00BD
    void room21_dialog_event(std::uint16_t type, std::uint16_t a);        // 254F:0146

    // ---- 25A5: room 23 (docs/modules/rooms/room23.md) ----
    std::uint16_t room23_act(std::uint16_t addr);                         // 25A5:0006/0055
    void room23_main();                                                   // 25A5:0093
    void room23_dialog_event(std::uint16_t type, std::uint16_t a);        // 25A5:0254

    // ---- 25EB: room 24 (docs/modules/rooms/room24.md) ----
    std::uint16_t room24_act(std::uint16_t addr);                         // 25EB:000F/0064/008A
    void room24_main();                                                   // 25EB:00B8
    void room24_ani_event(std::uint16_t value);                           // 25EB:0226
    void room24_dialog_event(std::uint16_t type, std::uint16_t a);        // 25EB:0243

    // ---- 20BC: room 4 (docs/modules/rooms/room04.md) ----
    std::uint16_t room04_act_000E();                                      // 20BC:000E
    std::uint16_t room04_act_simple(std::uint16_t addr);                  // 20BC:009B/00AB/0144/0162
    std::uint16_t room04_act_00C9();                                      // 20BC:00C9
    std::uint16_t room04_act_0120();                                      // 20BC:0120
    std::uint16_t room04_act_0173();                                      // 20BC:0173
    void room04_main();                                                   // 20BC:0196
    void room04_ani_event(std::uint16_t value);                           // 20BC:02F7
    void room04_dialog_event(std::uint16_t type, std::uint16_t a);        // 20BC:030C

    // ---- 24F9: corridors, rooms 18, 19, 30…35 (docs/modules/rooms/corridor.md) ----
    std::uint16_t room18_act(std::uint16_t addr);                         // 24F9:0003…00D0
    void rooms18_main();                                                  // 24F9:00EB
    std::uint16_t rooms18_door_cb(std::uint16_t arg);                     // 24F9:01B4
    void rooms18_ani_event(FarPtr spr, std::uint16_t value);              // 24F9:01E8

    // ---- 2715: lift, room 36 (docs/modules/rooms/lift.md) ----
    std::uint16_t room36_act_0007();                                      // 2715:0007
    void action_mark_skippable();                                         // 19B6:1820
    void room36_main();                                                   // 2715:0095

    // ---- 1FE3: global default action handlers (docs/modules/actions.md) ----
    std::int16_t glob_obj() const;
    bool glob_zone_text(int off);
    std::uint16_t exit_pass_cb(std::uint16_t arg);                        // 1FE3:000E
    std::uint16_t glob_act_0112();                                        // 1FE3:0112
    std::uint16_t glob_act_simple(std::uint16_t addr);                    // 1FE3:013E…083A (fixed)
    std::uint16_t glob_act_0257();                                        // 1FE3:0257
    std::uint16_t glob_act_02B1();                                        // 1FE3:02B1
    std::uint16_t glob_act_text(std::uint16_t addr);                      // 1FE3:0334/037D/03BB/05F6/063F
    std::uint16_t glob_act_0404();                                        // 1FE3:0404
    std::uint16_t glob_act_04AE();                                        // 1FE3:04AE
    std::uint16_t glob_act_0518();                                        // 1FE3:0518
    std::uint16_t glob_act_068F();                                        // 1FE3:068F
    std::uint16_t glob_act_0733();                                        // 1FE3:0733
    std::uint16_t glob_act_07D2();                                        // 1FE3:07D2
    std::uint16_t exit_walk_cancel(std::uint16_t arg);                    // 1FE3:0848
    void exit_walk_start(std::uint16_t obj);                              // 1FE3:088A
    void seq_pending_reset();                                             // 19B6:13D6
    void panel_lock();                                                    // 19B6:17D4
    void panel_unlock();                                                  // 19B6:17E2
    void cursor_disable();                                                // 19B6:1826
    std::uint16_t action_escape(std::uint16_t arg);                       // 19B6:0465
    // 1E17 text helpers (dx:ax results as uint32: high = dx)
    std::uint32_t text_expand(FarPtr table, FarPtr src, FarPtr dst, std::uint16_t max); // 1E17:002D
    std::uint32_t text_copy_to_cr(FarPtr src, FarPtr dst, std::uint16_t max); // 1E17:00B5
    std::uint32_t text_copy_line(FarPtr src, FarPtr dst, std::uint16_t max);  // 1E17:0100
    std::uint32_t text_copy_word(FarPtr src, FarPtr dst, std::uint16_t max);  // 1E17:014F
    std::uint32_t text_measure(FarPtr s, std::uint16_t n, std::int16_t spacing); // 1E17:01A0
    void text_flatten(FarPtr s);                                          // 1E17:01FB
    // 1D22 bubbles and menu
    void rect_clamp_into(std::int16_t x0, std::int16_t y0, std::int16_t x1, std::int16_t y1, FarPtr r); // 1D22:0008
    std::int16_t bubble_layout(FarPtr text, std::int16_t x, std::int16_t y, FarPtr colours, std::uint16_t mode,
                               FarPtr r);                                 // 1D22:0082
    std::int16_t bubble_draw(FarPtr r);                                   // 1D22:01AF
    void menu_clear(FarPtr m);                                            // 1D22:0303
    void menu_draw(FarPtr m);                                             // 1D22:0345
    std::uint16_t menu_add_option(FarPtr m, FarPtr text);                 // 1D22:048B
    std::uint16_t text_wrap_len(FarPtr text, std::int16_t width);         // 1D22:0558
    // 180C dialogs
    void dlg_slot_invalidate(std::uint16_t s);                            // 180C:0006
    std::uint16_t dlg_tree_speakers(std::uint16_t slot, FarPtr tree);     // 180C:008C
    std::int16_t dlg_text_ctrl(std::uint16_t slot, FarPtr text);          // 180C:01B6
    std::uint16_t dlg_bubble_pos(std::uint16_t slot, std::uint16_t speaker); // 180C:02A4
    void dlg_bubble_follow(std::uint16_t slot);                           // 180C:048F
    void dlg_slot_clear(std::uint16_t slot);                              // 180C:0549
    std::uint16_t dlg_start_tree(std::int16_t tree, std::uint16_t slot);  // 180C:0579
    void dlg_set_mode(std::uint16_t m);                                   // 180C:05F8
    void dlg_mode_default();                                              // 180C:0616
    void dlg_slot_stop(std::uint16_t slot);                               // 180C:0628
    std::int16_t dlg_count_chars(FarPtr text);                            // 180C:0666
    std::int16_t dlg_next_bubble(std::uint16_t slot);                     // 180C:069D
    void dlg_prepare_text(std::uint16_t slot, std::uint16_t speaker, std::uint16_t flags, FarPtr text); // 180C:086D
    std::uint16_t dlg_step(std::uint16_t slot, std::uint16_t force);      // 180C:0932
    void dlg_choose();                                                    // 180C:0E47
    void dlg_init(std::uint16_t flag);                                    // 180C:0EAB
    std::int16_t dlg_input();                                             // 180C:0F22
    std::int16_t dialog_update(std::int16_t dt);                          // 180C:1109
    void dlg_slot_draw(std::uint16_t slot);                               // 180C:1482
    void dlg_menu_draw();                                                 // 180C:154C
    std::int16_t dialog_draw();                                           // 180C:15F2
    std::uint16_t dlg_say(std::int16_t tree);                             // 180C:164C
    std::uint16_t dlg_say_queued(std::int16_t tree);                      // 180C:169E
    std::uint16_t dlg_show_text(FarPtr text, std::uint16_t mode, std::uint16_t a0, std::uint16_t a1, std::uint16_t a2,
                                std::uint16_t a3);                        // 180C:172D
    std::uint16_t dlg_player_text(FarPtr text);                           // 180C:17D9
    std::uint16_t dlg_say_slot1(std::int16_t tree, std::uint16_t flags);  // 180C:185C
    std::uint16_t dlg_say_slot1_random(std::uint16_t lo, std::uint16_t hi, std::uint16_t flags); // 180C:18B5
    std::uint16_t dlg_slot_end(std::uint16_t slot);                       // 180C:191F
    void dlg_slot_pause(std::uint16_t slot);                              // 180C:193F
    void dlg_slot_resume(std::uint16_t slot);                             // 180C:1950
    void speaker_set_object(std::uint16_t n, std::uint16_t kind, FarPtr obj); // 180C:1972
    void speaker_set_object2(std::uint16_t n, std::uint16_t kind, FarPtr obj); // 180C:19B4
    void speaker_set(std::uint16_t n, std::uint16_t flags, std::uint16_t x, std::uint16_t y); // 180C:19F8
    void speaker_set_kind(std::uint16_t n, std::uint16_t kind);           // 180C:1A24
    std::uint16_t dlg_active_speakers();                                  // 180C:1A39
    void dlg_set_event_callback(FarPtr fn);                               // 180C:1A5B
    void dlg_enable(std::uint16_t on);                                    // 180C:1A6D
    void dlg_set_1ec2(std::uint16_t v);                                   // 180C:1A86
    std::uint16_t cursor_set_select(std::uint16_t n);                     // 1104:0640
    void actor_sync_step(FarPtr spr);                                     // 15DC:0AE9
    std::int16_t walk_start(FarPtr actor, std::uint16_t id, std::int16_t dir); // 15DC:05C8
    void walk_update(std::int16_t dt);                                    // 15DC:0838
    void walk_stop(FarPtr actor, std::int16_t dir);                       // 15DC:0B56
    std::int16_t walk_to(FarPtr actor, std::uint16_t id, std::int16_t dir); // 15DC:0B92
    void actor_relink(FarPtr actor);                                      // 15DC:0D6A
    void actor_detach(FarPtr actor);                                      // 15DC:0D95
    std::uint16_t actor_place_on_graph(FarPtr actor, std::int16_t graph, std::uint16_t id, std::int16_t dir); // 15DC:0DB4
    void actor_remove_from_graph(FarPtr actor);                           // 15DC:0E45
    void nod_block(FarPtr actor, std::uint16_t id);                       // 15DC:0EFD
    void nod_unblock(FarPtr actor, std::uint16_t id);                     // 15DC:0F57
    void actor_halt(FarPtr actor);                                        // 15DC:0FB0
    std::uint16_t walk_to_node(std::int16_t mode);                        // 15DC:0FF2
    void player_ani_reset();                                              // 15DC:105F
    std::int16_t walk_advance(FarPtr actor, std::int16_t dt);             // 12AF:0035
    void sfx_play_id(std::uint16_t id);                                   // 19B6:184D
    std::uint16_t rnd_range(std::uint16_t lo, std::uint16_t hi);          // 303D:0024
    std::uint32_t rnd_seed(std::uint32_t s);                              // 303D:0006

    // ---- 1104: sound wrappers around the driver stubs 2975 ----
    void snd_play_music(FarPtr song, std::int16_t mode);                  // 1104:069C
    void snd_fade_music(std::int16_t speed);                              // 1104:0798
    void snd_stop_music();                                                // 1104:07E9
    void snd_play_sfx(FarPtr sfx, std::uint16_t a2, std::uint16_t arg);   // 1104:080B (a2 unused)
    void snd_stop_sfx();                                                  // 1104:0837
    // Driver stub 2975:<off>: "jmp far" into a linked module (PSMDRV.DAT), otherwise
    // 2975:0110 "xor ax,ax; cdq; retf" (DX:AX 0).
    std::uint32_t snd_stub(std::uint16_t off, const std::vector<std::uint16_t>& args);

    // ---- 2975: PSM driver linkage (docs/modules/sound.md) ----
    // Registers of the register-based driver interfaces (service chain, callbacks).
    struct DrvRegs {
        std::uint16_t ax = 0, bx = 0, cx = 0, dx = 0, si = 0, di = 0, es = 0;
    };
    bool psm_link_module(FarPtr module, std::uint16_t stubs, std::uint16_t& ds_after); // 2975:0060
    void psm_unlink_stubs(std::uint16_t stubs);                           // 2975:00F6
    std::uint16_t psm_mus_init(FarPtr module, std::uint16_t port);        // 2975:0283
    void psm_mus_shutdown();                                              // 2975:02D4
    void psm_service(DrvRegs& r);                                         // 2975:0006
    // Far call into a driver (callback, chain handler, timer routine): the module is identified
    // by its header at seg:0000 (modules are aligned to a paragraph when linked).
    void drv_far_call(FarPtr fn, DrvRegs& r);
    // ---- PSMDRV module 5 "MUS 1.00" (src/engine/psm_mus.cpp), c = module segment ----
    std::uint32_t mus_entry(std::uint16_t c, std::uint16_t off, const std::vector<std::uint16_t>& args);
    void mus_timer(std::uint16_t c);                                      // MUS 0A71
    void mus_service(std::uint16_t c, DrvRegs& r);                        // MUS 0F21
    // Hardware: OPL write (index port, register, value); the wait loops have no counterpart.
    std::function<void(std::uint16_t port, std::uint8_t reg, std::uint8_t val)> hw_opl_write;
    // ---- 29C8: driver API of the timer core, as used by the PSM drivers ----
    std::uint16_t timer_is_installed();                                   // 29C8:1958
    std::uint16_t timer_calibrate();                                      // 29C8:184F
    void tdrv_set_stack(FarPtr stack);                                    // 29C8:11BE
    void tdrv_set_periodic_stack(FarPtr cb, std::uint16_t ticks);         // 29C8:10EE
    // Differential tests: driver API calls are logged instead of executed (kind 2 = 11BE,
    // 3 = 10EE).
    std::function<void(std::uint16_t kind, FarPtr p, std::uint16_t ax)> hw_tdrv_log;
    // ---- PSMDRV module 3 "DMA 1.02" (SB16 stereo, src/engine/psm_dma.cpp) ----
    std::uint16_t psm_dma_init(FarPtr module, std::uint16_t port, std::uint16_t a7, std::uint16_t dma,
                               std::uint16_t voices);                     // 2975:0469
    void psm_dma_shutdown();                                              // 2975:050B
    std::uint32_t dma_entry(std::uint16_t c, std::uint16_t off, const std::vector<std::uint16_t>& args);
    void dma_service(std::uint16_t c, DrvRegs& r);                        // DMA3 1D2C
    void dma_irq(std::uint16_t c);                                        // DMA3 0A49
    void dma_music_callback(std::uint16_t c, DrvRegs& r);                 // DMA3 27C8
    void dma_isr(std::uint16_t c, std::uint16_t off);                     // DMA3 0D14…0D4F
    // Emulated hardware of the drivers (core/pchw.h); IRQs go through irq_dispatch to the
    // handler in the interrupt vector table.
    core::PcHw* pchw = nullptr;
    void attach_pchw(core::PcHw* hw);
    std::uint8_t io_in(std::uint16_t port);
    void io_out(std::uint16_t port, std::uint8_t v);
    void io_if(bool on);   // sti / cli
    bool io_if_state() const;
    void irq_dispatch(std::uint8_t vector);
    // BIOS tick 0040:006C as read by a driver wait loop (port: virtual time passes; tests: the
    // test bench rule – every 16th read is one tick later).
    std::uint16_t bios_tick_read();
    unsigned bios_tick_reads_ = 0;
    // Differential tests: I/O and interrupts (kind 4 = OUT port, value; 5 = IN port, value;
    // 6 = interrupt vector).
    std::function<void(std::uint16_t kind, std::uint16_t a, std::uint16_t b, std::uint16_t c)> hw_devlog;

    // ---- 173C / 1751: panel (verbs, inventory, status line) ----
    void panels_load();                                                   // 173C:0007
    void panels_palette(std::uint16_t dim);                               // 173C:012D
    void panel_init();                                                    // 1751:000D
    void panel_draw();                                                    // 1751:0067
    void panel_draw_dimmed();                                             // 1751:04A2
    void panel_mode_set(std::uint16_t m);                                 // 1751:057D
    void panel_reset(std::uint16_t m);                                    // 1751:05D6
    void panel_hide(std::uint16_t m);                                     // 1751:0635
    void panel_show(std::uint16_t m);                                     // 1751:0655
    std::uint16_t panel_hit();                                            // 1751:0673
    std::uint16_t inv_hit();                                              // 1751:089B
    std::uint16_t inv_add(std::uint16_t item);                            // 1751:090E
    std::uint16_t inv_remove(std::uint16_t item);                         // 1751:099D
    void inv_replace(std::uint16_t old, std::uint16_t neu);               // 1751:0A43
    std::uint16_t inv_scroll(std::uint16_t item);                         // 1751:0A58
    std::uint16_t inv_has(std::uint16_t item);                            // 1751:0ACD
    FarPtr panel_text(FarPtr s, std::uint16_t align);                     // 1751:0B06

    // ---- 1E5C: PSMP2L.DAT ----
    void p2l_open(std::int16_t music, std::int16_t samples);              // 1E5C:0009
    void p2l_close();                                                     // 1E5C:0119
    void p2l_free(FarPtr p);                                              // 1E5C:0176
    FarPtr p2l_get_b(std::int32_t idx, FarPtr buf, std::int32_t max);     // 1E5C:0191
    FarPtr p2l_get_a(std::int32_t idx, FarPtr buf, std::int32_t max);     // 1E5C:0210
    FarPtr p2l_get_song(std::int32_t idx, FarPtr buf, std::int32_t max);  // 1E5C:028F
    FarPtr p2l_get_c2(std::int32_t idx, FarPtr buf, std::int32_t max);    // 1E5C:049A
    FarPtr p2l_load_entry(FarPtr entry, FarPtr buf);                      // 1E5C:056C
    FarPtr p2l_read_at(std::uint32_t pos, std::uint32_t size, FarPtr buf, std::uint32_t alloc); // 1E5C:05E2

    void file_load(FarPtr fileinfo);                                      // 1104:0AE4
    void fileinfo_alloc(FarPtr p, std::uint32_t size);                    // 1104:0C81
    void fileinfo_free(FarPtr p);                                         // 1104:0CAB
    std::int16_t file_exists(FarPtr name);                                // 1104:1045
    void res_load_named(FarPtr fi, FarPtr prefix, FarPtr name);           // 206F:0004
    FarPtr res_load(FarPtr fi, FarPtr name);                              // 206F:0092
    FarPtr res_load_tmp(FarPtr fi, FarPtr name);                          // 206F:006C
    // orig: XP01 1104:084E fatal_exit – shuts everything down and prints the message; the port
    // throws FatalExit (message = format string from memory, see m1104.cpp).
    [[noreturn]] void fatal_exit(std::uint16_t fmt_off, FarPtr arg = {});
    [[noreturn]] void fatal_exit_far(FarPtr fmt, FarPtr arg = {});

    // ---- 2FF3 / 3017: DOS file wrappers (assembler) ----
    std::int16_t dos_open(FarPtr name, std::uint8_t mode);                // 2FF3:0005
    std::int16_t dos_create(FarPtr name, std::uint8_t attr);              // 2FF3:003A
    std::int16_t dos_close(std::uint16_t handle);                         // 2FF3:0071
    std::int16_t dos_read(std::uint16_t handle, FarPtr buf, std::uint16_t n);   // 2FF3:009F
    std::int16_t dos_write_line(std::uint16_t handle, FarPtr s);          // 2FF3:0150
    std::int16_t dos_write(std::uint16_t handle, FarPtr buf, std::uint16_t n);  // 2FF3:00BE
    void dos_close_all();                                                 // 2FF3:00E1
    std::int32_t dos_seek(std::uint16_t handle, std::int32_t pos);        // 2FF3:01AA
    std::int32_t dos_file_size(FarPtr name);                              // 3017:0015

    // ---- 307D: memory manager (core::Heap, 1:1 port, docs/modules/heap.md) ----
    FarPtr mem_alloc(std::uint16_t size) { return heap.alloc(size); }                 // 307D:0750
    FarPtr mem_alloc_fill(std::uint16_t size) { return heap.alloc_fill(size); }       // 307D:0790
    FarPtr mem_alloc_huge_fill(std::uint32_t size) { return heap.alloc_huge_fill(size); } // 307D:07D0
    int mem_free(FarPtr p) { return heap.free(p); }                                   // 307D:0720
    int mem_free2(FarPtr p) { return heap.free2(p); }                                 // 307D:0840
    std::uint32_t mem_max_free() { return heap.max_free(); }                          // 307D:0870

    // ---- differential tests: call a ported function by name with word arguments ----
    using ProbeFn = std::function<std::uint32_t(const std::vector<std::uint16_t>&)>;
    const std::map<std::string, ProbeFn>& probe_functions();

private:
    class Scaler;
    class Input;
    class Anim;
    std::uint16_t text_len_codes(FarPtr s);                               // 1E17:000A (near)
    std::uint32_t text_copy_until(FarPtr src, FarPtr dst, std::uint16_t max, bool stop_lf, bool stop_space);
    FarPtr dlg_slot(std::uint16_t s) const;
    void dlg_event(std::uint16_t type, std::uint16_t a, std::uint16_t slot); // lcall [DS:1EAC]
    void dlg_dirty_panel();                                               // 180C:003A
    void dlg_dirty_choices();                                             // 180C:004D
    std::uint16_t dlg_slot1_begin(std::uint16_t flags);
    std::int16_t dlg_pos_x = 0, dlg_pos_y = 0, dlg_pos_h = 0;             // stale locals of 180C:02A4 (kind > 3)
    void verb_enter_second();                                             // 19B6:07AF/08F8 block
    std::uint8_t room_exit_id(std::uint16_t i) const;
    void ani_bind_layer_sprite(FarPtr dst, FarPtr anis, std::uint16_t id, std::uint8_t mode);
    // 15DC near functions and helpers
    FarPtr nod_node(std::uint16_t n) const;
    FarPtr nod_edge(std::uint16_t e) const;
    void nod_select(FarPtr actor);
    void nod_search(std::uint16_t node);
    std::int16_t nod_find_node(std::uint16_t id);                         // 15DC:000E
    void sprite_layer_unlink(FarPtr actor);                               // 15DC:0039
    void sprite_layer_link(FarPtr actor);                                 // 15DC:0164
    void actor_set_dir_frames(FarPtr actor, std::int16_t dir);            // 15DC:01C3
    void actor_set_mirror(FarPtr actor, std::int16_t dir);                // 15DC:025E
    void actor_face(FarPtr actor, std::int16_t dir);                      // 15DC:02C6
    void nod_relax(std::uint16_t dist, std::uint16_t node);               // 15DC:0300
    std::int16_t walk_next_edge(FarPtr actor);                            // 15DC:03D1
    void nod_set_edge_flags(std::uint16_t node, std::uint16_t v);         // 15DC:0EAF
    int anis_end_depth = 0;
    std::uint16_t anis_caller_di = 0; // DI of sprites_update when anis_run starts (see m13f7.cpp)
    std::int16_t parts_x = 0, parts_px = 0, parts_si = 0; // stale locals of anis_update_parts
    std::uint16_t parts_kind = 0;
    void bios_int9(std::uint8_t scancode, std::uint16_t word);
    FarPtr surf_state() const;
    void engine_buffer_reset();
    void panel_items_draw(std::uint16_t mask);
    FarPtr surf_at(std::uint16_t x, std::uint16_t y) const;
    void rep_movs(FarPtr& src, FarPtr& dst, std::uint16_t n);
    void rep_stos(FarPtr& dst, std::uint8_t v, std::uint16_t n);
    std::uint8_t* screen_ptr(FarPtr p);
    FarPtr room_entry(std::int16_t room) const;
    void room_reloc_mbx(FarPtr m);
    void room_set_nod(FarPtr n);
    FarPtr actions_state() const;
    FarPtr sprite_state_ptr(std::uint16_t off) const;
    gfx::SpriteTarget sprite_target();
    std::span<const std::uint8_t> sprite_bytes(FarPtr p);
    FarPtr p2l_get_ab(std::uint16_t flag, std::uint16_t count, std::uint16_t tab, std::int32_t idx, FarPtr buf,
                      std::int32_t max);
    std::map<std::string, ProbeFn> probes_;
};

} // namespace bifi::engine
