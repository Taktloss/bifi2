// Bi-Fi 2 source port – shared part of XP00/XP01: probe entries of the shared modules.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/program.h"

#include <cstdio>
#include <stdexcept>

namespace bifi::engine {

namespace {
FarPtr fp(const std::vector<std::uint16_t>& a, std::size_t i) { return {a.at(i), a.at(i + 1)}; }
std::uint32_t ret(FarPtr p) { return p.off | static_cast<std::uint32_t>(p.seg) << 16; }
std::int16_t sw(const std::vector<std::uint16_t>& a, std::size_t i) { return static_cast<std::int16_t>(a.at(i)); }
} // namespace

void Program::add_p2l_probes(std::map<std::string, ProbeFn>& p, const char* seg, std::uint16_t shift)
{
    auto k = [seg, shift](std::uint16_t off) {
        char key[16];
        std::snprintf(key, sizeof key, "%s:%04X", seg, static_cast<unsigned>(off - shift));
        return std::string(key);
    };
    auto sdw = [](const auto& a, std::size_t i) {
        return static_cast<std::int32_t>(a.at(i) | static_cast<std::uint32_t>(a.at(i + 1)) << 16);
    };
    p[k(0x0009)] = [this](const auto& a) { p2l_open(sw(a, 0), sw(a, 1)); return 0u; };
    p[k(0x0119)] = [this](const auto&) { p2l_close(); return 0u; };
    p[k(0x0176)] = [this](const auto& a) { p2l_free(fp(a, 0)); return 0u; };
    p[k(0x0191)] = [this, sdw](const auto& a) { return ret(p2l_get_b(sdw(a, 0), fp(a, 2), sdw(a, 4))); };
    p[k(0x0210)] = [this, sdw](const auto& a) { return ret(p2l_get_a(sdw(a, 0), fp(a, 2), sdw(a, 4))); };
    p[k(0x028F)] = [this, sdw](const auto& a) { return ret(p2l_get_song(sdw(a, 0), fp(a, 2), sdw(a, 4))); };
}

void Program::add_fx_probes(std::map<std::string, ProbeFn>& p, const char* seg, std::uint16_t shift)
{
    auto k = [seg, shift](std::uint16_t off) {
        char key[16];
        std::snprintf(key, sizeof key, "%s:%04X", seg, static_cast<unsigned>(off - shift));
        return std::string(key);
    };
    p[k(0x04E2)] = [this](const auto&) { screen_reset(); return 0u; };
    p[k(0x053C)] = [this](const auto&) { clip_reset_full(); return 0u; };
    p[k(0x0570)] = [this](const auto& a) { text_draw_centered(sw(a, 0), sw(a, 1), fp(a, 2)); return 0u; };
    p[k(0x059C)] = [this](const auto& a) { text_draw_centered_xy(sw(a, 0), sw(a, 1), fp(a, 2)); return 0u; };
}

void Program::add_img_probes(std::map<std::string, ProbeFn>& p, const char* seg, std::uint16_t shift)
{
    auto k = [seg, shift](std::uint16_t off) {
        char key[16];
        std::snprintf(key, sizeof key, "%s:%04X", seg, static_cast<unsigned>(off - shift));
        return std::string(key);
    };
    p[k(0x004E)] = [this](const auto& a) { return static_cast<std::uint32_t>(rect_lerp(fp(a, 0), a.at(2))); };
    p[k(0x00A0)] = [this](const auto& a) { span_image_blit(fp(a, 0), fp(a, 2)); return 0u; };
}

// PSM linkage and driver stubs under the program's segment name (XP01 "2975", XP00 "1AB4"),
// plus the test steps HWTIME/SERVICE/MUSTICK (word arguments as pushed for the original).
void Program::add_psm_probes(std::map<std::string, ProbeFn>& p, const char* seg)
{
    auto k = [seg](const char* off) { return std::string(seg) + ":" + off; };
    p[k("0283")] = [this](const auto& a) { return static_cast<std::uint32_t>(psm_mus_init(fp(a, 0), a.at(2))); };
    p[k("02D4")] = [this](const auto&) { psm_mus_shutdown(); return 0u; };
    for (std::uint16_t i = 0; i < 15; ++i) { // MUS stubs (jmp far into the linked module)
        char key[16];
        const auto off = static_cast<std::uint16_t>(0x021C + 5 * i);
        std::snprintf(key, sizeof key, "%s:%04X", seg, off);
        p[key] = [this, off](const auto& a) { return snd_stub(off, a); };
    }
    p[k("0469")] = [this](const auto& a) {
        return static_cast<std::uint32_t>(psm_dma_init(fp(a, 0), a.at(2), a.at(3), a.at(4), a.at(5)));
    };
    p[k("050B")] = [this](const auto&) { psm_dma_shutdown(); return 0u; };
    for (std::uint16_t i = 0; i < 25; ++i) { // DMA stubs (jmp far into the linked module)
        char key[16];
        const auto off = static_cast<std::uint16_t>(0x03DC + 5 * i);
        std::snprintf(key, sizeof key, "%s:%04X", seg, off);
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
        mus_timer(mem.u16(kSeg2975, 0x021F));
        return 0u;
    };
}

// Drawing-surface entries under the program's segment name. XP00 19D4 has only some of them, at
// other offsets (docs/modules/xp00.md); `own` maps the XP01 offset to the program's.
void Program::add_surf_probes(std::map<std::string, ProbeFn>& p, const char* seg)
{
    static const std::map<std::uint16_t, std::uint16_t> kXp00{
        {0x0008, 0x000A}, {0x0048, 0x004A}, {0x0082, 0x0084}, {0x010A, 0x010C}, {0x0224, 0x01F6}};
    auto add = [&](std::uint16_t off, ProbeFn fn) {
        std::uint16_t own = off;
        if (surf_shift_ != 0) { // XP00
            auto it = kXp00.find(off);
            if (it == kXp00.end())
                return;
            own = it->second;
        }
        char key[16];
        std::snprintf(key, sizeof key, "%s:%04X", seg, own);
        p[key] = std::move(fn);
    };
    auto b8 = [](const auto& a, std::size_t i) { return static_cast<std::uint8_t>(a.at(i)); };
    add(0x0008, [this](const auto& a) { surf_get_image(a.at(0), a.at(1), a.at(2), a.at(3), fp(a, 4)); return 0u; });
    add(0x0048, [this](const auto& a) { surf_put_image(a.at(0), a.at(1), fp(a, 2)); return 0u; });
    add(0x0082, [this](const auto& a) {
        surf_put_image_part(a.at(0), a.at(1), fp(a, 2), a.at(4), a.at(5), a.at(6), a.at(7));
        return 0u;
    });
    add(0x00D2, [this, b8](const auto& a) { surf_fill_rect(a.at(0), a.at(1), a.at(2), a.at(3), b8(a, 4)); return 0u; });
    add(0x010A, [this, b8](const auto& a) { surf_clear(b8(a, 0)); return 0u; });
    add(0x0140, [this, b8](const auto& a) { surf_hline(a.at(0), a.at(1), a.at(2), b8(a, 3)); return 0u; });
    add(0x0170, [this, b8](const auto& a) { surf_vline(a.at(0), a.at(1), a.at(2), b8(a, 3)); return 0u; });
    add(0x019A, [this](const auto& a) { surf_get(fp(a, 0)); return 0u; });
    add(0x01BA, [this](const auto& a) {
        surf_blit_to_screen(a.at(0), a.at(1), a.at(2), a.at(3), a.at(4), a.at(5));
        return 0u;
    });
    add(0x0224, [this](const auto& a) { surf_set(fp(a, 0)); return 0u; });
    add(0x026A, [this, b8](const auto& a) { surf_frame_rect(a.at(0), a.at(1), a.at(2), a.at(3), b8(a, 4)); return 0u; });
}

// Sprite/font entries under the program's segment name; offsets XP01 + sprite_shift_.
void Program::add_sprite_probes(std::map<std::string, ProbeFn>& p, const char* seg)
{
    auto k = [this, seg](std::uint16_t off) {
        char key[16];
        std::snprintf(key, sizeof key, "%s:%04X", seg, static_cast<std::uint16_t>(off + sprite_shift_));
        return std::string(key);
    };
    p[k(0x0E1E)] = [this](const auto&) { return ret(sprite_target_state()); };
    p[k(0x0E24)] = [this](const auto& a) {
        sprite_set_target(sw(a, 0), sw(a, 1), sw(a, 2), sw(a, 3), a.at(4), a.at(5), fp(a, 6));
        return 0u;
    };
    p[k(0x0E5F)] = [this](const auto& a) { return static_cast<std::uint16_t>(sprite_draw_clip(sw(a, 0), sw(a, 1), fp(a, 2))); };
    p[k(0x0EC3)] = [this](const auto& a) { return static_cast<std::uint16_t>(sprite_draw_clip_tr(sw(a, 0), sw(a, 1), fp(a, 2))); };
    p[k(0x0F16)] = [this](const auto& a) { sprite_draw(sw(a, 0), sw(a, 1), fp(a, 2)); return 0u; };
    p[k(0x0F74)] = [this](const auto& a) { text_draw_char(sw(a, 0), sw(a, 1), static_cast<std::uint8_t>(a.at(2))); return 0u; };
    p[k(0x0F8F)] = [this](const auto& a) { text_draw(sw(a, 0), sw(a, 1), fp(a, 2)); return 0u; };
    p[k(0x100D)] = [this](const auto& a) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(text_width(fp(a, 0)))); };
    p[k(0x1062)] = [this](const auto& a) {
        return static_cast<std::uint32_t>(static_cast<std::uint16_t>(char_width(static_cast<std::uint8_t>(a.at(0)))));
    };
    p[k(0x108C)] = [this](const auto&) { return ret(font_state()); };
    p[k(0x1175)] = [this](const auto& a) { sprite_recolor(fp(a, 0), static_cast<std::uint8_t>(a.at(2))); return 0u; };
}

