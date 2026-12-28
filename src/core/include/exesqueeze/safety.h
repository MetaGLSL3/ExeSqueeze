// SPDX-License-Identifier: GPL-2.0-or-later
// Safe in-place operations. The original is replaced only by a verified file.
// Nothing here ever executes a processed file.
#pragma once
#include "exesqueeze/core.h"

namespace exesqueeze {

struct PeInfo {
    bool isPe = false;
    bool isSigned = false;  // embedded Authenticode signature (not catalog signatures)
    std::uint16_t machine = 0;  // COFF machine type, e.g. 0x8664 for x64
};

// Bounds-checked header reading; safe on any input
PeInfo ReadPeInfo(const std::filesystem::path &file);

struct SafeOptions {
    bool backup = true;        // keep the original as <name>.bak
    bool allowSigned = false;  // set only after the user accepted the warning
    CompressOptions compression;
};

struct SafeResult : Result {
    std::filesystem::path backupPath;  // empty when no backup was written
};

// Checks that can be shown to the user before any change. Status::Ok means ready.
Result CheckTarget(const std::filesystem::path &file, PeInfo &pe);

SafeResult CompressInPlace(const Engine &engine, const std::filesystem::path &file,
                           const SafeOptions &options = {}, const Callbacks &callbacks = {});
SafeResult DecompressInPlace(const Engine &engine, const std::filesystem::path &file,
                             const SafeOptions &options = {}, const Callbacks &callbacks = {});

// Same checks and verification, but the result goes to a new file and the input is not modified.
// An existing output is never overwritten. SafeOptions::backup is ignored.
SafeResult CompressToFile(const Engine &engine, const std::filesystem::path &file,
                          const std::filesystem::path &output, const SafeOptions &options = {},
                          const Callbacks &callbacks = {});
SafeResult DecompressToFile(const Engine &engine, const std::filesystem::path &file,
                            const std::filesystem::path &output, const SafeOptions &options = {},
                            const Callbacks &callbacks = {});

}  // namespace exesqueeze
