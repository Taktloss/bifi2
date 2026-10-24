// Bi-Fi 2 source port – CRC-32 (IEEE 802.3, as used by PKZIP).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "data/bytes.h"

namespace bifi::data {

std::uint32_t crc32(Bytes data, std::uint32_t crc = 0);

} // namespace bifi::data
