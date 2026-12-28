// SPDX-License-Identifier: GPL-2.0-or-later
// What the file list shows. No WinRT here.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "exesqueeze/safety.h"

namespace exesqueeze::app {

struct Row {
    std::wstring format;
    std::wstring originalSize;
    std::wstring newSize;
    std::wstring ratio;
    std::wstring status;  // resource key, translated by the UI
    std::string log;      // engine output, UTF-8
};

// Files are kept as given. Folders are searched recursively for .exe and .dll.
std::vector<std::filesystem::path> ExpandPaths(const std::vector<std::filesystem::path> &paths,
                                               std::size_t limit = 10000);

std::wstring FormatSize(std::uint64_t bytes);

// Reads the file and asks the engine about it. Blocks: call from a worker thread.
Row Describe(const Engine &engine, const std::filesystem::path &file);

enum class Action { Compress, Decompress, Test };

struct Options {
    SafeOptions safe;
    std::filesystem::path outputDir;  // empty: replace the source file
};

// Runs one action on one file and updates its row. Blocks: call from a worker thread.
void Execute(const Engine &engine, Action action, const std::filesystem::path &file,
             const Options &options, const std::atomic<bool> *cancel, Row &row);

}  // namespace exesqueeze::app
