// Bi-Fi 2 source port – emulated DOS memory.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dosmem.h"

#include <algorithm>
#include <stdexcept>

#include "data/dosexe.h"

namespace bifi::core {

void DosMemory::load_program(const data::DosImage& img)
{
    const std::uint32_t base = lin(kLoadSeg, 0);
    if (base + img.image.size() > 0xA0000)
        throw std::runtime_error("program image does not fit below A000h");
    std::copy(img.image.begin(), img.image.end(), m_.begin() + base);
    for (std::uint32_t r : img.relocations) {
        std::uint32_t a = base + r;
        std::uint16_t v = static_cast<std::uint16_t>(m_[a] | m_[a + 1] << 8);
        v = static_cast<std::uint16_t>(v + kLoadSeg);
        m_[a] = static_cast<std::uint8_t>(v);
        m_[a + 1] = static_cast<std::uint8_t>(v >> 8);
    }
    image_end_seg_ = static_cast<std::uint16_t>(kLoadSeg + (img.image.size() + 15) / 16);
}

} // namespace bifi::core
