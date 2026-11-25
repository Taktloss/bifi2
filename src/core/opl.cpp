// Bi-Fi 2 source port – FM output (Nuked OPL3).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/opl.h"

#include "core/vtime.h"

#include "opl3.h"

namespace bifi::core {

struct OplOut::Chip {
    opl3_chip c;
};

OplOut::OplOut() : chip_(std::make_unique<Chip>()) { reset(); }
OplOut::~OplOut() = default;

void OplOut::reset()
{
    OPL3_Reset(&chip_->c, kRate);
    samples_ = 0;
    held_.clear();
}

namespace {
// First sample index whose time is ≥ tick: ceil(tick · rate / PIT).
std::uint64_t sample_at(std::uint64_t tick) { return (tick * OplOut::kRate + kPitHz - 1) / kPitHz; }
} // namespace

void OplOut::write(std::uint64_t tick, std::uint16_t port, std::uint8_t reg, std::uint8_t val)
{
    const std::uint64_t n = sample_at(tick);
    while (samples_ < n) {
        std::int16_t s[2];
        OPL3_Generate(&chip_->c, s);
        held_.push_back(s[0]);
        held_.push_back(s[1]);
        ++samples_;
    }
    OPL3_WriteReg(&chip_->c, static_cast<std::uint16_t>(((port & 2) ? 0x100 : 0) | reg), val);
}

void OplOut::render_until(std::uint64_t tick, std::vector<std::int16_t>& out)
{
    out.insert(out.end(), held_.begin(), held_.end());
    held_.clear();
    const std::uint64_t n = sample_at(tick);
    while (samples_ < n) {
        std::int16_t s[2];
        OPL3_Generate(&chip_->c, s);
        out.push_back(s[0]);
        out.push_back(s[1]);
        ++samples_;
    }
}

} // namespace bifi::core
