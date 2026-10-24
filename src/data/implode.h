// Bi-Fi 2 source port – PKZIP "Implode" (method 6) decoder.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>

#include "data/bytes.h"

namespace bifi::data {

// Decode an imploded entry. `flags` is the general purpose flag word of the local
// header: bit 1 = 8K dictionary (else 4K), bit 2 = three Shannon-Fano trees (with
// literal tree, minimum match 3) else two (raw literals, minimum match 2).
// Verified against all imploded entries of BIFI.PAK, which only use flags 0
// (docs/formats/pak.md); the other variants follow the PKWARE APPNOTE.
std::vector<std::uint8_t> explode(Bytes in, std::uint16_t flags, std::size_t unpacked_size);

} // namespace bifi::data
