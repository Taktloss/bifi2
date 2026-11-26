// Bi-Fi 2 source port – INT 21h subset on emulated memory and the virtual file system.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/dos.h"

#include <algorithm>

namespace bifi::core {

namespace {
constexpr std::uint16_t kFileNotFound = 2, kPathNotFound = 3, kTooManyFiles = 4, kAccessDenied = 5, kBadHandle = 6,
                        kNoMoreFiles = 18, kInvalidFunction = 1;
}

std::string Dos::read_asciiz(std::uint16_t seg, std::uint16_t off) const
{
    std::string s;
    for (std::uint8_t c; (c = mem_.u8(seg, off)) != 0 && s.size() < 128; ++off)
        s.push_back(static_cast<char>(c));
    return s;
}

Dos::File* Dos::handle(std::uint16_t h)
{
    if (h < 5 || h >= files_.size() || !files_[h].open)
        return nullptr;
    return &files_[h];
}

void Dos::fail(Regs& r, std::uint16_t code)
{
    r.cf = true;
    r.ax = code;
    last_error_ = code;
}

void Dos::int21(Regs& r)
{
    r.cf = false;
    switch (r.ah()) {
    case 0x1A: // set DTA
        dta_ = {r.dx, r.ds};
        return;
    case 0x2F: // get DTA
        r.es = dta_.seg;
        r.bx = dta_.off;
        return;
    case 0x3C:   // create / truncate
    case 0x3D: { // open (AL = access mode)
        std::string path = read_asciiz(r.ds, r.dx);
        bool create = r.ah() == 0x3C;
        auto slot = std::find_if(files_.begin() + 5, files_.end(), [](const File& f) { return !f.open; });
        if (slot == files_.end())
            return fail(r, kTooManyFiles);
        File f;
        f.open = true;
        f.path = path;
        f.writable = create || (r.al() & 3) != 0;
        if (!create) {
            auto data = vfs_.read(path);
            if (!data)
                return fail(r, kFileNotFound);
            f.data = std::move(*data);
        } else {
            f.dirty = true;
        }
        *slot = std::move(f);
        r.ax = static_cast<std::uint16_t>(slot - files_.begin());
        return;
    }
    case 0x3E: { // close
        File* f = handle(r.bx);
        if (!f)
            return fail(r, kBadHandle);
        if (f->dirty)
            vfs_.write(f->path, f->data);
        *f = File{};
        return;
    }
    case 0x3F: { // read CX bytes to DS:DX
        File* f = handle(r.bx);
        if (!f)
            return fail(r, kBadHandle);
        std::uint32_t n = std::min<std::uint32_t>(r.cx, static_cast<std::uint32_t>(f->data.size()) - std::min<std::uint32_t>(f->pos, static_cast<std::uint32_t>(f->data.size())));
        for (std::uint32_t i = 0; i < n; ++i)
            mem_.b(DosMemory::lin(r.ds, r.dx) + i) = f->data[f->pos + i];
        f->pos += n;
        r.ax = static_cast<std::uint16_t>(n);
        return;
    }
    case 0x40: { // write CX bytes from DS:DX (CX = 0 truncates at the position)
        File* f = handle(r.bx);
        if (!f)
            return fail(r, kBadHandle);
        if (!f->writable)
            return fail(r, kAccessDenied);
        if (r.cx == 0) {
            f->data.resize(f->pos);
        } else {
            if (f->data.size() < f->pos + r.cx)
                f->data.resize(f->pos + r.cx);
            for (std::uint32_t i = 0; i < r.cx; ++i)
                f->data[f->pos + i] = mem_.b(DosMemory::lin(r.ds, r.dx) + i);
            f->pos += r.cx;
        }
        f->dirty = true;
        r.ax = r.cx;
        return;
    }
    case 0x42: { // seek: AL = origin, CX:DX = offset
        File* f = handle(r.bx);
        if (!f)
            return fail(r, kBadHandle);
        std::int64_t off = static_cast<std::int32_t>(static_cast<std::uint32_t>(r.cx) << 16 | r.dx);
        std::int64_t base = r.al() == 0 ? 0 : r.al() == 1 ? f->pos : static_cast<std::int64_t>(f->data.size());
        if (r.al() > 2)
            return fail(r, kInvalidFunction);
        std::int64_t np = base + off;
        if (np < 0)
            return fail(r, 0x19); // UNVERIFIED: seek error code
        f->pos = static_cast<std::uint32_t>(np);
        r.ax = static_cast<std::uint16_t>(f->pos);
        r.dx = static_cast<std::uint16_t>(f->pos >> 16);
        return;
    }
    case 0x3A: // remove directory: the virtual file system has none
        return fail(r, kPathNotFound); // UNVERIFIED: code DOS gives for a file name (3 or 5)
    case 0x41: { // delete file
        switch (vfs_.remove(read_asciiz(r.ds, r.dx))) {
        case Vfs::RemoveResult::Removed:
            return;
        case Vfs::RemoveResult::NotFound:
            return fail(r, kFileNotFound);
        case Vfs::RemoveResult::ReadOnly:
            return fail(r, kAccessDenied);
        }
        return;
    }
    case 0x4E: { // find first: exact names only (the game asks for single files)
        std::string path = read_asciiz(r.ds, r.dx);
        auto data = vfs_.read(path);
        if (!data)
            return fail(r, kNoMoreFiles);
        FarPtr d = dta_;
        for (int i = 0; i < 43; ++i)
            mem_.set8(d.seg, static_cast<std::uint16_t>(d.off + i), 0);
        mem_.set8(d.seg, static_cast<std::uint16_t>(d.off + 0x15), 0x20); // attribute: archive
        mem_.set32(d.seg, static_cast<std::uint16_t>(d.off + 0x1A), static_cast<std::uint32_t>(data->size()));
        std::string k = Vfs::key(path);
        auto p = k.rfind('\\');
        std::string name = p == std::string::npos ? k : k.substr(p + 1);
        for (std::size_t i = 0; i < name.size() && i < 12; ++i)
            mem_.set8(d.seg, static_cast<std::uint16_t>(d.off + 0x1E + i), static_cast<std::uint8_t>(name[i]));
        r.ax = 0;
        return;
    }
    case 0x59: // extended error
        r.ax = last_error_;
        r.bx = 0;
        r.cx = 0;
        return;
    default:
        return fail(r, kInvalidFunction);
    }
}

void Dos::close_all()
{
    for (std::uint16_t h = 5; h < files_.size(); ++h) {
        if (files_[h].open && files_[h].dirty)
            vfs_.write(files_[h].path, files_[h].data);
        files_[h] = File{};
    }
}

} // namespace bifi::core
