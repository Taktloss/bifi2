// Bi-Fi 2 source port – the DOS services the original uses (INT 21h subset), working on the
// emulated memory and the virtual file system. Called by the ported assembler wrappers
// (XP01 2FF3, 3017) with a register set, like the real INT 21h.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/dosmem.h"
#include "core/vfs.h"

namespace bifi::core {

struct Regs {
    std::uint16_t ax = 0, bx = 0, cx = 0, dx = 0, si = 0, di = 0, ds = 0, es = 0;
    bool cf = false;
    std::uint8_t ah() const { return static_cast<std::uint8_t>(ax >> 8); }
    std::uint8_t al() const { return static_cast<std::uint8_t>(ax); }
};

class Dos {
public:
    Dos(DosMemory& mem, Vfs& vfs) : mem_(mem), vfs_(vfs) {}

    // INT 21h: 1Ah set DTA, 2Fh get DTA, 3Ch create, 3Dh open, 3Eh close, 3Fh read, 40h write,
    // 42h seek, 4Eh find first (exact names), 59h extended error. Others: CF = 1, AX = 1.
    void int21(Regs& r);

    void close_all();

private:
    struct File {
        bool open = false;
        std::string path;
        std::vector<std::uint8_t> data;
        std::uint32_t pos = 0;
        bool writable = false, dirty = false;
    };
    std::string read_asciiz(std::uint16_t seg, std::uint16_t off) const;
    File* handle(std::uint16_t h);
    void fail(Regs& r, std::uint16_t code);

    DosMemory& mem_;
    Vfs& vfs_;
    std::vector<File> files_ = std::vector<File>(20); // handles 0..4 = standard devices
    FarPtr dta_{0x80, kPspSeg};
    std::uint16_t last_error_ = 0;
};

} // namespace bifi::core
