// Bi-Fi 2 source port – what XP00 and XP01 share without any data address: memory access on
// far pointers, the VGA DAC, and functions that are byte-identical in both programs (no
// DGROUP or code-segment variables; tools/re/constdiff.py: no constant differs). Each function
// names both originals ("orig: XP01 … / XP00 …"). Doc: docs/modules/xp00.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>
#include <cstdint>
#include <stdexcept>

#include "core/dos.h"
#include "core/dosmem.h"
#include "core/heap.h"
#include "core/pchw.h"
#include "core/vtime.h"
#include "engine/dosfiles.h"
#include "gfx/sprite.h"

namespace bifi::engine {

class FrameReplay;

using core::FarPtr;

// fatal_exit of either program: the port stops with this exception (message = format string).
struct FatalExit : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Where a program keeps the shared modules (Ghidra segments and code-segment layouts).
struct ProgramLayout {
    DosFilesLayout files;
    std::uint16_t psm; // PSM driver linkage (XP01 2975, XP00 1AB4; byte-identical)
    std::uint16_t sprite;       // sprites/font (XP01 2EA0, XP00 14EB)
    std::uint16_t sprite_shift; // code and CS variables of XP00 14EB lie 2 bytes lower
    std::uint16_t surf;         // drawing surface (XP01 2B72, XP00 19D4)
    std::uint16_t surf_shift;   // its state CS:02EE… lies 70h lower in XP00 (CS:027E…)
    core::HeapLayout heap;      // memory manager (XP01 307D, XP00 1D4F) and DGROUP
    // DOS helper module (XP01 2FB8, XP00 1CB1; CS variables 2 bytes lower in XP00), the stack
    // segment set by the Turbo C start-up (1000:00C5 mov ss) and the atexit table/count in DGROUP.
    std::uint16_t doshlp, doshlp_shift, startup_ss, atexit_tab, atexit_cnt;
    // String module (XP01 3044, XP00 1D22) with its upper-case table in CS; DGROUP offset of
    // argc (far argv follows).
    std::uint16_t strings, upper_tab, argc;
    // Input module (XP01 2819, XP00 1888): subtracted from XP01 offsets – DGROUP 0394…04A0
    // (lo) and 1980…19BC (hi), CS below 09A1 (lo) and from 09E0 on (hi).
    std::uint16_t input, in_ds_lo, in_ds_hi, in_cs_lo, in_cs_hi;
    // P2L module (XP01 1E5C, XP00 147F): DGROUP variable block (table A first), first error
    // message, file name *PSMP2L.DAT and the 10h-byte file identifier.
    std::uint16_t p2l_vars, p2l_msg, p2l_path, p2l_magic;
    // DGROUP block configuration/back buffer/CMBMOU (XP01 1CE8…1D24, 19DC…19E8): subtracted from
    // XP01 offsets (XP00 912h, docs/modules/xp00.md).
    std::uint16_t cmb_shift;
    std::uint16_t scale; // scaler (XP01 27C7, XP00 1840; work values in its CS)
};
inline constexpr ProgramLayout kLayoutXp01{kDosFilesXp01, 0x2975, 0x2EA0, 0, 0x2B72, 0, core::kHeapXp01,
                                           0x2FB8, 0, 0x380D, 0x2FA8, 0x18BC, 0x3044, 0x0172, 0x005F,
                                           0x2819, 0, 0, 0, 0, 0x1EE6, 0x0A38, 0x0B3A, 0x164C, 0, 0x27C7};
inline constexpr ProgramLayout kLayoutXp00{kDosFilesXp00, 0x1AB4, 0x14EB, 0xFFFE, 0x19D4, 0xFF90, core::kHeapXp00,
                                           0x1CB1, 0xFFFE, 0x1F26, 0x1470, 0x105A, 0x1D22, 0x011C, 0x006B,
                                           0x1888, 0x216, 0x90C, 0xC0, 0xF0, 0x1428, 0x06A8, 0x0796, 0x103E,
                                           0x912, 0x1840};

class Program {
public:
    Program(core::DosMemory& m, core::Dos* d, const ProgramLayout& layout)
        : mem(m), dos(d), files(m, d, layout.files), ds(m, core::ghidra_seg(layout.heap.dgroup)),
          heap(m, layout.heap), lay_(layout), kSeg2975(core::ghidra_seg(layout.psm)),
          sprite_seg_(core::ghidra_seg(layout.sprite)), sprite_shift_(layout.sprite_shift),
          surf_seg_(core::ghidra_seg(layout.surf)), surf_shift_(layout.surf_shift) {}
    virtual ~Program() = default;

