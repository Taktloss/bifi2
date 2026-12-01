// Bi-Fi 2 source port – XP01 module 2975 (assembler, PSM 2.00): linkage of the sound driver
// modules from PSMDRV.DAT, service chain, and the timer driver API they use.
// Doc: docs/modules/sound.md, docs/formats/psmdrv.md. XP00 1AB4 is byte-identical (same offsets,
// segment from ProgramLayout); its timer core 1B07 has the 29C8 entry points at the same offsets.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/program.h"

#include <cstdio>
#include <stdexcept>

namespace bifi::engine {

namespace {
constexpr std::uint16_t kMusStubs = 0x0212;  // stub header MUS 1.00 (stubs from 021C)
constexpr std::uint16_t kNullStub = 0x0110;  // xor ax, ax; cdq; retf
constexpr std::uint16_t kChainEnd = 0x005F;  // retf (end of the service chain)

bool module_is(const core::DosMemory& mem, std::uint16_t seg, const char (&id)[5])
{
    for (int i = 0; i < 4; ++i)
        if (mem.u8(seg, static_cast<std::uint16_t>(i)) != static_cast<std::uint8_t>(id[i]))
            return false;
    return true;
}
} // namespace

// orig: XP01 2975:0060 psm_link_module (near; DS:SI = module, ES:DI = stub header). Checks the
// first 5 header words against the stub header and "NS" at +0Ah; a module not starting on a
// paragraph is moved up (header … "NS", the gap is filled with its length; a leading byte
// 0…0Fh is taken as such a gap), then the stubs become "jmp far" to the entry offsets and the
// import table behind the stubs is copied to the module (+18h + 2·entries). `ds_after` is DS
// on return (the 2975 segment when imports were copied, otherwise the module segment).
bool Program::psm_link_module(FarPtr module, std::uint16_t stubs, std::uint16_t& ds_after)
{
    std::uint16_t ds = module.seg, si = module.off, bx = si;
    ds_after = ds;
    if (bx & 0xF) {
        const std::uint8_t al = mem.u8(ds, si);
        if (al <= 0xF) {
            bx = static_cast<std::uint16_t>(bx + al);
            if (bx & 0xF)
                return false;
            si = bx;
        }
    }
    for (std::uint16_t i = 0; i < 10; i += 2)
        if (mem.u16(ds, static_cast<std::uint16_t>(si + i)) != mem.u16(kSeg2975, static_cast<std::uint16_t>(stubs + i)))
            return false;
    std::uint16_t cx = mem.u16(ds, static_cast<std::uint16_t>(bx + 0x0A));
    si = static_cast<std::uint16_t>(cx + bx);
    if (mem.u16(ds, si) != 0x534E) // "NS"
        return false;
    if (bx != 0) {
        if (bx & 0xF) {
            // std; rep movsb from the last byte of "NS" downwards, then rep stosb of the gap
            ++si;
            const auto d = static_cast<std::uint16_t>(0x10 - (bx & 0xF));
            std::uint16_t di = static_cast<std::uint16_t>(si + d);
            for (std::uint16_t n = static_cast<std::uint16_t>(cx + 2); n != 0; --n) {
                mem.set8(ds, di, mem.u8(ds, si));
                --di;
                --si;
            }
            bx = static_cast<std::uint16_t>(di + 1);
            for (std::uint16_t n = d; n != 0; --n)
                mem.set8(ds, di--, static_cast<std::uint8_t>(d));
        }
        ds = static_cast<std::uint16_t>(ds + (bx >> 4));
        ds_after = ds;
    }
    std::uint16_t di = static_cast<std::uint16_t>(stubs + 10);
    si = 0x18;
    for (cx = mem.u16(ds, 6); cx != 0; --cx) {
        mem.set8(kSeg2975, di, 0xEA);
        mem.set16(kSeg2975, static_cast<std::uint16_t>(di + 1), mem.u16(ds, si));
        mem.set16(kSeg2975, static_cast<std::uint16_t>(di + 3), ds);
        di = static_cast<std::uint16_t>(di + 5);
        si = static_cast<std::uint16_t>(si + 2);
    }
    if ((cx = mem.u16(ds, 8)) != 0) {
        for (std::uint16_t n = static_cast<std::uint16_t>(cx * 2); n != 0; --n) {
            mem.set16(ds, si, mem.u16(kSeg2975, di));
            si = static_cast<std::uint16_t>(si + 2);
            di = static_cast<std::uint16_t>(di + 2);
        }
        ds_after = kSeg2975;
    }
    return true;
}

// orig: XP01 2975:00F6 psm_unlink_stubs (near; ES:DI = stub header) – every stub becomes
// "jmp far 2975:0110" (the original stubs were near jumps; the bytes differ from the image).
void Program::psm_unlink_stubs(std::uint16_t stubs)
{
    std::uint16_t di = static_cast<std::uint16_t>(stubs + 10);
    for (std::uint16_t n = mem.u16(kSeg2975, static_cast<std::uint16_t>(stubs + 6)); n != 0; --n) {
        mem.set8(kSeg2975, di, 0xEA);
        mem.set16(kSeg2975, static_cast<std::uint16_t>(di + 1), kNullStub);
        mem.set16(kSeg2975, static_cast<std::uint16_t>(di + 3), kSeg2975);
        di = static_cast<std::uint16_t>(di + 5);
    }
}

// orig: XP01 2975:0283 psm_mus_init(module, port) – shut down a linked MUS, link the new one
// (CS:0210 = DS after linking, i.e. the 2975 segment), call entry 0 with (module, port);
// on failure unlink again. Returns entry 0's AX (0 = failed).
std::uint16_t Program::psm_mus_init(FarPtr module, std::uint16_t port)
{
    psm_mus_shutdown();
    std::uint16_t ds_after = 0;
    if (!psm_link_module(module, kMusStubs, ds_after))
        return 0;
    mem.set16(kSeg2975, 0x0210, ds_after);
    const auto ax = static_cast<std::uint16_t>(snd_stub(0x021C, {module.off, module.seg, port}));
    if (ax == 0) {
        psm_unlink_stubs(kMusStubs);
        mem.set16(kSeg2975, 0x0210, 0);
    }
    return ax;
}

// orig: XP01 2975:02D4 psm_mus_shutdown – entry 1 of a linked MUS, then unlink.
void Program::psm_mus_shutdown()
{
    if (mem.u16(kSeg2975, 0x0210) == 0)
        return;
    snd_stub(0x0221, {});
    psm_unlink_stubs(kMusStubs);
    mem.set16(kSeg2975, 0x0210, 0);
}

// orig: XP01 1104:084E…0891 / XP00 1076:080C…084F – the shutdown part of fatal_exit (both
// programs identical): timer slot of the input module cleared (29C8:12A8), input_shutdown,
// music stopped (stub 0253), sounds stopped (0436, 1), stub 0163 (SND module), the modules
// DMA/SND/MUS/DTC shut down and unlinked, timer_shutdown (29C8:18FB), all files closed.
// SND (2975:01E5) and DTC (03A9) only act when linked (CS:0120 / CS:0300); the port never
// links them, so linked ones are an error here. The video mode restore (DS:02BE / DS:00A8,
// 3035:0004) has no counterpart in the port.
void Program::sys_shutdown(std::uint16_t input_slot)
{
    if (pit) // timer_slot_clear(slot, NULL); timer_shutdown below stops all slots anyway
        pit->slot_set(input_slot, {}, 0);
    input_shutdown();
    snd_stub(0x0253, {});
    snd_stub(0x0436, {1});
    snd_stub(0x0163, {});
    psm_dma_shutdown();
    if (mem.u16(kSeg2975, 0x0120) != 0 || mem.u16(kSeg2975, 0x0300) != 0)
        throw std::logic_error("sys_shutdown: SND/DTC module linked (not ported)");
    psm_mus_shutdown();
    if (pit)
        pit->shutdown();
    dos_close_all();
}

// orig: XP01 2975:0006 psm_service – BX = 0: node ES:DI (3 words: next node, next handler,
// next segment) with handler DX enters at the head CS:0000; BX = 1: node ES:DI leaves the
// chain; otherwise the message goes to the head handler (ljmp cs:[2]); each handler answers
// or passes it on, the last one (2975:005F) is a bare retf.
void Program::psm_service(DrvRegs& r)
{
    if (r.bx == 0) {
        r.ax = r.di;
        for (std::uint16_t i = 0; i < 6; i += 2)
            mem.set16(r.es, static_cast<std::uint16_t>(r.di + i), mem.u16(kSeg2975, i));
        r.di = static_cast<std::uint16_t>(r.di + 6);
        mem.set16(kSeg2975, 0, r.ax);
        mem.set16(kSeg2975, 2, r.dx);
        mem.set16(kSeg2975, 4, r.es);
        return;
    }
    if (r.bx == 1) {
        std::uint16_t seg = kSeg2975, si = 0;
        for (;;) {
            const std::uint16_t next = mem.u16(seg, si), nseg = mem.u16(seg, static_cast<std::uint16_t>(si + 4));
            if (next == 0)
                return;
            if (next == r.di && nseg == r.es) {
                for (std::uint16_t i = 0; i < 6; i += 2)
                    mem.set16(seg, static_cast<std::uint16_t>(si + i), mem.u16(nseg, static_cast<std::uint16_t>(next + i)));
                return;
            }
            si = next;
            seg = nseg;
        }
    }
    drv_far_call({mem.u16(kSeg2975, 2), mem.u16(kSeg2975, 4)}, r);
}

void Program::drv_far_call(FarPtr fn, DrvRegs& r)
{
    if (fn.seg == kSeg2975 && fn.off == kChainEnd)
        return;
    if (module_is(mem, fn.seg, "MUS\0")) {
        switch (fn.off) {
        case 0x057E: // default callback: retf
            return;
        case 0x0A71:
            mus_timer(fn.seg);
            return;
        case 0x0F21:
            mus_service(fn.seg, r);
            return;
        default:
            break;
        }
    }
    if (module_is(mem, fn.seg, "DMA\0")) {
        switch (dma_off3(fn.seg, fn.off)) { // modules 1/2/4 on module 3's offsets
        case 0x1D2C:
            dma_service(fn.seg, r);
            return;
        case 0x2158: // default end-of-output callback: retf
            return;
        case 0x0A49:
            dma_irq(fn.seg);
            return;
        case 0x27C8:
            dma_music_callback(fn.seg, r);
            return;
        case 0x0D14: case 0x0D19: case 0x0D1E: case 0x0D23: case 0x0D3B:
        case 0x0D40: case 0x0D45: case 0x0D4A: case 0x0D4F:
            dma_isr(fn.seg, fn.off);
            return;
        default:
            break;
        }
    }
    char buf[64];
    std::snprintf(buf, sizeof buf, "driver call %04X:%04X not ported", fn.seg, fn.off);
    throw std::logic_error(buf);
}

std::uint32_t Program::snd_stub(std::uint16_t off, const std::vector<std::uint16_t>& args)
{
    if (mem.u8(kSeg2975, off) != 0xEA)
        return 0;
    const FarPtr fn = mem.ptr(kSeg2975, static_cast<std::uint16_t>(off + 1));
    if (fn.seg == kSeg2975 && fn.off == kNullStub)
        return 0;
    if (module_is(mem, fn.seg, "MUS\0"))
        return mus_entry(fn.seg, fn.off, args);
    if (module_is(mem, fn.seg, "DMA\0"))
        return dma_entry(fn.seg, fn.off, args);
    char buf[64];
    std::snprintf(buf, sizeof buf, "driver entry %04X:%04X not ported", fn.seg, fn.off);
    throw std::logic_error(buf);
}

// orig: XP01 29C8:1958 timer_is_installed – CS:0086 ≠ 0 once timer_init ran. Port: the virtual
// timer is installed with the logic thread (in the tests: the harness stub returns 1).
std::uint16_t Program::timer_is_installed() { return (pit != nullptr || test_stubs) ? 1 : 0; }

// orig: XP01 29C8:184F timer_calibrate – loop passes per 4000h PIT ticks (CPU dependent).
// Port: the value measured in DOSBox-X (docs/modules/sound.md), only stored by the MUS module.
std::uint16_t Program::timer_calibrate() { return 7; }

// orig: XP01 29C8:11BE tdrv_set_stack(ES:BX) – stack for the periodic driver callback.
// Port: callbacks run on the logic thread's stack; only "set" (ES:BX ≠ 0) is passed on.
void Program::tdrv_set_stack(FarPtr stack)
{
    if (hw_tdrv_log) {
        hw_tdrv_log(2, stack, 0);
        return;
    }
    if (pit)
        pit->drv_set_stack(stack.seg != 0 || stack.off != 0);
}

// orig: XP01 29C8:10EE tdrv_set_periodic_stack(ES:BX, AX) – driver callback every AX PIT ticks
// (AX = 0 or no stack: off), see core::VirtualPit::drv_set_periodic. The callback is a far call
// into the module with AL = catch-up counter.
void Program::tdrv_set_periodic_stack(FarPtr cb, std::uint16_t ticks)
{
    if (hw_tdrv_log) {
        hw_tdrv_log(3, cb, ticks);
        return;
    }
    if (!pit)
        return;
    pit->drv_set_periodic([this, cb](std::uint8_t al) {
        DrvRegs r;
        r.ax = al; // cbw
        drv_far_call(cb, r);
    }, ticks);
}

} // namespace bifi::engine
