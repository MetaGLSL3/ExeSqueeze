// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <chrono>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace exesqueeze::detail {

// A command-line argument (UTF-16)
using NativeArg = std::wstring;

struct ProcessResult {
    bool started = false;
    bool cancelled = false;
    int exitCode = -1;
    std::string output;  // stdout and stderr merged
};

ProcessResult Run(const std::filesystem::path &exe, const std::vector<NativeArg> &args,
                  const std::function<void(const std::string &)> &onLine,
                  const std::atomic<bool> *cancel,
                  const std::function<void(std::chrono::milliseconds)> &onProgress = {});

}  // namespace exesqueeze::detail
