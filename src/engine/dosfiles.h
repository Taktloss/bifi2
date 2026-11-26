// Bi-Fi 2 source port – DOS file wrappers (assembler), XP01 modules 2FF3/3017 and XP00
// 1CEC/1D03: the same code, the variables in the code segment lie 2 bytes lower in XP00
// (docs/modules/xp00.md). State only in the DOS memory image (handle table, error record).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

#include "core/dos.h"
#include "core/dosmem.h"

namespace bifi::engine {

using core::FarPtr;

struct DosFilesLayout {
    std::uint16_t code;         // Ghidra segment of the wrapper module
    std::uint16_t handles;      // CS: 20-byte table of open handles (0 = free)
    std::uint16_t err_ptr;      // CS: near pointer to the error routine
    std::uint16_t err_default;  // its start value (the ported default routine)
    std::uint16_t err_record;   // CS: -code (word), 59h AX (word), CH, BH (bytes)
    std::uint16_t crlf;         // CS: CR LF for dos_write_line (0 = function missing)
};
inline constexpr DosFilesLayout kDosFilesXp01{0x2FF3, 0x0108, 0x0125, 0x0127, 0x011D, 0x014E};
inline constexpr DosFilesLayout kDosFilesXp00{0x1CEC, 0x0106, 0x0123, 0x0125, 0x011B, 0};

class DosFiles {
public:
    DosFiles(core::DosMemory& mem, core::Dos* dos, const DosFilesLayout& layout)
        : mem_(mem), dos_(dos), lay_(layout) {}
    //                                                                     XP01       XP00
    std::int16_t open(FarPtr name, std::uint8_t mode);                  // 2FF3:0005  1CEC:0003
    std::int16_t create(FarPtr name, std::uint8_t attr);                // 2FF3:003A  1CEC:0038
    std::int16_t close(std::uint16_t handle);                           // 2FF3:0071  1CEC:006F
    std::int16_t read(std::uint16_t handle, FarPtr buf, std::uint16_t n);  // 2FF3:009F  1CEC:009D
    std::int16_t write(std::uint16_t handle, FarPtr buf, std::uint16_t n); // 2FF3:00BE  1CEC:00BC
    void close_all();                                                    // 2FF3:00E1  1CEC:00DF
    std::int16_t write_line(std::uint16_t handle, FarPtr s);            // 2FF3:0150  –
    std::int32_t seek(std::uint16_t handle, std::int32_t pos);          // 2FF3:01AA  1CEC:014C
    std::int32_t file_size(FarPtr name);                                // 3017:0015  1D03:0007
    std::int16_t remove(FarPtr name);                                   // –          1D03:0150

private:
    std::uint16_t seg() const { return core::ghidra_seg(lay_.code); }
    core::Regs call21(core::Regs r);
    std::uint16_t error(std::uint16_t code);
    void remember(std::uint16_t h);

    core::DosMemory& mem_;
    core::Dos* dos_;
    DosFilesLayout lay_;
};

} // namespace bifi::engine