    // ---- per-program functions used by shared modules ----
    // fatal_exit: the port throws FatalExit (message = format string from memory).
    [[noreturn]] virtual void fatal_exit(std::uint16_t fmt_off, FarPtr arg = {}) = 0; // 1104:084E  1076:080C
    virtual void path_make(FarPtr name, FarPtr dst, std::uint16_t max) = 0;          // 1104:0CE7  1076:0C74
    virtual FarPtr xalloc(std::uint32_t size) = 0;                                   // 1104:0F42  1076:0ECF
    virtual void pal_set(FarPtr rgb, std::uint16_t start, std::uint16_t count) = 0;  // 1104:08D1  1076:088F
    virtual void pal_load(FarPtr p) = 0;                                             // 1104:090E  1076:08CC
    int mem_free(FarPtr p) { return heap.free(p); }                                   // 307D:0720  1D4F:0720
    int mem_free2(FarPtr p) { return heap.free2(p); }                                 // 307D:0840  1D4F:0800
    static FarPtr huge_add_assign(FarPtr p, std::int32_t v);                          // 1000:02F2  1000:02CE

    core::DosMemory& mem;
    core::Dos* dos;       // file services (nullptr in pure memory tests)
    DosFiles files;       // XP01 2FF3/3017, XP00 1CEC/1D03 (engine/dosfiles.h)
    core::Segment ds;     // DGROUP (XP01 Ghidra 350A, XP00 1DD7)
    core::Heap heap;      // XP01 307D, XP00 1D4F (core/heap.h)
    const ProgramLayout lay_;
    std::array<std::uint8_t, 768> dac{}; // VGA DAC (6-bit RGB), written through ports 3C8h/3C9h

