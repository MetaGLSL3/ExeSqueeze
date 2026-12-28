// SPDX-License-Identifier: GPL-2.0-or-later
#include "FileList.h"

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <system_error>

namespace fs = std::filesystem;

namespace exesqueeze::app {
namespace {

constexpr const wchar_t *kNone = L"\u2014";

bool IsCandidate(const fs::path &file) {
    std::wstring ext = file.extension().wstring();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return ext == L".exe" || ext == L".dll";
}

std::wstring Percent(double value) {
    wchar_t text[32];
    std::swprintf(text, 32, L"%.1f %%", value);
    return text;
}

std::wstring PeFormat(const PeInfo &pe) {
    switch (pe.machine) {
        case 0x014C: return L"PE x86";
        case 0x8664: return L"PE x64";
        case 0xAA64: return L"PE ARM64";
        default: return L"PE";
    }
}

const wchar_t *StatusText(Status status) {
    switch (status) {
        case Status::FileNotFound: return L"StatusNotFound";
        case Status::Unsupported: return L"StatusUnsupported";
        case Status::IoError: return L"StatusReadError";
        case Status::EngineMissing: return L"StatusEngineMissing";
        case Status::ReadOnly: return L"StatusReadOnly";
        case Status::Locked: return L"StatusInUse";
        case Status::AlreadyPacked: return L"StatusAlreadyPacked";
        case Status::NotPacked: return L"StatusNotPacked";
        case Status::NotCompressible: return L"StatusNotCompressible";
        case Status::OutputExists: return L"StatusOutputExists";
        case Status::Cancelled: return L"StatusCancelled";
        case Status::SignedFile: return L"StatusSignedSkipped";
        case Status::VerificationFailed: return L"StatusVerificationFailed";
        default: return L"StatusError";
    }
}

}  // namespace

std::vector<fs::path> ExpandPaths(const std::vector<fs::path> &paths, std::size_t limit) {
    std::vector<fs::path> files;
    for (const auto &path : paths) {
        if (files.size() >= limit) break;
        std::error_code ec;
        if (!fs::is_directory(path, ec)) {
            files.push_back(path);
            continue;
        }
        fs::recursive_directory_iterator it(path, fs::directory_options::skip_permission_denied,
                                            ec);
        for (const fs::recursive_directory_iterator end;
             !ec && it != end && files.size() < limit; it.increment(ec)) {
            std::error_code type;
            if (it->is_regular_file(type) && IsCandidate(it->path())) files.push_back(it->path());
        }
    }
    return files;
}

std::wstring FormatSize(std::uint64_t bytes) {
    if (bytes < 1024) return std::to_wstring(bytes) + L" B";
    static constexpr const wchar_t *units[] = {L"KB", L"MB", L"GB", L"TB"};
    double value = static_cast<double>(bytes) / 1024;
    int unit = 0;
    while (value >= 1024 && unit < 3) {
        value /= 1024;
        ++unit;
    }
    wchar_t text[32];
    std::swprintf(text, 32, L"%.1f %ls", value, units[unit]);
    return text;
}

Row Describe(const Engine &engine, const fs::path &file) {
    Row row{kNone, kNone, kNone, kNone, L"", {}};

    std::error_code ec;
    const auto size = fs::file_size(file, ec);
    if (!ec) row.originalSize = FormatSize(size);

    PeInfo pe;
    const Result check = CheckTarget(file, pe);
    // A read-only or busy file can still be listed with its details
    if (!check.Succeeded() && check.status != Status::ReadOnly && check.status != Status::Locked) {
        row.status = StatusText(check.status);
        return row;
    }
    if (!check.Succeeded()) pe = ReadPeInfo(file);
    if (pe.isPe) row.format = PeFormat(pe);

    FileInfo info;
    const Result inspected = engine.Inspect(file, info);
    if (!inspected.Succeeded()) {
        row.log = inspected.log;
        row.status = StatusText(check.Succeeded() ? inspected.status : check.status);
        return row;
    }
    if (info.packed) {
        row.format = std::wstring(info.format.begin(), info.format.end());  // ASCII from UPX
        row.originalSize = FormatSize(info.unpackedSize);
        row.newSize = FormatSize(info.fileSize);
        row.ratio = Percent(info.ratio);
    }
    if (!check.Succeeded())
        row.status = StatusText(check.status);
    else if (info.packed)
        row.status = L"StatusPacked";
    else
        row.status = pe.isSigned ? L"StatusSigned" : L"StatusReady";
    return row;
}

void Execute(const Engine &engine, Action action, const fs::path &file, const Options &options,
             const std::atomic<bool> *cancel, Row &row) {
    Callbacks callbacks;
    callbacks.cancel = cancel;

    if (action == Action::Test) {
        const Result test = engine.Test(file, callbacks);
        row.log = test.log;
        row.status = test.Succeeded() ? L"StatusTestOk" : StatusText(test.status);
        return;
    }

    const bool compress = action == Action::Compress;
    const bool inPlace = options.outputDir.empty();
    const fs::path target = inPlace ? file : options.outputDir / file.filename();
    SafeResult result;
    if (inPlace)
        result = compress ? CompressInPlace(engine, file, options.safe, callbacks)
                          : DecompressInPlace(engine, file, options.safe, callbacks);
    else
        result = compress ? CompressToFile(engine, file, target, options.safe, callbacks)
                          : DecompressToFile(engine, file, target, options.safe, callbacks);
    row.log = result.log;
    if (!result.Succeeded()) {
        row.status = StatusText(result.status);
        return;
    }

    const std::string log = result.log;
    row = Describe(engine, target);
    row.log = log;
    if (result.status == Status::Warning)
        row.status = compress ? L"StatusCompressedWarning" : L"StatusDecompressedWarning";
    else
        row.status = compress ? L"StatusCompressed" : L"StatusDecompressed";
}

}  // namespace exesqueeze::app
