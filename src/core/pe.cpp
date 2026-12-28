// SPDX-License-Identifier: GPL-2.0-or-later
// Minimal PE header reader. The input is untrusted: every read is checked.
#include <cstdint>
#include <fstream>

#include "exesqueeze/safety.h"

namespace exesqueeze {
namespace {

bool Read(std::ifstream &in, std::uint64_t offset, unsigned bytes, std::uint32_t &value) {
    unsigned char b[4] = {};
    in.clear();
    in.seekg(static_cast<std::streamoff>(offset));
    if (!in.read(reinterpret_cast<char *>(b), bytes)) return false;
    value = 0;
    for (unsigned i = 0; i < bytes; ++i) value |= std::uint32_t(b[i]) << (8 * i);
    return true;
}

}  // namespace

PeInfo ReadPeInfo(const std::filesystem::path &file) {
    PeInfo info;
    std::ifstream in(file, std::ios::binary);
    std::uint32_t mz = 0, pe = 0, signature = 0, optSize = 0, magic = 0, machine = 0;
    if (!Read(in, 0, 2, mz) || mz != 0x5A4D) return info;
    if (!Read(in, 0x3C, 4, pe) || !Read(in, pe, 4, signature) || signature != 0x4550)
        return info;
    const std::uint64_t opt = std::uint64_t(pe) + 24;
    if (!Read(in, std::uint64_t(pe) + 20, 2, optSize) || !Read(in, opt, 2, magic)) return info;
    if (magic != 0x10B && magic != 0x20B) return info;
    info.isPe = true;
    if (Read(in, std::uint64_t(pe) + 4, 2, machine))
        info.machine = static_cast<std::uint16_t>(machine);

    const unsigned countAt = magic == 0x20B ? 108 : 92;
    const unsigned security = countAt + 4 + 4 * 8;  // data directory number 4
    std::uint32_t count = 0, offset = 0, size = 0;
    if (optSize >= security + 8 && Read(in, opt + countAt, 4, count) && count > 4 &&
        Read(in, opt + security, 4, offset) && Read(in, opt + security + 4, 4, size))
        info.isSigned = offset != 0 && size != 0;
    return info;
}

}  // namespace exesqueeze
