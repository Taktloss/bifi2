// Bi-Fi 2 source port – RIB decompression and the FGROUP / memory-group containers.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>

#include "data/bytes.h"

namespace bifi::data {

// RIB stream without header: backwards in-place unpacking (docs/formats/rib.md).
// orig: XP01 2E84:0000 rib_unpack
std::vector<std::uint8_t> rib_unpack(Bytes packed, std::size_t unpacked_size);

// Whole file/entry: "RIB\0" + size + data, otherwise returned unchanged.
// orig: XP01 1104:09C0 unpack_in_memory
std::vector<std::uint8_t> rib_unpack_file(Bytes data);

// FGROUP file (docs/formats/fgroup.md). orig: XP01 1104:11A9 fgroup_open, 1104:1556 fgroup_load
class FGroup {
public:
    explicit FGroup(std::vector<std::uint8_t> file);
    std::size_t size() const { return offset_.size(); }
    bool is_null(std::size_t i) const { return size_.at(i) == 0; }
    std::vector<std::uint8_t> get(std::size_t i) const; // unpacked; empty for null entries

private:
    std::vector<std::uint8_t> data_;
    std::vector<std::uint32_t> offset_, size_, unpacked_;
};

// Memory group: uint32 offset[n]; uint32 0; uint32 size[n]; data – offsets relative to the
// group. Entries starting with "NULLPTR" are null. orig: XP01 1104:17A5 memgroup_reloc
std::vector<Bytes> memgroup_entries(Bytes group);

} // namespace bifi::data