    // ---- memory helpers on far pointers ----
    std::uint8_t b(FarPtr p, int o = 0) const { return mem.u8(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    std::uint16_t w(FarPtr p, int o = 0) const { return mem.u16(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    std::uint32_t d(FarPtr p, int o = 0) const { return mem.u32(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    FarPtr ptr(FarPtr p, int o = 0) const { return mem.ptr(p.seg, static_cast<std::uint16_t>(p.off + o)); }
    void setb(FarPtr p, int o, std::uint8_t v) { mem.set8(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setw(FarPtr p, int o, std::uint16_t v) { mem.set16(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setd(FarPtr p, int o, std::uint32_t v) { mem.set32(p.seg, static_cast<std::uint16_t>(p.off + o), v); }
    void setptr(FarPtr p, int o, FarPtr v) { mem.set_ptr(p.seg, static_cast<std::uint16_t>(p.off + o), v); }

    //                                                                       XP01        XP00
    // ---- pointers, block copies, palette (XP01 10D7 / XP00 11E8) ----
    std::uint16_t reloc_offset_list(FarPtr table);                       // 10D7:0147  11E8:0143
    void reloc_offsets(FarPtr base, FarPtr table, std::uint16_t n);       // 10D7:018C  –
    void reloc_offsets_nz(FarPtr base, FarPtr table, std::uint16_t n);    // 10D7:01C9  11E8:01C5
    static FarPtr ptr_normalize(FarPtr p);                                // 10D7:020D  –
    static FarPtr ptr_add(FarPtr p, std::uint32_t off);                   // 10D7:0220  11E8:021C
    void mem_copy_huge(FarPtr src, FarPtr dst, std::uint32_t n);          // 10D7:0243  11E8:023F
    void vga_set_palette(FarPtr rgb, std::uint16_t start, std::uint16_t count);        // 10D7:0008  11E8:0004
    void pal_scale(FarPtr src, FarPtr dst, std::uint16_t count, std::uint16_t factor); // 10D7:002B  11E8:0027

    // ---- memory block routines (XP01 306F / XP00 1D47) ----
    void mem_set(FarPtr dst, std::uint8_t v, std::uint16_t n);            // 306F:0000  1D47:000A
    void mem_copy(FarPtr src, FarPtr dst, std::uint16_t n);               // 306F:001E  1D47:0028
    std::int16_t mem_cmp_len(FarPtr a, FarPtr b, std::int16_t n);         // 306F:0042  1D47:004C

    // ---- strings (XP01 3044 / XP00 1D22) ----
    std::uint16_t wstrlen(FarPtr s);                                      // 3044:000C  1D22:000A
    FarPtr str_rfind(FarPtr s, std::uint8_t c);                           // 3044:0032  1D22:0030
    FarPtr str_find(FarPtr s, std::uint8_t c);                            // 3044:0062  –
    void str_copy_n(FarPtr src, FarPtr dst, std::uint16_t n);             // 3044:00BA  1D22:008A
    void str_copy(FarPtr src, FarPtr dst);                                // 3044:00E8  1D22:00B8
    std::int16_t str_cmp(FarPtr a, FarPtr b);                             // 3044:010E  1D22:00DE
    FarPtr str_cat(FarPtr dst, FarPtr src);                               // 3044:014C  –
    std::uint16_t str_len(FarPtr s);                                      // 3044:0296  1D22:0240
    FarPtr str_upper(FarPtr s);                                           // 3044:0272  1D22:021C
    FarPtr cmdline_option(FarPtr name, std::uint16_t mode);               // 1104:0E6C  1076:0DF9

    // ---- DOS file wrappers (DosFiles) ----
    std::int16_t dos_open(FarPtr name, std::uint8_t mode) { return files.open(name, mode); }
    std::int16_t dos_create(FarPtr name, std::uint8_t attr) { return files.create(name, attr); }
    std::int16_t dos_close(std::uint16_t h) { return files.close(h); }
    std::int16_t dos_read(std::uint16_t h, FarPtr buf, std::uint16_t n) { return files.read(h, buf, n); }
    std::int16_t dos_write(std::uint16_t h, FarPtr buf, std::uint16_t n) { return files.write(h, buf, n); }
    std::int16_t dos_write_line(std::uint16_t h, FarPtr s) { return files.write_line(h, s); } // XP01 only
    void dos_close_all() { files.close_all(); }
    std::int32_t dos_seek(std::uint16_t h, std::int32_t pos) { return files.seek(h, pos); }
    std::int32_t dos_file_size(FarPtr name) { return files.file_size(name); }
    std::int16_t file_exists(FarPtr name);                                // 1104:1045  1076:0FD2
    void fgroup_close_file(FarPtr fg);                                    // 1104:16FC  1076:161E
    // huge file I/O (XP01 10D7 / XP00 11E8; only the far call to dos_read/dos_write differs)
    std::int16_t file_read_huge(std::uint16_t handle, FarPtr buf, std::uint32_t n);  // 10D7:0073  11E8:006F
    std::int16_t file_write_huge(std::uint16_t handle, FarPtr buf, std::uint32_t n); // 10D7:00DD  11E8:00D9

    // ---- image helpers (XP01 1DE4 / XP00 1215, assembler, engine/m1de4.cpp) ----
    std::uint16_t rect_lerp(FarPtr r, std::uint16_t t);                   // 1DE4:004E  1215:004C
    void span_image_blit(FarPtr img, FarPtr surf);                        // 1DE4:00A0  1215:009E

    // ---- scaler (XP01 27C7 / XP00 1840, engine/m27c7.cpp) ----
    void scale_block(FarPtr src, FarPtr dst, std::uint16_t sw, std::uint16_t sh, std::uint16_t spitch,
                     std::int16_t dw, std::int16_t dh, std::uint16_t dpitch); // 27C7:0430  1840:0430

    // ---- screen helpers of the effects module (XP01 1B7E / XP00 1248, engine/m1b7e.cpp) ----
    void screen_reset();                                                  // 1B7E:04E2  1248:039F
    void clip_reset_full();                                               // 1B7E:053C  1248:03F9
    void text_draw_centered(std::int16_t x, std::int16_t y, FarPtr s);    // 1B7E:0570  1248:042D
    void text_draw_centered_xy(std::int16_t x, std::int16_t y, FarPtr s); // 1B7E:059C  1248:0459
    // XP01 DGROUP offset of the configuration/CMBMOU block → this program
    std::uint16_t cmb(std::uint16_t o) const { return static_cast<std::uint16_t>(o - lay_.cmb_shift); }

    // ---- P2L archive RESOURCE\\PSMP2L.DAT (XP01 1E5C / XP00 147F, engine/m1e5c.cpp) ----
    void p2l_open(std::int16_t music, std::int16_t samples);              // 1E5C:0009  147F:0004
    void p2l_close();                                                     // 1E5C:0119  147F:0114
    void p2l_free(FarPtr p);                                              // 1E5C:0176  147F:0171
    FarPtr p2l_get_b(std::int32_t idx, FarPtr buf, std::int32_t max);     // 1E5C:0191  147F:018C
    FarPtr p2l_get_a(std::int32_t idx, FarPtr buf, std::int32_t max);     // 1E5C:0210  147F:020B
    FarPtr p2l_get_song(std::int32_t idx, FarPtr buf, std::int32_t max);  // 1E5C:028F  147F:028A
    FarPtr p2l_get_c2(std::int32_t idx, FarPtr buf, std::int32_t max);    // 1E5C:049A  147F:0495
    FarPtr p2l_load_entry(FarPtr entry, FarPtr buf);                      // 1E5C:056C  147F:0567
    FarPtr p2l_read_at(std::uint32_t pos, std::uint32_t size, FarPtr buf, std::uint32_t alloc); // 1E5C:05E2  147F:05DD

    // ---- RIB unpacker (assembler, XP01 2E84 / XP00 1A97, 287 bytes identical) ----
    void rib_unpack(FarPtr buf, std::uint32_t packed, std::uint32_t unpacked); // 2E84:0000  1A97:0000

    // Differential tests only: a far call to an unported address holding "mov ax, imm16; retf"
    // (B8 lo hi CB) returns imm16 (test stubs written by the harness). Off in the game.
    bool test_stubs = false;

    // ---- hardware waits: the platform (core::Machine) lets virtual time pass; the
    // differential tests install the same stubs on both sides ----
    std::uint16_t timer_set_base_rate(std::uint16_t divisor);             // 29C8:166D  1B07:166D
    std::function<std::uint16_t()> hw_card_detect; // 2975:0343 / 1AB4:0343 (> FFh = no card; unset: none)
    core::VirtualPit* pit = nullptr;   // timer core (XP01 29C8 / XP00 1B07; set by the runner; tests: none)
    std::function<void()> hw_watchdog; // 29C8:1965 inside busy-wait loops (port: virtual CPU time)
    void timer_watchdog() { if (hw_watchdog) hw_watchdog(); } // 29C8:1965
    std::function<void()> hw_spin;     // busy loops without a call (port: virtual CPU time)
    void cpu_spin() { if (hw_spin) hw_spin(); else throw std::logic_error("busy wait without time source"); }

    // ---- PSM driver linkage (XP01 2975 / XP00 1AB4, byte-identical; offsets are XP01's = XP00's) ----
    const std::uint16_t kSeg2975; // runtime segment of the linkage module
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
    // Shutdown part of fatal_exit (XP01 1104:084E, XP00 1076:080C); slot = input timer slot.
    void sys_shutdown(std::uint16_t input_slot);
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
    std::uint16_t dma_off3(std::uint16_t c, std::uint16_t off) const;     // DMA1/2/4 → DMA3 offset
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

    // Differential tests: ported functions by Ghidra address, word arguments as pushed for the
    // original (cdecl, far pointers off, seg); result DX:AX.
    using ProbeFn = std::function<std::uint32_t(const std::vector<std::uint16_t>&)>;
    void add_psm_probes(std::map<std::string, ProbeFn>& p, const char* seg);
    void add_sprite_probes(std::map<std::string, ProbeFn>& p, const char* seg);
    void add_surf_probes(std::map<std::string, ProbeFn>& p, const char* seg);
    void add_input_probes(std::map<std::string, ProbeFn>& p);
    // P2L entries (XP01 1E5C, XP00 147F: every function 5 bytes lower)
    void add_p2l_probes(std::map<std::string, ProbeFn>& p, const char* seg, std::uint16_t shift);
    // shared screen helpers of the effects module (XP01 1B7E, XP00 1248: 143h lower)
    void add_fx_probes(std::map<std::string, ProbeFn>& p, const char* seg, std::uint16_t shift);
    // image helpers (XP01 1DE4, XP00 1215: 2 lower)
    void add_img_probes(std::map<std::string, ProbeFn>& p, const char* seg, std::uint16_t shift);

    // ---- sprites and font (XP01 2EA0 / XP00 14EB; offsets in the comments are XP01's,
    // XP00 = −2; all code-segment state through sprite_state_ptr) ----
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

    FarPtr sprite_state_ptr(std::uint16_t off) const;
    gfx::SpriteTarget sprite_target();
    std::span<const std::uint8_t> sprite_bytes(FarPtr p);
    const std::uint16_t sprite_seg_, sprite_shift_;

    // ---- drawing surface (XP01 2B72 / XP00 19D4; offsets in the comments are XP01's; XP00 has
    // only 0008/0048/0082/010A/0130/020E/0224/02AC, at other offsets; state CS:02EE… − 70h) ----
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

    std::function<bool()> hw_vga_present;          // 2B72:02AC vga_detect
    std::function<std::uint16_t()> hw_set_mode13;  // 2B72:020E (returns the old mode)
    std::function<void()> hw_vretrace; // 2B72:0130 (port: next frame boundary)
    FarPtr surf_state() const;
    FarPtr surf_at(std::uint16_t x, std::uint16_t y) const;
    void rep_movs(FarPtr& src, FarPtr& dst, std::uint16_t n);
    void rep_stos(FarPtr& dst, std::uint8_t v, std::uint16_t n);
    const std::uint16_t surf_seg_, surf_shift_;

    // ---- pointer list (XP01 1104 / XP00 1076) ----
    std::uint16_t ptrlist_append(FarPtr list, std::uint32_t value);       // 1104:097A  1076:0907
    std::uint16_t dos_handlers_install(std::uint16_t table_size);         // 2FB8:0270  1CB1:026E (memory part)

    // ---- input and mouse cursor (XP01 2819 / XP00 1888 = 2819 from 00C0 on; state DS:0394…04A0,
    // 1980…19BC, ring CS:06D0 in XP01 – XP00 offsets from ProgramLayout, docs/modules/xp00.md) ----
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
    // Development aid: mouse values and frames from a recording of the original (framereplay.h).
    FrameReplay* replay = nullptr;
    bool mouse_reset() { return mouse.present; }                          // INT 33h/00h
    std::pair<std::int16_t, std::int16_t> mouse_read_mickeys()            // INT 33h/0Bh
    {
        if (replay)
            return replay_mickeys();
        auto r = std::pair{mouse.mx, mouse.my};
        mouse.mx = mouse.my = 0;
        return r;
    }
    std::uint16_t mouse_buttons() const { return replay ? replay_buttons() : mouse.buttons; } // INT 33h/05h
    std::pair<std::int16_t, std::int16_t> replay_mickeys() const;
    std::uint16_t replay_buttons() const;

    // XP01 offsets of module 2819 → this program (identity for XP01)
    std::uint16_t in_ds(std::uint16_t o) const
    {
        return static_cast<std::uint16_t>(o - (o >= 0x1900 ? lay_.in_ds_hi : lay_.in_ds_lo));
    }
    std::uint16_t in_cs(std::uint16_t o) const
    {
        return static_cast<std::uint16_t>(o - (o < 0x09A1 ? lay_.in_cs_lo : lay_.in_cs_hi));
    }

protected:
    class Scaler; // engine/m27c7.cpp (also used by Xp01::sprite_scale)

private:
    class Input;
    void bios_int9(std::uint8_t scancode, std::uint16_t word);
    // P2L: DGROUP variable / message relative to the layout
    std::uint16_t v_(std::uint16_t o) const { return static_cast<std::uint16_t>(lay_.p2l_vars + o); }
    std::uint16_t m_(std::uint16_t o) const { return static_cast<std::uint16_t>(lay_.p2l_msg + o); }
    FarPtr p2l_get_ab(std::uint16_t flag, std::uint16_t count, std::uint16_t tab, std::int32_t idx, FarPtr buf,
                      std::int32_t max);
};

} // namespace bifi::engine