// Input module under the program's segment (XP01 2819, XP00 1888; keys from the XP01 offsets via
// in_cs), plus the test steps KEY/MOUSE. XP00 lacks cursor_set_pos 0000, key_translate 09A1 and
// zone_remove_checked 09B0 (docs/modules/xp00.md).
void Program::add_input_probes(std::map<std::string, ProbeFn>& p)
{
    const bool xp01 = lay_.in_cs_lo == 0;
    auto k = [this](std::uint16_t off) {
        char key[16];
        std::snprintf(key, sizeof key, "%04X:%04X", lay_.input, in_cs(off));
        return std::string(key);
    };
    auto u = [](std::uint16_t v) { return static_cast<std::uint32_t>(v); };
    if (xp01)
        p[k(0x0000)] = [this](const auto& a) { cursor_set_pos(sw(a, 0), sw(a, 1)); return 0u; };
    p[k(0x01A2)] = [this](const auto&) { return ret(input_peek_event()); };
    p[k(0x01B0)] = [this](const auto&) { return ret(input_get_event()); };
    p[k(0x0210)] = [this](const auto& a) { zone_remove(fp(a, 0)); return 0u; };
    p[k(0x0233)] = [this](const auto& a) { zone_drop_first(a.at(0)); return 0u; };
    p[k(0x03CA)] = [this](const auto& a) { cursor_save_bg_from(fp(a, 0), fp(a, 2)); return 0u; };
    p[k(0x0409)] = [this](const auto& a) { cursor_draw_to(fp(a, 0), fp(a, 2)); return 0u; };
    p[k(0x0544)] = [this](const auto&) { kbd_restore(); return 0u; };
    p[k(0x055F)] = [this](const auto& a) { kbd_set_keymap(fp(a, 0)); return 0u; };
    p[k(0x0590)] = [this, u](const auto& a) { return u(static_cast<std::uint16_t>(kbd_gamekeys_mode(sw(a, 0)))); };
    p[k(0x07E9)] = [this, u](const auto&) { return u(kbd_peek()); };
    p[k(0x0843)] = [this, u](const auto&) { return u(kbd_get()); };
    p[k(0x0847)] = [this](const auto&) { kbd_flush(); return 0u; };
    p[k(0x099D)] = [this](const auto&) { kbd_flush(); return 0u; };
    p[k(0x0987)] = [this, u](const auto&) { return u(key_peek_event()); };
    p[k(0x098D)] = [this, u](const auto&) { return u(key_next_event()); };
    if (xp01)
        p[k(0x09A1)] = [this, u](const auto& a) { return u(key_translate(a.at(0))); };
    if (xp01)
        p[k(0x09B0)] = [this, u](const auto& a) { return u(zone_remove_checked(fp(a, 0))); };
    p[k(0x0AB0)] = [this, u](const auto&) { return u(cursor_show()); };
    p[k(0x0B02)] = [this, u](const auto&) { return u(cursor_hide()); };
    p[k(0x0B2A)] = [this, u](const auto& a) {
        return u(static_cast<std::uint16_t>(cursor_hide_in_rect(a.at(0), a.at(1), a.at(2), a.at(3))));
    };
    p[k(0x0B8A)] = [this, u](const auto&) { return u(cursor_freeze()); };
    p[k(0x0B9A)] = [this, u](const auto&) { return u(cursor_unfreeze()); };
    p[k(0x0BE0)] = [this](const auto& a) { cursor_define_shape(fp(a, 0), fp(a, 2)); return 0u; };
    p[k(0x0C80)] = [this, u](const auto&) { return u(input_init()); };
    p[k(0x0CEE)] = [this](const auto&) { input_shutdown(); return 0u; };
    p[k(0x0D10)] = [this](const auto& a) { input_timer_slot(a.at(0)); return 0u; };
    p[k(0x1297)] = [this](const auto&) { cursor_refresh_shape(); return 0u; };
    p[k(0x15B1)] = [this](const auto&) { input_reset(); return 0u; };
    // test helpers: keyboard IRQ (scancode, BIOS word); mouse hardware lives in the probe
    p["KEY:0000"] = [this](const auto& a) { kbd_irq(static_cast<std::uint8_t>(a.at(0)), a.at(1)); return 0u; };
    p["MOUSE:0000"] = [this](const auto& a) {
        mouse.mx = static_cast<std::int16_t>(mouse.mx + static_cast<std::int16_t>(a.at(0)));
        mouse.my = static_cast<std::int16_t>(mouse.my + static_cast<std::int16_t>(a.at(1)));
        mouse.buttons = a.at(2);
        return 0u;
    };
}

} // namespace bifi::engine
