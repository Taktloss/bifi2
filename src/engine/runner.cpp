// Bi-Fi 2 source port – runs the ported XP01 on the logic thread (docs/modules/runner.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/runner.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/dos.h"
#include "core/dosmcb.h"
#include "data/dosexe.h"
#include "engine/xp01.h"

namespace bifi::engine {

namespace {

using core::FarPtr;

// Environment of the reference machine (DOSBox-X, docs/modules/heap.md); BLASTER matches the
// emulated SB16. Block 07CAh like in DOSBox-X, tail: count 1 and the program path.
constexpr std::uint16_t kEnvSeg = 0x07CA;
const char* const kEnv[] = {"PATH=Z:\\;Z:\\SYSTEM;Z:\\BIN;Z:\\DOS;Z:\\4DOS;Z:\\DEBUG;Z:\\TEXTUTIL;Z:\\PATCHING",
                            "COMSPEC=Z:\\COMMAND.COM", "PROMPT=$P$G", "BLASTER=A220 I7 D1 H5 P330 T6"};
// Program path as in the DOSBox-X run (game started from the drive root). Its length decides the
// place of argv on the start-up stack (3031:2000 holds at most 16 bytes up to the stack top).
constexpr const char* kProgramPath = "C:\\XP01.EXE";

// Turbo C start-up state and the PC environment the game expects (values seen in DOSBox-X,
// docs/modules/runner.md): PSP 0814h, DOS 5.0, argc 1. Memory part of the start-up
// (environment, stack, program block, MCB chain) after XP01 1000:0000 (Turbo C c0).
void dos_startup(core::DosMemory& mem)
{
    const std::uint16_t ds = core::ghidra_seg(0x350A);
    {
        std::uint16_t o = 0;
        auto put = [&](const char* t) {
            for (std::size_t i = 0; i <= std::char_traits<char>::length(t); ++i)
                mem.set8(kEnvSeg, o++, static_cast<std::uint8_t>(t[i]));
        };
        for (const char* v : kEnv)
            put(v);
        mem.set8(kEnvSeg, o++, 0);
        mem.set16(kEnvSeg, o, 1);
        o = static_cast<std::uint16_t>(o + 2);
        put(kProgramPath);
    }
    mem.set16(core::kPspSeg, 0x02, core::DosMcb::kTopSeg);
    mem.set16(core::kPspSeg, 0x2C, kEnvSeg);
    // orig: XP01 1000:000C…0077 – DS:006B environment, DS:0085 PSP:2, DS:0075 = FFFFh (no
    // "87=" variable), DS:0069 = scanned length + 1, DS:006D = (count·4 + 10h) & FFF0h
    mem.set16(ds, 0x6B, kEnvSeg);
    mem.set16(ds, 0x85, core::DosMcb::kTopSeg);
    mem.set16(ds, 0x75, 0xFFFF);
    {
        std::uint16_t len = 0, count = 0;
        for (const char* v : kEnv) {
            len = static_cast<std::uint16_t>(len + std::char_traits<char>::length(v) + 1);
            ++count;
        }
        mem.set16(ds, 0x69, static_cast<std::uint16_t>(len + 1));
        mem.set16(ds, 0x6D, static_cast<std::uint16_t>((count * 4 + 0x10) & 0xFFF0));
    }
    // orig: XP01 1000:007B…00BF – stack segment 280Dh (+ load segment), _stklen DS:02A8 (≥ 100h)
    // paragraphs + 1: heap start DS:007D = DS:0081, program block shrunk to it (4Ah).
    {
        const auto ss = static_cast<std::uint16_t>(core::kLoadSeg + 0x280D);
        std::uint16_t stklen = mem.u16(ds, 0x2A8);
        if (stklen < 0x100) {
            stklen = 0x100;
            mem.set16(ds, 0x2A8, stklen);
        }
        const auto top = static_cast<std::uint16_t>(ss + (stklen >> 4) + 1);
        mem.set16(ds, 0x7D, top);
        mem.set16(ds, 0x81, top);
        core::DosMcb(mem).reset(static_cast<std::uint16_t>(top - core::kPspSeg));
    }
    // argv as in DOSBox: table 3031:1FF8 = {3031:2000, NULL} at the top of the Turbo C start-up
    // stack (below the heap arena DS:007D).
    const std::uint16_t ss = 0x3031;
    const char* arg0 = kProgramPath;
    for (std::uint16_t i = 0; i <= std::char_traits<char>::length(arg0); ++i)
        mem.set8(ss, static_cast<std::uint16_t>(0x2000 + i), static_cast<std::uint8_t>(arg0[i]));
    mem.set_ptr(ss, 0x1FF8, {0x2000, ss});
    mem.set_ptr(ss, 0x1FFC, {});
    mem.set16(ds, 0x5F, 1);
    mem.set_ptr(ds, 0x61, {0x1FF8, ss});
    mem.set16(ds, 0x6F, core::kPspSeg);
    mem.set8(ds, 0x71, 5);
    mem.set8(ds, 0x72, 0);
    // BIOS data area: keyboard buffer 0040:001E…003D
    for (std::uint16_t o : {0x1A, 0x1C, 0x80})
        mem.set16(0x40, o, 0x1E);
    mem.set16(0x40, 0x82, 0x3E);
    // mouse driver present (INT 33h vector ≠ 0)
    mem.set_ptr(0, 0xCC, {0x0000, 0xC800});
    // Hardware IRQ vectors as in DOSBox-X (BIOS handlers; machine dependent, only "set" matters:
    // DMA module 3 keeps the old IRQ vector in CS:0276 and tests it for ≠ 0 at 10EE/0F73).
    // INT 08h/09h are set by the game itself (timer: VirtualPit).
    static constexpr std::pair<std::uint8_t, FarPtr> kIrqVec[] = {
        {0x0A, {0xFF55, 0xF000}}, {0x0B, {0xCE80, 0xF000}}, {0x0C, {0xCE80, 0xF000}},
        {0x0D, {0xCE80, 0xF000}}, {0x0E, {0xCCE0, 0xF000}}, {0x0F, {0x000E, 0x0070}},
        {0x70, {0xCC20, 0xF000}}, {0x71, {0xCC40, 0xF000}}, {0x72, {0xCE80, 0xF000}},
        {0x73, {0xCE80, 0xF000}}, {0x74, {0xD020, 0xF000}}, {0x76, {0xCCA0, 0xF000}},
        {0x77, {0xCCC0, 0xF000}}};
    for (const auto& [v, p] : kIrqVec)
        mem.set_ptr(0, static_cast<std::uint16_t>(v * 4), p);
    // Turbo C conio video state (set before sys_init returns by XP01 1000:053B, BIOS INT 10h
    // 0Fh/08h) as seen in DOSBox-X in text mode 3:
    // window 0,0–79,24, attribute 07h, mode 3, 25×80, display B800:0000.
    static constexpr std::uint8_t kVideo[] = {0x4F, 0x18, 0x07, 0x07, 0x03, 0x19, 0x50};
    for (std::uint16_t i = 0; i < sizeof kVideo; ++i)
        mem.set8(ds, static_cast<std::uint16_t>(0x196A + i), kVideo[i]);
    mem.set16(ds, 0x1975, 0xB800);
}

// BIOS keyboard word (ASCII | scancode << 8) for a make code, US layout without modifiers
// besides shift. UNVERIFIED: the original ran with the German keyboard driver.
std::uint16_t bios_word(std::uint8_t sc, bool shift)
{
    static const char lower[] = "\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
    static const char upper[] = "\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    if (sc < sizeof(lower) - 1)
        return static_cast<std::uint16_t>(static_cast<std::uint8_t>((shift ? upper : lower)[sc]) | sc << 8);
    return static_cast<std::uint16_t>(sc << 8); // F-keys etc.: ASCII 0
}

} // namespace

std::vector<ScriptedInput> parse_input_script(const std::string& text)
{
    std::vector<ScriptedInput> out;
    std::istringstream in(text);
    std::string line;
    int n = 0;
    using T = core::InputEvent::Type;
    while (std::getline(in, line)) {
        ++n;
        if (auto h = line.find('#'); h != std::string::npos)
            line.resize(h);
        std::istringstream ls(line);
        double t;
        std::string what;
        if (!(ls >> t))
            continue;
        if (!(ls >> what))
            throw std::runtime_error("Eingabeskript Zeile " + std::to_string(n) + ": Ereignis fehlt");
        int a = 0, b = 0;
        if (what == "move" && ls >> a >> b) {
            out.push_back({t, {T::MouseMove, a, b}});
        } else if ((what == "down" || what == "up") && ls >> a) {
            out.push_back({t, {T::MouseButton, a, what == "down"}});
        } else if (what == "key" && ls >> std::hex >> a) {
            out.push_back({t, {T::Key, a, 1}});
            out.push_back({t + 0.05, {T::Key, a, 0}});
        } else if ((what == "keydown" || what == "keyup") && ls >> std::hex >> a) {
            out.push_back({t, {T::Key, a, what == "keydown"}});
        } else {
            throw std::runtime_error("Eingabeskript Zeile " + std::to_string(n) + ": unbekannt: " + line);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const auto& x, const auto& y) { return x.t < y.t; });
    return out;
}

void run_room_dev(core::Machine& m, core::Vfs& vfs, const RunOptions& opt)
{
    auto exe = vfs.read("XP01.EXE");
    if (!exe)
        throw std::runtime_error("XP01.EXE fehlt in BIFI.PAK");
    m.mem.load_program(data::unpack_game_exe(*exe));
    dos_startup(m.mem);
    // PSMCFG4.DAT is written by the sound setup (PSMCFG4.EXE), it is not in BIFI.PAK. sys_init
    // only compares the first 16h bytes with DS:04A2; the rest is the card configuration
    // (here the values seen with a SB16 stereo: music 388h, digital 220h, card type 4).
    if (!vfs.exists("PSMCFG4.DAT")) {
        std::vector<std::uint8_t> cfg(0x24, 0);
        const std::uint16_t ds = core::ghidra_seg(0x350A);
        for (std::uint16_t i = 0; i < 0x16; ++i)
            cfg[i] = m.mem.u8(ds, static_cast<std::uint16_t>(0x04A2 + i));
        const std::uint16_t card[7] = {0x0001, 0x0388, 0x0001, 0x0220, 0x0028, 0x0001, 0x0004};
        for (int i = 0; i < 7; ++i) {
            cfg[0x16 + 2 * i] = static_cast<std::uint8_t>(card[i]);
            cfg[0x17 + 2 * i] = static_cast<std::uint8_t>(card[i] >> 8);
        }
        vfs.write("PSMCFG4.DAT", cfg);
    }
    core::Dos dos(m.mem, vfs);
    Xp01 x(m.mem, &dos);
    // orig: XP01 1000:047D _setenvp – environ = mem_alloc(DS:006D) (the first request: sets up
    // the heap), pointers to the variables, NULL at the end.
    {
        const FarPtr env = x.mem_alloc(x.ds.u16(0x6D));
        if (env.null())
            throw std::runtime_error("_setenvp: kein Speicher");
        x.ds.set_ptr(0x65, env);
        std::uint16_t o = 0;
        FarPtr e = env;
        while (m.mem.u8(kEnvSeg, o) != 0) {
            x.setptr(e, 0, {o, kEnvSeg});
            e.off = static_cast<std::uint16_t>(e.off + 4);
            while (m.mem.u8(kEnvSeg, o++) != 0) {
            }
        }
        x.setptr(e, 0, {});
    }
    x.pit = &m.pit;
    x.hw_card_detect = [&opt]() -> std::uint16_t { return opt.sound ? 0 : 0xFFFF; };
    x.hw_opl_write = [&m](std::uint16_t port, std::uint8_t reg, std::uint8_t val) { m.opl_write(port, reg, val); };
    if (opt.sound) { // emulated SB16 (220h, IRQ 7, DMA 1) for the digital output (DMA module 3)
        m.enable_hw();
        x.attach_pchw(&m.hw);
    }
    x.mouse.present = true;
    x.lenient_unported = opt.lenient;
    x.on_unported = opt.on_unported;

    bool shift = false;
    double fx = 0, fy = 0;
    std::size_t script_pos = 0;
    auto next_event = [&](core::InputEvent& ev) {
        if (script_pos < opt.script.size() &&
            static_cast<double>(m.pit.elapsed()) >= opt.script[script_pos].t * core::kPitHz) {
            ev = opt.script[script_pos++].ev;
            return true;
        }
        return m.poll_input(ev);
    };
    auto pump = [&] {
        core::InputEvent ev;
        while (next_event(ev)) {
            switch (ev.type) {
            case core::InputEvent::Type::MouseMove: {
                fx += ev.a * opt.mouse_scale;
                fy += ev.b * opt.mouse_scale;
                const auto ix = static_cast<int>(std::trunc(fx)), iy = static_cast<int>(std::trunc(fy));
                fx -= ix;
                fy -= iy;
                x.mouse.mx = static_cast<std::int16_t>(x.mouse.mx + ix);
                x.mouse.my = static_cast<std::int16_t>(x.mouse.my + iy);
                break;
            }
            case core::InputEvent::Type::MouseButton: {
                const auto bit = static_cast<std::uint16_t>(1u << ev.a);
                x.mouse.buttons = ev.b ? (x.mouse.buttons | bit) : (x.mouse.buttons & ~bit);
                break;
            }
            case core::InputEvent::Type::Key: {
                const auto code = static_cast<unsigned>(ev.a);
                const auto sc = static_cast<std::uint8_t>(code & 0x7F);
                if (sc == 0x2A || sc == 0x36)
                    shift = ev.b != 0;
                if (code & 0xE000)
                    x.kbd_irq(0xE0, 0);
                const auto make = static_cast<std::uint8_t>(ev.b ? sc : (sc | 0x80));
                x.kbd_irq(make, ev.b ? bios_word(sc, shift) : 0);
                break;
            }
            }
        }
    };
    x.hw_vretrace = [&] {
        m.dac = x.dac;
        m.present();
        pump();
    };
    std::uint64_t dbg_next = 0;
    const bool dbg_mouse = std::getenv("BIFI_DBG_MOUSE") != nullptr; // development aid
    x.hw_watchdog = [&] {
        if (m.pit.elapsed() >= dbg_next) {
            dbg_next = m.pit.elapsed() + core::kPitHz / 4;
            if (dbg_mouse) // cursor (DS:0486/0488), verb/mode/object 1, hit zone (DS:049A)
                std::fprintf(stderr, "t=%.3f pos=%d,%d verb=%X mode=%X obj=%X zone=%04X:%04X player=%X\n",
                             static_cast<double>(m.pit.elapsed()) / core::kPitHz,
                             static_cast<std::int16_t>(x.ds.u16(0x486)), static_cast<std::int16_t>(x.ds.u16(0x488)),
                             x.ds.u16(0x2D38), x.ds.u16(0x2D3A), x.ds.u16(0x2D3C), x.ds.u16(0x49C), x.ds.u16(0x49A), x.ds.u16(0x1ED8));
        }
        m.dac = x.dac; // a frame boundary may be crossed inside
        m.spend_cpu();
        pump();
    };
    x.hw_spin = x.hw_watchdog;

    if (opt.room <= 0) { // real start: options menu, then the main loop over the room table
        try {
            x.xp01_main();
        } catch (const FatalExit& e) {
            if (*e.what()) // fatal_exit(NULL) is the normal end of XP01
                throw;
        }
        return;
    }

    // Development mode: start of xp01_main without options menu and saved state, then the
    // room loop below (see runner.md).
    x.sys_init();
    if (const char* path = std::getenv("BIFI_DUMP_SYSINIT")) { // development aid: 1 MiB after sys_init
        if (std::FILE* f = std::fopen(path, "wb")) {
            std::fwrite(x.mem.span_linear(0, 0x100000).data(), 1, 0x100000, f);
            std::fclose(f);
        }
    }
    x.game_init_resources();
    x.panels_load();
    {
        const std::uint32_t probe = x.ds.u16(0x2B0) ? 0x32000 : x.ds.u16(0x2AC) ? 0x25800 : 0x23000;
        x.mem_free2(x.xalloc(probe));
    }
    const FarPtr back = x.ds.ptr(0x1D24);
    x.setw(back, 0, 0x140);
    x.setw(back, 2, 0xC8);
    x.setptr(back, 4, back + 8);
    x.surf_set(back);
    x.surf_clear(0);
    x.panel_init();

    // Generic part of a room handler, as in XP01 20BC:0196 room04_main: room_enter (DS:200E still
    // the previous room), 200E = 200C, room_setup(200C, entry = DS:200A), room_show, loop
    // input_get_event/input_process/game_frame until 200A ≠ 0 (20BC:02C3…02D7), then
    // ani_save_state, room_leave, room_unload. Development mode: every room runs this generic
    // part (the room's own handler code is not ported yet); a room change continues with the
    // next room.
    x.ds.set16(0x200E, 0);
    x.ds.set16(0x200C, static_cast<std::uint16_t>(opt.room));
    // Entry DS:200A = exit id through which the room is entered. Default (development choice):
    // the room's first exit (room table +02), else 0. With −1 the player gets no position.
    int entry = opt.entry;
    if (entry == kEntryDefault) {
        entry = x.mem.u8(core::ghidra_seg(0x3181), static_cast<std::uint16_t>(opt.room * 0x44 + 9));
    }
    x.ds.set16(0x200A, static_cast<std::uint16_t>(entry));
    while (static_cast<std::int16_t>(x.ds.u16(0x200C)) > 0) {
        const std::uint16_t room = x.ds.u16(0x200C);
        if (room >= 0x5C)
            throw std::runtime_error("Raum außerhalb der Tabelle: " + std::to_string(room));
        if (opt.on_room)
            opt.on_room(room);
        // Room table 3181:0007 + n·44h, +2C: room handler (orig: 1060:0189)
        const FarPtr handler = x.ptr({static_cast<std::uint16_t>(room * 0x44 + 0x33), core::ghidra_seg(0x3181)});
        if (x.is_ported(handler)) {
            x.far_call(handler, {});
            continue;
        }
        if (opt.on_unported)
            opt.on_unported(std::string("Raum-Handler (generischer Ersatz) für Raum ") + std::to_string(room));
        x.room_enter();
        x.ds.set16(0x200E, room);
        x.room_setup(room, static_cast<std::int16_t>(x.ds.u16(0x200A)));
        x.room_show();
        x.ds.set16(0x200A, 0);
        x.room_main_loop();
    }
}

} // namespace bifi::engine
