// Bi-Fi 2 source port – XP01 modules 2FF3 and 3017 (assembler): DOS file wrappers.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/xp01.h"

#include <stdexcept>

namespace bifi::engine {

namespace {
const std::uint16_t kSeg2FF3 = core::ghidra_seg(0x2FF3);
constexpr std::uint16_t kHandleTable = 0x0108; // 20 bytes, 0 = free
constexpr std::uint16_t kErrHandler = 0x0125;  // near pointer to the error routine
constexpr std::uint16_t kErrDefault = 0x0127;
} // namespace

namespace {
core::Regs call21(core::Dos* dos, core::Regs r)
{
    if (!dos)
        throw std::logic_error("DOS services not available");
    dos->int21(r);
    return r;
}
} // namespace

// The error routine is called through CS:0125; only the default (2FF3:0127) is ported: it
// stores -code and the INT 21h/59h information in CS:011D..0122 and returns AX = -code.
static std::uint16_t dos_error(Xp01& x, std::uint16_t code)
{
    if (x.mem.u16(kSeg2FF3, kErrHandler) != kErrDefault)
        throw std::logic_error("unported DOS error handler installed"); // UNVERIFIED path
    auto ax = static_cast<std::uint16_t>(-code);
    x.mem.set16(kSeg2FF3, 0x011D, ax);
    core::Regs r;
    r.ax = 0x5900;
    r = call21(x.dos, r);
    x.mem.set16(kSeg2FF3, 0x011F, r.ax);
    x.mem.set8(kSeg2FF3, 0x0122, static_cast<std::uint8_t>(r.bx >> 8));
    x.mem.set8(kSeg2FF3, 0x0121, static_cast<std::uint8_t>(r.cx >> 8));
    return ax;
}

// Remember a handle in the first free byte of the table (handles fit in a byte).
static void remember(Xp01& x, std::uint16_t h)
{
    for (std::uint16_t i = 0; i < 0x14; ++i)
        if (x.mem.u8(kSeg2FF3, static_cast<std::uint16_t>(kHandleTable + i)) == 0) {
            x.mem.set8(kSeg2FF3, static_cast<std::uint16_t>(kHandleTable + i), static_cast<std::uint8_t>(h));
            return;
        }
}

// orig: XP01 2FF3:0005 dos_open(name, mode)
std::int16_t Xp01::dos_open(FarPtr name, std::uint8_t mode)
{
    core::Regs r;
    r.ax = static_cast<std::uint16_t>(0x3D00 | mode);
    r.ds = name.seg;
    r.dx = name.off;
    r = call21(dos, r);
    if (r.cf)
        return static_cast<std::int16_t>(dos_error(*this, r.ax));
    remember(*this, r.ax);
    return static_cast<std::int16_t>(r.ax);
}

// orig: XP01 2FF3:003A dos_create(name, attr)
std::int16_t Xp01::dos_create(FarPtr name, std::uint8_t attr)
{
    core::Regs r;
    r.ax = 0x3C00;
    r.cx = attr;
    r.ds = name.seg;
    r.dx = name.off;
    r = call21(dos, r);
    if (r.cf)
        return static_cast<std::int16_t>(dos_error(*this, r.ax));
    remember(*this, r.ax);
    return static_cast<std::int16_t>(r.ax);
}

// orig: XP01 2FF3:0071 dos_close(handle) – removes the handle from the table, then closes.
std::int16_t Xp01::dos_close(std::uint16_t handle)
{
    for (std::uint16_t i = 0; i < 0x14; ++i)
        if (mem.u8(kSeg2FF3, static_cast<std::uint16_t>(kHandleTable + i)) == static_cast<std::uint8_t>(handle)) {
            mem.set8(kSeg2FF3, static_cast<std::uint16_t>(kHandleTable + i), 0);
            break;
        }
    core::Regs r;
    r.ax = static_cast<std::uint16_t>(0x3E00 | (handle & 0xFF)); // "mov bx, ax; mov ah, 3Eh"
    r.bx = handle;
    r = call21(dos, r);
    if (r.cf)
        return static_cast<std::int16_t>(dos_error(*this, r.ax));
    return static_cast<std::int16_t>(r.ax); // AX unchanged by a successful close
}

// orig: XP01 2FF3:009F dos_read(handle, buf, n) – bytes read or -error.
std::int16_t Xp01::dos_read(std::uint16_t handle, FarPtr buf, std::uint16_t n)
{
    core::Regs r;
    r.ax = 0x3F00;
    r.bx = handle;
    r.cx = n;
    r.ds = buf.seg;
    r.dx = buf.off;
    r = call21(dos, r);
    if (r.cf)
        return static_cast<std::int16_t>(dos_error(*this, r.ax));
    return static_cast<std::int16_t>(r.ax);
}

// orig: XP01 2FF3:00BE dos_write(handle, buf, n) – n = 0 returns 0 without calling DOS.
std::int16_t Xp01::dos_write(std::uint16_t handle, FarPtr buf, std::uint16_t n)
{
    if (n == 0)
        return 0;
    core::Regs r;
    r.ax = 0x4000;
    r.bx = handle;
    r.cx = n;
    r.ds = buf.seg;
    r.dx = buf.off;
    r = call21(dos, r);
    if (r.cf)
        return static_cast<std::int16_t>(dos_error(*this, r.ax));
    return static_cast<std::int16_t>(r.ax);
}

// orig: XP01 2FF3:0150 dos_write_line(handle, s) – s (if not NULL/empty) then CR LF from
// CS:014E. A short first write returns its count; an error in the CR LF write returns twice
// the error value (add ax, cx with cx = ax, as in the original).
std::int16_t Xp01::dos_write_line(std::uint16_t handle, FarPtr s)
{
    std::uint16_t first = 0, n = 0;
    if (!s.null()) {
        n = str_len(s);
        if (n != 0) {
            core::Regs r;
            r.ax = 0x4000;
            r.bx = handle;
            r.cx = n;
            r.ds = s.seg;
            r.dx = s.off;
            r = call21(dos, r);
            if (r.cf)
                return static_cast<std::int16_t>(dos_error(*this, r.ax));
            first = r.ax;
        }
    }
    if (first < n)
        return static_cast<std::int16_t>(first);
    core::Regs r;
    r.ax = 0x4000;
    r.bx = handle;
    r.cx = 2;
    r.ds = kSeg2FF3;
    r.dx = 0x014E;
    r = call21(dos, r);
    std::uint16_t cx = first;
    if (r.cf) {
        r.ax = dos_error(*this, r.ax);
        cx = r.ax;
    }
    return static_cast<std::int16_t>(r.ax + cx);
}

// orig: XP01 2FF3:00E1 dos_close_all
void Xp01::dos_close_all()
{
    for (std::uint16_t i = 0; i < 0x14; ++i) {
        std::uint8_t h = mem.u8(kSeg2FF3, static_cast<std::uint16_t>(kHandleTable + i));
        if (!h)
            continue;
        mem.set8(kSeg2FF3, static_cast<std::uint16_t>(kHandleTable + i), 0);
        core::Regs r;
        r.ax = 0x3E00;
        r.bx = h;
        call21(dos, r);
    }
}

// orig: XP01 2FF3:01AA dos_seek(handle, pos) – from the start; -error (sign extended) on error.
std::int32_t Xp01::dos_seek(std::uint16_t handle, std::int32_t pos)
{
    core::Regs r;
    r.ax = 0x4200;
    r.bx = handle;
    r.cx = static_cast<std::uint16_t>(static_cast<std::uint32_t>(pos) >> 16);
    r.dx = static_cast<std::uint16_t>(pos);
    r = call21(dos, r);
    if (r.cf)
        return static_cast<std::int16_t>(dos_error(*this, r.ax)); // cwd
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(r.dx) << 16 | r.ax);
}

// orig: XP01 3017:0015 dos_file_size(name) – find first (attributes 17h) with a temporary DTA
// on the stack; size or -error. The original's stack frame is replaced by the port's scratch
// area (core::kScratchSeg).
std::int32_t Xp01::dos_file_size(FarPtr name)
{
    core::Regs r;
    r.ax = 0x2F00;
    r = call21(dos, r);
    FarPtr old{r.bx, r.es};
    FarPtr tmp{0x0100, core::kScratchSeg}; // :0000.. is the heap head
    r = {};
    r.ax = 0x1A00;
    r.ds = tmp.seg;
    r.dx = tmp.off;
    call21(dos, r);
    core::Regs f;
    f.ax = 0x4E00;
    f.cx = 0x17;
    f.ds = name.seg;
    f.dx = name.off;
    f = call21(dos, f);
    r = {};
    r.ax = 0x1A00;
    r.ds = old.seg;
    r.dx = old.off;
    call21(dos, r);
    if (f.cf)
        return -static_cast<std::int32_t>(f.ax);
    return static_cast<std::int32_t>(d(tmp, 0x1A));
}

} // namespace bifi::engine
