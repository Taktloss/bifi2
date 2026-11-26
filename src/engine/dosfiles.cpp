// Bi-Fi 2 source port – DOS file wrappers (XP01 2FF3/3017, XP00 1CEC/1D03), see dosfiles.h.
// Comments name the XP01 offsets; XP00 = XP01 − 2 for the code-segment variables.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/dosfiles.h"

#include <stdexcept>

namespace bifi::engine {

core::Regs DosFiles::call21(core::Regs r)
{
    if (!dos_)
        throw std::logic_error("DOS services not available");
    dos_->int21(r);
    return r;
}

// The error routine is called through CS:0125; only the default (2FF3:0127) is ported: it
// stores -code and the INT 21h/59h information in CS:011D..0122 and returns AX = -code.
std::uint16_t DosFiles::error(std::uint16_t code)
{
    if (mem_.u16(seg(), lay_.err_ptr) != lay_.err_default)
        throw std::logic_error("unported DOS error handler installed"); // UNVERIFIED path
    auto ax = static_cast<std::uint16_t>(-code);
    const std::uint16_t rec = lay_.err_record;
    mem_.set16(seg(), rec, ax);
    core::Regs r;
    r.ax = 0x5900;
    r = call21(r);
    mem_.set16(seg(), static_cast<std::uint16_t>(rec + 2), r.ax);
    mem_.set8(seg(), static_cast<std::uint16_t>(rec + 5), static_cast<std::uint8_t>(r.bx >> 8));
    mem_.set8(seg(), static_cast<std::uint16_t>(rec + 4), static_cast<std::uint8_t>(r.cx >> 8));
    return ax;
}

// Remember a handle in the first free byte of the table (handles fit in a byte).
void DosFiles::remember(std::uint16_t h)
{
    for (std::uint16_t i = 0; i < 0x14; ++i)
        if (mem_.u8(seg(), static_cast<std::uint16_t>(lay_.handles + i)) == 0) {
            mem_.set8(seg(), static_cast<std::uint16_t>(lay_.handles + i), static_cast<std::uint8_t>(h));
            return;
        }
}

// orig: XP01 2FF3:0005 / XP00 1CEC:0003 dos_open(name, mode)
std::int16_t DosFiles::open(FarPtr name, std::uint8_t mode)
{
    core::Regs r;
    r.ax = static_cast<std::uint16_t>(0x3D00 | mode);
    r.ds = name.seg;
    r.dx = name.off;
    r = call21(r);
    if (r.cf)
        return static_cast<std::int16_t>(error(r.ax));
    remember(r.ax);
    return static_cast<std::int16_t>(r.ax);
}

// orig: XP01 2FF3:003A / XP00 1CEC:0038 dos_create(name, attr)
std::int16_t DosFiles::create(FarPtr name, std::uint8_t attr)
{
    core::Regs r;
    r.ax = 0x3C00;
    r.cx = attr;
    r.ds = name.seg;
    r.dx = name.off;
    r = call21(r);
    if (r.cf)
        return static_cast<std::int16_t>(error(r.ax));
    remember(r.ax);
    return static_cast<std::int16_t>(r.ax);
}

// orig: XP01 2FF3:0071 / XP00 1CEC:006F dos_close(handle) – removes the handle from the table, then closes.
std::int16_t DosFiles::close(std::uint16_t handle)
{
    for (std::uint16_t i = 0; i < 0x14; ++i)
        if (mem_.u8(seg(), static_cast<std::uint16_t>(lay_.handles + i)) == static_cast<std::uint8_t>(handle)) {
            mem_.set8(seg(), static_cast<std::uint16_t>(lay_.handles + i), 0);
            break;
        }
    core::Regs r;
    r.ax = static_cast<std::uint16_t>(0x3E00 | (handle & 0xFF)); // "mov bx, ax; mov ah, 3Eh"
    r.bx = handle;
    r = call21(r);
    if (r.cf)
        return static_cast<std::int16_t>(error(r.ax));
    return static_cast<std::int16_t>(r.ax); // AX unchanged by a successful close
}

// orig: XP01 2FF3:009F / XP00 1CEC:009D dos_read(handle, buf, n) – bytes read or -error.
std::int16_t DosFiles::read(std::uint16_t handle, FarPtr buf, std::uint16_t n)
{
    core::Regs r;
    r.ax = 0x3F00;
    r.bx = handle;
    r.cx = n;
    r.ds = buf.seg;
    r.dx = buf.off;
    r = call21(r);
    if (r.cf)
        return static_cast<std::int16_t>(error(r.ax));
    return static_cast<std::int16_t>(r.ax);
}

// orig: XP01 2FF3:00BE / XP00 1CEC:00BC dos_write(handle, buf, n) – n = 0 returns 0 without calling DOS.
std::int16_t DosFiles::write(std::uint16_t handle, FarPtr buf, std::uint16_t n)
{
    if (n == 0)
        return 0;
    core::Regs r;
    r.ax = 0x4000;
    r.bx = handle;
    r.cx = n;
    r.ds = buf.seg;
    r.dx = buf.off;
    r = call21(r);
    if (r.cf)
        return static_cast<std::int16_t>(error(r.ax));
    return static_cast<std::int16_t>(r.ax);
}

// orig: XP01 2FF3:0150 dos_write_line(handle, s) – s (if not NULL/empty) then CR LF from
// CS:014E. A short first write returns its count; an error in the CR LF write returns twice
// the error value (add ax, cx with cx = ax, as in the original).
std::int16_t DosFiles::write_line(std::uint16_t handle, FarPtr s)
{
    if (lay_.crlf == 0)
        throw std::logic_error("dos_write_line does not exist in this program");
    std::uint16_t first = 0, n = 0;
    if (!s.null()) {
        while (mem_.u8(s.seg, static_cast<std::uint16_t>(s.off + n)))
            ++n; // str_len
        if (n != 0) {
            core::Regs r;
            r.ax = 0x4000;
            r.bx = handle;
            r.cx = n;
            r.ds = s.seg;
            r.dx = s.off;
            r = call21(r);
            if (r.cf)
                return static_cast<std::int16_t>(error(r.ax));
            first = r.ax;
        }
    }
    if (first < n)
        return static_cast<std::int16_t>(first);
    core::Regs r;
    r.ax = 0x4000;
    r.bx = handle;
    r.cx = 2;
    r.ds = seg();
    r.dx = lay_.crlf;
    r = call21(r);
    std::uint16_t cx = first;
    if (r.cf) {
        r.ax = error(r.ax);
        cx = r.ax;
    }
    return static_cast<std::int16_t>(r.ax + cx);
}

// orig: XP01 2FF3:00E1 / XP00 1CEC:00DF dos_close_all
void DosFiles::close_all()
{
    for (std::uint16_t i = 0; i < 0x14; ++i) {
        std::uint8_t h = mem_.u8(seg(), static_cast<std::uint16_t>(lay_.handles + i));
        if (!h)
            continue;
        mem_.set8(seg(), static_cast<std::uint16_t>(lay_.handles + i), 0);
        core::Regs r;
        r.ax = 0x3E00;
        r.bx = h;
        call21(r);
    }
}

// orig: XP01 2FF3:01AA / XP00 1CEC:014C dos_seek(handle, pos) – from the start; -error (sign extended) on error.
std::int32_t DosFiles::seek(std::uint16_t handle, std::int32_t pos)
{
    core::Regs r;
    r.ax = 0x4200;
    r.bx = handle;
    r.cx = static_cast<std::uint16_t>(static_cast<std::uint32_t>(pos) >> 16);
    r.dx = static_cast<std::uint16_t>(pos);
    r = call21(r);
    if (r.cf)
        return static_cast<std::int16_t>(error(r.ax)); // cwd
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(r.dx) << 16 | r.ax);
}

