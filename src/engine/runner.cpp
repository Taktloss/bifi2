// Bi-Fi 2 source port – runs the ported XP01 on the logic thread (docs/modules/runner.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/runner.h"

#include <algorithm>
#include <memory>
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
#include "engine/framereplay.h"
#include "engine/xp00.h"
#include "engine/xp01.h"

namespace bifi::engine {

namespace {

using core::FarPtr;

// Environment of the reference machine (DOSBox-X, docs/modules/heap.md); BLASTER matches the
// emulated SB16. Block 07CAh like in DOSBox-X, tail: count 1 and the program path.
constexpr std::uint16_t kEnvSeg = 0x07CA;
const char* const kEnv[] = {"PATH=Z:\\;Z:\\SYSTEM;Z:\\BIN;Z:\\DOS;Z:\\4DOS;Z:\\DEBUG;Z:\\TEXTUTIL;Z:\\PATCHING",
                            "COMSPEC=Z:\\COMMAND.COM", "PROMPT=$P$G", "BLASTER=A220 I7 D1 H5 P330 T6"};
// Where the Turbo C start-up (c0, 1000:0000) of a program keeps its state. XP00's variables lie
// 0Ch higher than XP01's; XP00 adds SP/16 of the EXE header to the arena start (1000:007B),
// XP01 does not. Program path as in the DOSBox-X run (game started from the drive root); its
// length decides the place of argv 10h bytes below the stack top (at most 16 bytes).
struct StartupLayout {
    std::uint16_t dgroup;   // Ghidra segment of DGROUP
    std::uint16_t off;      // Turbo C DGROUP variables: offset to XP01's
    std::uint16_t ss;       // Ghidra segment of the stack (mov ss at 1000:00C5)
    std::uint16_t sp_paras; // SP/16 counted into the arena start
    std::uint16_t stklen;   // DGROUP offset of _stklen
    std::uint16_t conio;    // DGROUP offset of the conio video state (7 bytes, B800h at +0Bh)
    std::uint16_t cpu;      // DGROUP offset of the CPU type of the start-up (XP00 only), 0 = none
    const char* path;
    const char* name;       // MCB owner name (DOSBox-X: from the program file)
};
// XP01: docs/modules/runner.md. XP00: DOSBox-X run 2026-11-26 (re/private/obs/xp00sys, halt
// after the system start at 105C:0014): SS 174Ah, argv 174A:21F8 → 174A:2200, arena DS:0089 196Bh,
// environ DS:0071, conio state DS:105E.
constexpr StartupLayout kStartXp01{0x350A, 0x00, 0x380D, 0x00, 0x02A8, 0x196A, 0, "C:\\XP01.EXE", "XP01"};
constexpr StartupLayout kStartXp00{0x1DD7, 0x0C, 0x1F26, 0x20, 0x0094, 0x105E, 0x0096, "C:\\XP00.EXE", "XP00"};

// Turbo C start-up state and the PC environment the game expects (values seen in DOSBox-X,
// docs/modules/runner.md): PSP 0814h, DOS 5.0, argc 1. Memory part of the start-up
// (environment, stack, program block, MCB chain) after 1000:0000 (Turbo C c0).
// Command tail as DOSBox-X's COMMAND.COM passes it (seen 2026-12-01, re/private/obs/juke2: "bifi.bat
// /JUKEBOX" → PSP:80 = 09h " /JUKEBOX" 0Dh; without arguments 00h 0Dh): a space before each
// argument, trailing empty batch parameters (%2…%5) do not appear.
std::string command_tail(const std::vector<std::string>& args)
{
    std::string t;
    for (const auto& a : args)
        t += " " + a;
    return t;
}

// orig: XP00 0035:000B / XP01 0037:000F __setargv (Turbo C 2.0, CL.LIB:SETARGV) – program path
// and command tail onto the stack below SP−2, argument zeros as separators, then the table
// argv[argc+1] below it. Returns argc; *table = offset of argv in SS.
std::uint16_t setargv(core::DosMemory& mem, std::uint16_t ss, std::uint16_t sp, const char* path,
                      const std::string& tail, std::uint16_t* table)
{
    const auto name_len = static_cast<std::uint16_t>(std::char_traits<char>::length(path) + 1); // cx
    const auto tail_cnt = static_cast<std::uint16_t>(tail.size() + 1);                           // bx (incl. 0Dh)
    sp = static_cast<std::uint16_t>(sp - 2);
    const auto size = static_cast<std::uint16_t>((1 + tail_cnt + name_len) & 0xFFFE);
    const auto start = static_cast<std::uint16_t>(sp - size);
    std::uint16_t di = start;
    for (std::uint16_t i = 0; i + 1 < name_len; ++i)
        mem.set8(ss, di++, static_cast<std::uint8_t>(path[i]));
    mem.set8(ss, di++, 0);
    // 0035:0076…00C0: AH = previous character, AL = current; a character (or the zero for a
    // separator) is stored when AX ≠ 0, so separators collapse. '"' switches to quote mode
    // (spaces kept); \" stands for a quote character.
    std::string src = tail + '\r';
    std::size_t si = 0;
    std::uint16_t cx = tail_cnt, dx = 0, argc = 1;
    std::uint16_t ax = 0;
    // 0035:0099: store, fetch the next character. Result: 0 = end (CF), 1 = quote (ZF), 2 = char.
    auto next = [&]() -> int {
        if (ax != 0) {
            ++dx;
            mem.set8(ss, di++, static_cast<std::uint8_t>(ax));
            if ((ax & 0xFF) == 0)
                ++argc;
        }
        ax = static_cast<std::uint16_t>((ax & 0xFF) << 8);
        if (cx == 0)
            return 0;
        std::uint8_t al = si < src.size() ? static_cast<std::uint8_t>(src[si]) : 0;
        ++si;
        --cx;
        if (al == '"')
            return 1; // AL = 0
        if (al == '\\' && si < src.size() && src[si] == '"') {
            al = '"';
            ++si;
            --cx;
        }
        ax = static_cast<std::uint16_t>(ax | al);
        return 2;
    };
    for (;;) {
        int r = next(); // 0035:007D
        if (r == 0)
            break;
        if (r == 1) { // 0035:0082…0087: inside quotes until the closing quote or the end (both
            do        // continue at 0089 with AL = 0; the end is noticed by the next call)
                r = next();
            while (r == 2);
        }
        const auto al = static_cast<std::uint8_t>(ax);
        if (al == ' ' || al == '\r' || al == '\t') // 0035:0089
            ax = static_cast<std::uint16_t>(ax & 0xFF00);
    }
    // 0035:00C6…0101: argc, table of argc+1 far pointers below the strings, filled by scanning
    // name_len + dx characters (each string up to its zero), then NULL.
    std::uint16_t count = static_cast<std::uint16_t>(name_len + dx);
    auto bp = static_cast<std::uint16_t>(start - (argc + 1) * 4);
    *table = bp;
    std::uint16_t s = start;
    while (count != 0) {
        mem.set_ptr(ss, bp, {s, ss});
        bp = static_cast<std::uint16_t>(bp + 4);
        std::uint8_t c = 1;
        while (count != 0 && c != 0) {
            c = mem.u8(ss, s++);
            --count;
        }
        if (c != 0)
            break;
    }
    mem.set_ptr(ss, bp, {});
    return argc;
}

void dos_startup(core::DosMemory& mem, const StartupLayout& L = kStartXp01,
                 const std::vector<std::string>& args = {})
{
    const std::uint16_t ds = core::ghidra_seg(L.dgroup);
    auto o_ = [&](std::uint16_t xp01) { return static_cast<std::uint16_t>(xp01 + L.off); };
    const char* const kProgramPath = L.path;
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
    mem.set16(ds, o_(0x6B), kEnvSeg);
    mem.set16(ds, o_(0x85), core::DosMcb::kTopSeg);
    mem.set16(ds, o_(0x75), 0xFFFF);
    {
        std::uint16_t len = 0, count = 0;
        for (const char* v : kEnv) {
            len = static_cast<std::uint16_t>(len + std::char_traits<char>::length(v) + 1);
            ++count;
        }
        mem.set16(ds, o_(0x69), static_cast<std::uint16_t>(len + 1));
        mem.set16(ds, o_(0x6D), static_cast<std::uint16_t>((count * 4 + 0x10) & 0xFFF0));
    }
    // orig: 1000:007B…00BF – stack segment (+ load segment), _stklen (≥ 100h) paragraphs + 1
    // (XP00 also SP/16): heap start = arena end, program block shrunk to it (4Ah).
    const auto ss = core::ghidra_seg(L.ss);
    std::uint16_t top = 0;
    {
        std::uint16_t stklen = mem.u16(ds, L.stklen);
        if (stklen < 0x100) {
            stklen = 0x100;
            mem.set16(ds, L.stklen, stklen);
        }
        top = static_cast<std::uint16_t>(ss + L.sp_paras + (stklen >> 4) + 1);
        mem.set16(ds, o_(0x7D), top);
        mem.set16(ds, o_(0x81), top);
        core::DosMcb(mem).reset(static_cast<std::uint16_t>(top - core::kPspSeg), L.name);
    }
    // Command tail in the PSP (DOSBox-X: count, characters, 0Dh), then argv as __setargv builds
    // it on the stack, SP = (top − SS)·16 (XP01 without arguments: 3031:1FF8 → 3031:2000).
    const std::string tail = command_tail(args);
    mem.set8(core::kPspSeg, 0x80, static_cast<std::uint8_t>(tail.size()));
    for (std::size_t i = 0; i < tail.size(); ++i)
        mem.set8(core::kPspSeg, static_cast<std::uint16_t>(0x81 + i), static_cast<std::uint8_t>(tail[i]));
    mem.set8(core::kPspSeg, static_cast<std::uint16_t>(0x81 + tail.size()), 0x0D);
    std::uint16_t table = 0;
    const std::uint16_t argc =
        setargv(mem, ss, static_cast<std::uint16_t>((top - ss) << 4), kProgramPath, tail, &table);
    mem.set16(ds, o_(0x5F), argc);
    mem.set_ptr(ds, o_(0x61), {table, ss});
    mem.set16(ds, o_(0x6F), core::kPspSeg);
    mem.set8(ds, o_(0x71), 5);
    mem.set8(ds, o_(0x72), 0);
    // XP00 1000:01C2…026C: CPU check of the start-up, DS:0096 = max(result, image value); in
    // DOSBox-X 0Ah (bswap works in real mode: 486 or later).
    if (L.cpu)
        mem.set16(ds, L.cpu, 0x000A);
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
        mem.set8(ds, static_cast<std::uint16_t>(L.conio + i), kVideo[i]);
    mem.set16(ds, static_cast<std::uint16_t>(L.conio + 0x0B), 0xB800);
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

// PSMCFG4.DAT is written by the sound setup (PSMCFG4.EXE), it is not in BIFI.PAK. The system
// start only compares the first 16h bytes with DS:`magic` (XP01 04A2, XP00 028C); the rest is
// the card configuration (here the values seen with a SB16 stereo: music 388h, digital 220h,
// card type 4).
void ensure_psmcfg(core::Machine& m, core::Vfs& vfs, std::uint16_t dgroup, std::uint16_t magic)
{
    if (vfs.exists("PSMCFG4.DAT"))
        return;
    std::vector<std::uint8_t> cfg(0x24, 0);
    const std::uint16_t ds = core::ghidra_seg(dgroup);
    for (std::uint16_t i = 0; i < 0x16; ++i)
        cfg[i] = m.mem.u8(ds, static_cast<std::uint16_t>(magic + i));
    const std::uint16_t card[7] = {0x0001, 0x0388, 0x0001, 0x0220, 0x0028, 0x0001, 0x0004};
    for (int i = 0; i < 7; ++i) {
        cfg[0x16 + 2 * i] = static_cast<std::uint8_t>(card[i]);
        cfg[0x17 + 2 * i] = static_cast<std::uint8_t>(card[i] >> 8);
    }
    vfs.write("PSMCFG4.DAT", cfg);
}

// Option --card and the port's sound settings (not original behaviour): card type (word +22h,
// XP01 DS:1D22), music (+16h) and digital sound (+1Ah) of PSMCFG4.DAT replaced for this run;
// the file itself stays as it is.
void apply_card(core::Vfs& vfs, const RunOptions& opt)
{
    if (opt.card < 0 && opt.music < 0 && opt.digital < 0)
        return;
    auto cfg = vfs.read("PSMCFG4.DAT");
    if (!cfg || cfg->size() < 0x24)
        return;
    auto set = [&](std::size_t o, int v) {
        if (v >= 0) {
            (*cfg)[o] = static_cast<std::uint8_t>(v);
            (*cfg)[o + 1] = 0;
        }
    };
    set(0x22, opt.card);
    set(0x16, opt.music);
    set(0x1A, opt.digital);
    vfs.overlay("PSMCFG4.DAT", std::move(*cfg));
}

// orig: 1000:047D _setenvp (XP01; XP00 the same, environ DS:0071) – environ = mem_alloc(env
// size, Turbo C DS:006D/0079) (the first request: sets up the heap), pointers to the
// variables, NULL at the end.
template <class X>
void setenvp(core::Machine& m, X& x, const StartupLayout& L)
{
    const FarPtr env = x.mem_alloc(x.ds.u16(static_cast<std::uint16_t>(0x6D + L.off)));
    if (env.null())
        throw std::runtime_error("_setenvp: kein Speicher");
    x.ds.set_ptr(static_cast<std::uint16_t>(0x65 + L.off), env);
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

// Text byte of the game (code page 437) as UTF-8 for messages; controls as '|'.
std::string cp437_utf8(std::uint8_t c)
{
    switch (c) {
    case 0x81: return "ü";
    case 0x84: return "ä";
    case 0x8E: return "Ä";
    case 0x94: return "ö";
    case 0x99: return "Ö";
    case 0x9A: return "Ü";
    case 0xE1: return "ß";
    default: break;
    }
    if (c < 0x20)
        return "|";
    if (c >= 0x80)
        return "?";
    return std::string(1, static_cast<char>(c));
}

// Option texts of the open dialog menu (development aid): menu DS:058A (menu_add_option
// 1D22:048B): +0 lines, +0Ch far option number per line, +14h far text per line (wrapped
// options span several lines with the same number).
std::vector<std::string> menu_texts(Program& x)
{
    std::vector<std::string> out;
    const FarPtr num = x.ds.ptr(0x596);
    const FarPtr lines = x.ds.ptr(0x59E);
    for (int i = 0; i < static_cast<std::int16_t>(x.ds.u16(0x58A)) && i < 50; ++i) {
        const std::uint16_t n = x.w(num, 2 * i);
        if (n == 0 || n > 50)
            continue;
        if (out.size() < n)
            out.resize(n);
        FarPtr t = x.ptr(lines, 4 * i);
        if (!out[n - 1].empty())
            out[n - 1] += ' ';
        for (int k = 0; k < 300 && !t.null(); ++k) {
            const std::uint8_t c = x.b(t);
            t.off = static_cast<std::uint16_t>(t.off + 1);
            if (c == 0)
                break;
            out[n - 1] += cp437_utf8(c);
        }
    }
    return out;
}

// Platform side of either program: virtual timer, sound card, mouse/keyboard from the host
// (and the input script), frame output at the retrace waits, time for busy waits.
// `debug` (optional) runs four times per virtual second in the watchdog.
// `cursor`: DGROUP offset of the game's cursor position x, y (for the script's moveto).
// `xp01_idle` (XP01 only): the game takes input (for the script's wait).
void connect_platform(core::Machine& m, Program& x, const RunOptions& opt, std::uint16_t cursor,
                      std::function<void()> debug = {}, std::function<bool()> xp01_idle = {})
{
    x.pit = &m.pit;
    x.hw_card_detect = [&opt]() -> std::uint16_t { return opt.sound ? 0 : 0xFFFF; };
    x.hw_opl_write = [&m](std::uint16_t port, std::uint8_t reg, std::uint8_t val) { m.opl_write(port, reg, val); };
    if (opt.sound) { // emulated SB16 (220h, IRQ 7, DMA 1) for the digital output (DMA module 3)
        m.enable_hw();
        x.attach_pchw(&m.hw);
    }
    x.mouse.present = true;
    struct State {
        bool shift = false;
        double fx = 0, fy = 0;
        std::size_t script_pos = 0;
        std::uint64_t dbg_next = 0;
        bool moveto = false;
        int to_x = 0, to_y = 0;
        int tol_x = 0, tol_y = 0; // accepted distance from the target (click: inside the zone)
        int click = 0;           // script click: 1 = moving, 2 = button 0 down until click_up
        std::uint64_t click_up = 0;
        double delay = 0;        // seconds added to all script times by waits
        bool waiting = false;    // script "wait" in progress
        double wait_t = 0;       // its script time
        std::uint64_t stable = 0; // PIT time since which the game takes input (0 = not)
    };
    auto st = std::make_shared<State>();
    using Cmd = ScriptedInput::Cmd;
    // the game's acceleration makes the cursor oscillate around a single pixel: a click only
    // needs the cursor inside the zone (half size − 2 around the centre)
    auto start_click = [st](int tx, int ty, int w, int h) {
        st->moveto = true;
        st->click = 1;
        st->to_x = tx;
        st->to_y = ty;
        st->tol_x = std::max(0, w / 2 - 2);
        st->tol_y = std::max(0, h / 2 - 2);
    };
    // first active zone with this code in the game's list (head DS:0496, +0 next, +4 bit 0
    // active, +8/+A x/y, +C/+E width/height, +10h code)
    auto find_zone = [&x](int code) {
        FarPtr p = x.ds.ptr(x.in_ds(0x0496));
        for (int n = 0; !p.null() && n < 1000; ++n, p = x.ptr(p, 0))
            if ((code < 0 || x.w(p, 0x10) == code) && (x.w(p, 4) & 1))
                return p;
        return FarPtr{};
    };
    auto next_event = [&m, &x, &opt, st, start_click, find_zone, xp01_idle](core::InputEvent& ev) {
        // a script wait, or a click of the script still running: later script events wait
        // (not a plain moveto, which may oscillate around its pixel without end)
        if (st->waiting || st->click != 0)
            return m.poll_input(ev);
        if (st->script_pos < opt.script.size() &&
            static_cast<double>(m.pit.elapsed()) >= (opt.script[st->script_pos].t + st->delay) * core::kPitHz) {
            const auto& s = opt.script[st->script_pos++];
            switch (s.cmd) {
            case Cmd::Event:
                ev = s.ev;
                return true;
            case Cmd::MoveTo:
                st->moveto = true;
                st->to_x = s.ev.a;
                st->to_y = s.ev.b;
                st->tol_x = st->tol_y = 0;
                break;
            case Cmd::Click: {
                int code = s.arg;
                if (code >= 0x10000) { // inventory item: its slot (DS:1664… sorted, DS:1663
                    // first visible, 8 slots from zone 11Eh), scrolling with 115h/116h first
                    const int item = code & 0xFFFF;
                    int idx = -1;
                    for (int i = 0; i < x.ds.u8(0x1662) && i < 48 && idx < 0; ++i)
                        if (x.ds.u8(static_cast<std::uint16_t>(0x1664 + i)) == item)
                            idx = i;
                    if (idx < 0) {
                        std::fprintf(stderr, "Eingabeskript %.2f s: Gegenstand %X fehlt\n", s.t, item);
                        return false;
                    }
                    const int first = x.ds.u8(0x1663);
                    if (idx < first || idx >= first + 8) {
                        code = idx < first ? 0x115 : 0x116;
                        --st->script_pos; // the item click again after scrolling
                    } else {
                        code = 0x11E + idx - first;
                    }
                }
                const FarPtr p = find_zone(code);
                if (p.null()) {
                    std::fprintf(stderr, "Eingabeskript %.2f s: keine aktive Zone %X\n", s.t, code);
                    return false;
                }
                start_click(static_cast<std::int16_t>(x.w(p, 8) + (x.w(p, 0x0C) >> 1)),
                            static_cast<std::int16_t>(x.w(p, 0x0A) + (x.w(p, 0x0E) >> 1)), x.w(p, 0x0C), x.w(p, 0x0E));
                break;
            }
            case Cmd::Zones: {
                std::fprintf(stderr, "Zonen bei %.2f s (Skript %.2f s; Code x y b h):",
                             static_cast<double>(m.pit.elapsed()) / core::kPitHz, s.t);
                FarPtr p = x.ds.ptr(x.in_ds(0x0496));
                for (int n = 0; !p.null() && n < 1000; ++n, p = x.ptr(p, 0))
                    if (x.w(p, 4) & 1)
                        std::fprintf(stderr, " %X:%d,%d,%d,%d", x.w(p, 0x10), static_cast<std::int16_t>(x.w(p, 8)),
                                     static_cast<std::int16_t>(x.w(p, 0x0A)), x.w(p, 0x0C), x.w(p, 0x0E));
                std::fprintf(stderr, "\n");
                return false;
            }
            case Cmd::Shot:
                if (opt.on_shot) {
                    auto f = std::make_unique<core::Frame>();
                    const auto v = m.vga();
                    std::copy_n(v.begin(), f->vga.size(), f->vga.begin());
                    f->dac = x.dac;
                    f->number = 0;
                    opt.on_shot(*f, s.text);
                }
                return false;
            case Cmd::Peek:
                if (!s.text.empty()) {
                    const auto c = s.text.find(':');
                    const auto seg = core::ghidra_seg(static_cast<std::uint16_t>(std::stoul(s.text.substr(0, c), nullptr, 16)));
                    auto off = static_cast<std::uint16_t>(std::stoul(s.text.substr(c + 1), nullptr, 16));
                    std::fprintf(stderr, "peek %.2f s: %s =", s.t, s.text.c_str());
                    for (int i = 0; i < s.arg && i < 4096; ++i, ++off)
                        std::fprintf(stderr, " %02X", x.mem.u8(seg, off));
                    std::fprintf(stderr, "\n");
                } else {
                    std::fprintf(stderr, "peek %.2f s: DS:%04X = %04X\n", s.t, s.arg,
                                 x.ds.u16(static_cast<std::uint16_t>(s.arg)));
                }
                return false;
            case Cmd::Wait:
                if (!xp01_idle) {
                    std::fprintf(stderr, "Eingabeskript %.2f s: wait nur in XP01\n", s.t);
                    return false;
                }
                st->waiting = true;
                st->wait_t = s.t;
                st->stable = 0;
                return false;
            case Cmd::Choose: {
                // dialog menu (dlg_input 180C:0F22): zone 200h, line height DS:0594, option
                // number per line in the word table at DS:0596, DS:058A lines
                const FarPtr z = find_zone(0x200);
                const auto h = static_cast<std::int16_t>(x.ds.u16(0x594));
                const FarPtr tab = x.ds.ptr(0x596);
                const int lines = static_cast<std::int16_t>(x.ds.u16(0x58A));
                int want = s.arg;
                if (!s.text.empty()) { // option whose text contains s.text
                    const auto texts = menu_texts(x);
                    want = -1;
                    for (std::size_t i = 0; i < texts.size() && want < 0; ++i)
                        if (texts[i].find(s.text) != std::string::npos)
                            want = static_cast<int>(i) + 1;
                }
                int line = -1;
                for (int i = 0; !z.null() && h > 0 && i < lines && line < 0; ++i)
                    if (x.w(tab, 2 * i) == want)
                        line = i;
                if (line < 0) {
                    std::fprintf(stderr, "Eingabeskript %.2f s: keine Menüoption %d %s\n", s.t, s.arg, s.text.c_str());
                    return false;
                }
                start_click(static_cast<std::int16_t>(x.w(z, 8) + (x.w(z, 0x0C) >> 1)),
                            static_cast<std::int16_t>(x.w(z, 0x0A)) + line * h + h / 2, x.w(z, 0x0C), h);
                break;
            }
            }
            ev = {core::InputEvent::Type::MouseMove, 0, 0};
            return true;
        }
        return m.poll_input(ev);
    };
    auto pump = [&m, &x, st, next_event, cursor, xp01_idle] {
        if (st->waiting && !st->moveto && st->click == 0) {
            const auto now = m.pit.elapsed();
            const double secs = static_cast<double>(now) / core::kPitHz;
            if (!xp01_idle())
                st->stable = 0;
            else if (st->stable == 0)
                st->stable = now;
            const bool timeout = secs - (st->wait_t + st->delay) > 600;
            if (timeout || std::getenv("BIFI_DBG_WAIT"))
                std::fprintf(stderr, "wait %.2f s%s: 1E1A=%X 2D3A=%X 2D46=%X 1E64=%X 1796=%X 057C=%X 057E=%X 0582=%X\n",
                             st->wait_t, timeout ? " nach 600 s abgebrochen" : "", x.ds.u16(0x1E1A),
                             x.ds.u16(0x2D3A), x.ds.u16(0x2D46), x.ds.u16(0x1E64), x.ds.u16(0x1796),
                             x.ds.u16(0x057C), x.ds.u16(0x057E), x.ds.u16(0x0582));
            if (timeout || (st->stable != 0 && now - st->stable >= static_cast<std::uint64_t>(0.25 * core::kPitHz))) {
                st->waiting = false;
                st->delay = secs - st->wait_t;
                const std::uint16_t s0 = x.ds.u16(0x1E1A);
                if (s0 == 1 || s0 == 5) { // dialog menu: options as numbered in the table DS:0596
                    std::fprintf(stderr, "wait %.2f s: bei %.2f s Menü, Optionen", st->wait_t, secs);
                    const FarPtr tab = x.ds.ptr(0x596);
                    for (int i = 0; i < static_cast<std::int16_t>(x.ds.u16(0x58A)) && i < 50; ++i)
                        if (x.w(tab, 2 * i) != 0)
                            std::fprintf(stderr, " %d", x.w(tab, 2 * i));
                    std::fprintf(stderr, "\n");
                    int i = 0;
                    for (const auto& o : menu_texts(x))
                        std::fprintf(stderr, "  %d: %s\n", ++i, o.c_str());
                } else {
                    std::fprintf(stderr, "wait %.2f s: bei %.2f s frei (Raum %d), Inventar", st->wait_t, secs,
                                 x.ds.u16(0x200E));
                    for (int i = 0; i < x.ds.u8(0x1662) && i < 48; ++i) // DS:1662 count, items from 1664
                        std::fprintf(stderr, " %X", x.ds.u8(static_cast<std::uint16_t>(0x1664 + i)));
                    std::fprintf(stderr, "\n");
                }
            }
        }
        // moveto (not original): as dbx.py, step = clamp(2·distance, ±40) mickeys, next step only
        // after the game has fetched the last one (INT 33h/0Bh resets the counters).
        if (st->moveto && x.mouse.mx == 0 && x.mouse.my == 0) {
            const int dx = st->to_x - static_cast<std::int16_t>(x.ds.u16(cursor));
            const int dy = st->to_y - static_cast<std::int16_t>(x.ds.u16(static_cast<std::uint16_t>(cursor + 2)));
            auto step = [](int d) { return static_cast<std::int16_t>(std::clamp(d * 2, -40, 40)); };
            if (std::abs(dx) <= st->tol_x && std::abs(dy) <= st->tol_y) {
                st->moveto = false;
                if (st->click == 1) { // hold 0.1 s like the recorded scripts
                    x.mouse.buttons |= 1;
                    st->click = 2;
                    st->click_up = m.pit.elapsed() + static_cast<std::uint64_t>(0.1 * core::kPitHz);
                }
            } else {
                x.mouse.mx = step(dx);
                x.mouse.my = step(dy);
            }
        }
        if (st->click == 2 && m.pit.elapsed() >= st->click_up) {
            x.mouse.buttons &= static_cast<std::uint16_t>(~1u);
            st->click = 0;
        }
        core::InputEvent ev;
        while (next_event(ev)) {
            switch (ev.type) {
            case core::InputEvent::Type::MouseMove: {
                // DOSBox-X src/ints/mouse.cpp Mouse_CursorMoved: |rel| > 1 → × senv, with the
                // default sensitivity 50 (INT 33h/1Ah, reset): senv = 50²/3600 + 1/3; mickey
                // ratio 8:16 → 1 mickey per pixel in both axes; the fraction accumulates.
                constexpr double kSenv = 50.0 * 50.0 / 3600.0 + 1.0 / 3.0;
                auto senv = [](int r) { return std::abs(r) > 1 ? kSenv : 1.0; };
                st->fx += ev.a * senv(ev.a);
                st->fy += ev.b * senv(ev.b);
                const auto ix = static_cast<int>(std::trunc(st->fx)), iy = static_cast<int>(std::trunc(st->fy));
                st->fx -= ix;
                st->fy -= iy;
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
                    st->shift = ev.b != 0;
                if (code & 0xE000)
                    x.kbd_irq(0xE0, 0);
                const auto make = static_cast<std::uint8_t>(ev.b ? sc : (sc | 0x80));
                x.kbd_irq(make, ev.b ? bios_word(sc, st->shift) : 0);
                break;
            }
            }
        }
    };
    // The retrace runs at the VGA's 70.086 Hz in virtual time, not at the frame rate: frames
    // are published at the frame boundaries crossed on the way (docs/modules/settings.md).
    x.hw_vretrace = [&m, &x, pump] {
        m.dac = x.dac;
        m.wait_vretrace();
        pump();
    };
    x.hw_watchdog = [&m, &x, pump, st, debug] {
        if (debug && m.pit.elapsed() >= st->dbg_next) {
            st->dbg_next = m.pit.elapsed() + core::kPitHz / 4;
            debug();
        }
        m.dac = x.dac; // a frame boundary may be crossed inside
        m.spend_cpu();
        pump();
    };
    x.hw_spin = x.hw_watchdog;
    // orig: XP01 2B72:020E / XP00 19D4:01E0 video_set_mode13 – INT 10h AX=0013h: the BIOS loads
    // its default DAC and clears video memory; the old mode (DOSBox: text mode 3) is returned.
    x.hw_set_mode13 = [&m, &x]() -> std::uint16_t {
        x.dac = core::vga_default_dac();
        std::fill(m.vga().begin(), m.vga().end(), std::uint8_t{0});
        return 3;
    };
}

// Development aid: 1 MiB of the DOS memory to the file named by BIFI_DUMP_SYSINIT.
void dump_after_start(const Program& x)
{
    if (const char* path = std::getenv("BIFI_DUMP_SYSINIT")) {
        if (std::FILE* f = std::fopen(path, "wb")) {
            std::fwrite(x.mem.span_linear(0, 0x100000).data(), 1, 0x100000, f);
            std::fclose(f);
        }
    }
}

} // namespace

std::vector<ScriptedInput> parse_input_script(const std::string& text)
{
    std::vector<ScriptedInput> out;
    std::istringstream in(text);
    std::string line;
    int n = 0;
    using T = core::InputEvent::Type;
    using C = ScriptedInput::Cmd;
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
        auto add = [&out, t](double dt, core::InputEvent ev, C cmd = C::Event, int arg = 0, std::string text = {}) {
            ScriptedInput e;
            e.t = t + dt;
            e.ev = ev;
            e.cmd = cmd;
            e.arg = arg;
            e.text = std::move(text);
            out.push_back(std::move(e));
        };
        if (what == "move" && ls >> a >> b) {
            add(0, {T::MouseMove, a, b});
        } else if (what == "moveto" && ls >> a >> b) {
            add(0, {T::MouseMove, a, b}, C::MoveTo);
        } else if (what == "zones") {
            add(0, {}, C::Zones);
        } else if (std::string f; what == "shot" && ls >> f) {
            add(0, {}, C::Shot, 0, f);
        } else if (std::string adr; what == "peek" && ls >> adr) {
            // OFF (DS word) or SSSS:OOOO [N] (Ghidra address, N bytes, default 16)
            if (const auto c = adr.find(':'); c != std::string::npos) {
                int n = 16;
                ls >> std::dec >> n;
                add(0, {}, C::Peek, n, adr);
            } else {
                add(0, {}, C::Peek, static_cast<int>(std::stoul(adr, nullptr, 16)));
            }
        } else if (what == "wait") {
            add(0, {}, C::Wait);
        } else if (std::string z; what == "click" && ls >> z) {
            // hex zone code, or iN = inventory item N (hex)
            const bool item = z[0] == 'i';
            add(0, {}, C::Click, static_cast<int>(std::stoul(z.substr(item ? 1 : 0), nullptr, 16)) | (item ? 0x10000 : 0));
        } else if (std::string arg; what == "choose" && ls >> std::ws && std::getline(ls, arg) && !arg.empty()) {
            // a number, or a text fragment of the option (rest of the line)
            arg.erase(arg.find_last_not_of(" \t\r") + 1);
            const bool num = arg.find_first_not_of("0123456789 ") == std::string::npos;
            if (num)
                add(0, {}, C::Choose, std::stoi(arg));
            else
                add(0, {}, C::Choose, 0, arg);
        } else if ((what == "down" || what == "up") && ls >> a) {
            add(0, {T::MouseButton, a, what == "down"});
        } else if (what == "key" && ls >> std::hex >> a) {
            add(0, {T::Key, a, 1});
            add(0.05, {T::Key, a, 0});
        } else if ((what == "keydown" || what == "keyup") && ls >> std::hex >> a) {
            add(0, {T::Key, a, what == "keydown"});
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
    dos_startup(m.mem, kStartXp01, opt.args);
    ensure_psmcfg(m, vfs, kStartXp01.dgroup, 0x04A2);
    apply_card(vfs, opt);
    core::Dos dos(m.mem, vfs);
    Xp01 x(m.mem, &dos);
    setenvp(m, x, kStartXp01);
    std::function<void()> debug;
    if (std::getenv("BIFI_DBG_MOUSE")) // development aid: cursor (DS:0486/0488), verb/mode/object 1, hit zone (DS:049A)
        debug = [&m, &x] {
            std::fprintf(stderr, "t=%.3f pos=%d,%d verb=%X mode=%X obj=%X zone=%04X:%04X player=%X\n",
                         static_cast<double>(m.pit.elapsed()) / core::kPitHz,
                         static_cast<std::int16_t>(x.ds.u16(0x486)), static_cast<std::int16_t>(x.ds.u16(0x488)),
                         x.ds.u16(0x2D38), x.ds.u16(0x2D3A), x.ds.u16(0x2D3C), x.ds.u16(0x49C), x.ds.u16(0x49A), x.ds.u16(0x1ED8));
        };
    // script "wait" (not original): the game takes input – a dialog menu is open (slot 0 state
    // DS:1E1A = 1/5, docs/modules/dialog.md), or free play: no action running (mode DS:2D3A ≤ 1,
    // panel not locked: DS:2D46 bit 1, docs/modules/verbs.md), dialog slot 0 free or paused
    // (DS:1E1A 0/2 – the original takes clicks while paused, seen 2026-12-01);
    // slot 1 carries background talk, dlg_say_slot1, that may never end), the player figure
    // on a node (DS:1796 ≠ −1, walk.md), the panel enabled, not dimmed, not hidden
    // (DS:057C/057E/0582, panel.md)
    auto idle = [&x] {
        const std::uint16_t s0 = x.ds.u16(0x1E1A);
        if (s0 == 1 || s0 == 5)
            return true;
        return x.ds.u16(0x2D3A) <= 1 && !(x.ds.u16(0x2D46) & 2) && (s0 == 0 || s0 == 2) &&
               x.ds.u16(0x1796) != 0xFFFF && x.ds.u16(0x057C) != 0 && x.ds.u16(0x057E) == 0 &&
               x.ds.u16(0x0582) == 0;
    };
    connect_platform(m, x, opt, 0x0486, debug, idle); // cursor DS:0486/0488
    x.lenient_unported = opt.lenient;
    x.on_unported = opt.on_unported;
    // Development aid: frame-by-frame comparison with a recording of the original
    // (tools/dbx/framelog.py, docs/TESTING.md).
    std::unique_ptr<FrameReplay> replay;
    if (const char* path = std::getenv("BIFI_FRAMELOG")) {
        replay = std::make_unique<FrameReplay>(path);
        x.replay = replay.get();
    }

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
    dump_after_start(x);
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

namespace bifi::engine {

// XP00 loaded like DOS does (start state as in DOSBox-X), xp00_main 105C:0008 (system start,
// intro, menu, jukebox); result = errorlevel. BIFI_DUMP_SYSINIT: only the system start, memory
// dumped, errorlevel 255.
int run_xp00_dev(core::Machine& m, core::Vfs& vfs, const RunOptions& opt)
{
    auto exe = vfs.read("XP00.EXE");
    if (!exe)
        throw std::runtime_error("XP00.EXE fehlt in BIFI.PAK");
    m.mem.load_program(data::unpack_game_exe(*exe));
    dos_startup(m.mem, kStartXp00, opt.args);
    ensure_psmcfg(m, vfs, kStartXp00.dgroup, 0x028C);
    apply_card(vfs, opt);
    core::Dos dos(m.mem, vfs);
    Xp00 x(m.mem, &dos);
    setenvp(m, x, kStartXp00);
    connect_platform(m, x, opt, 0x0270); // cursor DS:0270/0272 (1888:0C89)
    if (std::getenv("BIFI_DUMP_SYSINIT")) {
        x.sys_start();
        dump_after_start(x);
        return 255;
    }
    const int level = x.xp00_main() & 0xFF;
    m.hw.pic.on_irq = {}; // the Xp00 object ends here
    return level;
}

// BIFI.BAT: XP00; errorlevel ≥ 1 ends, otherwise XP01 from xp01_main (options menu first, as
// seen in DOSBox-X 2026-12-01, re/private/obs/trans1) with fresh memory and the same
// arguments. XP00 has shut timer, input and sound driver down (Program::sys_shutdown); the
// timer core starts again with XP01's timer_init (VirtualPit::init).
int run_bifi_bat(core::Machine& m, core::Vfs& vfs, const RunOptions& opt)
{
    const int level = run_xp00_dev(m, vfs, opt);
    if (level >= 1)
        return level;
    m.mem.clear();
    m.pit.set_bios_ticks(m.pit.bios_ticks()); // the BIOS clock 0040:006C runs on under DOS
    RunOptions xp01 = opt;
    xp01.room = 0;
    // The input script continues in virtual time (the PIT keeps counting): XP01 only gets the
    // events XP00 has not consumed yet.
    std::erase_if(xp01.script, [&m](const ScriptedInput& e) {
        return e.t * core::kPitHz <= static_cast<double>(m.pit.elapsed());
    });
    run_room_dev(m, vfs, xp01);
    return 0;
}

} // namespace bifi::engine
