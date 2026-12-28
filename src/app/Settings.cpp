// SPDX-License-Identifier: GPL-2.0-or-later
#include "Settings.h"

#include <fstream>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

namespace exesqueeze::app {
namespace {

int Number(const std::string &value, int max, int fallback) {
    if (value.size() != 1 || value[0] < '0' || value[0] - '0' > max) return fallback;
    return value[0] - '0';
}

}  // namespace

Settings LoadSettings(const fs::path &file) {
    Settings s;
    std::ifstream in(file, std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "theme") s.theme = Number(value, 2, s.theme);
        else if (key == "level") s.level = Number(value, 9, s.level);
        else if (key == "brute") s.brute = value == "1";
        else if (key == "ultraBrute") s.ultraBrute = value == "1";
        else if (key == "lzma") s.lzma = value == "1";
        else if (key == "backup") s.backup = value != "0";
        else if (key == "outputDir") {
            try {
                s.outputDir = fs::path(std::u8string(value.begin(), value.end()));
            } catch (const std::exception &) {  // not valid UTF-8
            }
        }
    }
    return s;
}

bool SaveSettings(const fs::path &file, const Settings &s) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    const std::u8string dir = s.outputDir.u8string();
    out << "theme=" << s.theme << "\nlevel=" << s.level << "\nbrute=" << s.brute
        << "\nultraBrute=" << s.ultraBrute << "\nlzma=" << s.lzma << "\nbackup=" << s.backup
        << "\noutputDir=" << std::string(dir.begin(), dir.end()) << "\n";
    out.flush();
    return out.good();
}

}  // namespace exesqueeze::app
