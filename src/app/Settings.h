// SPDX-License-Identifier: GPL-2.0-or-later
// User preferences, stored as key=value lines. No WinRT here.
#pragma once
#include <filesystem>

namespace exesqueeze::app {

struct Settings {
    int theme = 0;  // 0 system, 1 light, 2 dark
    int level = 7;  // list index: 0 to 8 are levels 1 to 9, 9 is --best
    bool brute = false;
    bool ultraBrute = false;
    bool lzma = false;
    bool backup = true;
    std::filesystem::path outputDir;  // empty: replace the source file
};

// A missing or damaged file gives the default values
Settings LoadSettings(const std::filesystem::path &file);
bool SaveSettings(const std::filesystem::path &file, const Settings &settings);

}  // namespace exesqueeze::app