// orig: XP01 3017:0015 / XP00 1D03:0007 dos_file_size(name) – find first (attributes 17h) with a temporary DTA
// on the stack; size or -error. The original's stack frame is replaced by the port's scratch
// area (core::kScratchSeg).
std::int32_t DosFiles::file_size(FarPtr name)
{
    core::Regs r;
    r.ax = 0x2F00;
    r = call21(r);
    FarPtr old{r.bx, r.es};
    FarPtr tmp{0x0100, core::kScratchSeg};
    r = {};
    r.ax = 0x1A00;
    r.ds = tmp.seg;
    r.dx = tmp.off;
    call21(r);
    core::Regs f;
    f.ax = 0x4E00;
    f.cx = 0x17;
    f.ds = name.seg;
    f.dx = name.off;
    f = call21(f);
    r = {};
    r.ax = 0x1A00;
    r.ds = old.seg;
    r.dx = old.off;
    call21(r);
    if (f.cf)
        return -static_cast<std::int32_t>(f.ax);
    return static_cast<std::int32_t>(mem_.u32(tmp.seg, static_cast<std::uint16_t>(tmp.off + 0x1A)));
}

// orig: XP00 1D03:0150 dos_remove(name) – DOS 3Ah (remove directory); on error 3 or 5 DOS 41h
// (delete file). Result 0 or −error code; the error routine is not called.
std::int16_t DosFiles::remove(FarPtr name)
{
    core::Regs r;
    r.ax = 0x3A00;
    r.ds = name.seg;
    r.dx = name.off;
    r = call21(r);
    if (!r.cf)
        return 0;
    if (r.ax != 5 && r.ax != 3)
        return static_cast<std::int16_t>(-r.ax);
    r = core::Regs{};
    r.ax = 0x4100;
    r.ds = name.seg;
    r.dx = name.off;
    r = call21(r);
    return r.cf ? static_cast<std::int16_t>(-r.ax) : 0;
}

} // namespace bifi::engine
