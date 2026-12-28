// SPDX-License-Identifier: GPL-2.0-or-later
#include "exesqueeze/safety.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>

namespace fs = std::filesystem;

namespace exesqueeze {
namespace {

struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle() { Close(); }
    void Close() {
        if (value != INVALID_HANDLE_VALUE) CloseHandle(value);
        value = INVALID_HANDLE_VALUE;
    }
};

// Removes the temporary file on every exit path
struct TempFile {
    fs::path path;
    ~TempFile() { DeleteFileW(path.c_str()); }
};

bool Exists(const fs::path &p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool IsSymlink(const fs::path &p, DWORD attributes) {
    if (!(attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    WIN32_FIND_DATAW data{};
    const HANDLE find = FindFirstFileW(p.c_str(), &data);
    if (find == INVALID_HANDLE_VALUE) return true;
    FindClose(find);
    return data.dwReserved0 == IO_REPARSE_TAG_SYMLINK;
}

Status FromError(DWORD error) {
    return error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION ? Status::Locked
                                                                              : Status::IoError;
}

fs::path Sibling(const fs::path &file, const std::wstring &suffix) {
    fs::path p = file;
    p += suffix;
    return p;
}

// Never overwrites an earlier backup: .bak, .1.bak, .2.bak ...
fs::path FreeBackupName(const fs::path &file) {
    fs::path p = Sibling(file, L".bak");
    for (int i = 1; i < 1000 && Exists(p); ++i)
        p = Sibling(file, L"." + std::to_wstring(i) + L".bak");
    return Exists(p) ? fs::path() : p;
}

SafeResult Fail(Status status, std::string log = {}) {
    SafeResult r;
    r.status = status;
    r.log = std::move(log);
    return r;
}

bool Cancelled(const Callbacks &cb) { return cb.cancel && cb.cancel->load(); }

fs::path TempName(const fs::path &target) {
    return Sibling(target, L"." + std::to_wstring(GetCurrentProcessId()) + L"-" +
                               std::to_wstring(GetCurrentThreadId()) + L"-" +
                               std::to_wstring(GetTickCount64()) + L".tmp");
}

// Compresses or decompresses into temp, then checks the result
Result Produce(const Engine &engine, const fs::path &file, const fs::path &temp,
               const SafeOptions &options, const Callbacks &cb, bool compress) {
    const Result work = compress ? engine.Compress(file, temp, options.compression, cb)
                                 : engine.Decompress(file, temp, cb);
    if (!work.Succeeded()) return work;

    FileInfo info;
    bool valid = ReadPeInfo(temp).isPe && engine.Inspect(temp, info, cb).Succeeded() &&
                 info.packed == compress;
    if (valid && compress) valid = engine.Test(temp, cb).Succeeded();
    if (Cancelled(cb)) return {Status::Cancelled, work.log};
    if (!valid) return {Status::VerificationFailed, work.log};
    return work;
}

SafeResult ProcessToFile(const Engine &engine, const fs::path &file, const fs::path &output,
                         const SafeOptions &options, const Callbacks &cb, bool compress) {
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) return Fail(Status::FileNotFound);
    const PeInfo pe = ReadPeInfo(file);
    if (!pe.isPe) return Fail(Status::Unsupported, "not a Windows PE file");
    if (pe.isSigned && !options.allowSigned) return Fail(Status::SignedFile);
    if (Exists(output)) return Fail(Status::OutputExists);

    const TempFile temp{TempName(output)};
    const Result work = Produce(engine, file, temp.path, options, cb, compress);
    if (!work.Succeeded()) return Fail(work.status, work.log);

    // Without the replace flag, a file created in the meantime is kept
    if (!MoveFileW(temp.path.c_str(), output.c_str())) {
        const DWORD error = GetLastError();
        return Fail(error == ERROR_ALREADY_EXISTS ? Status::OutputExists : FromError(error),
                    work.log);
    }
    SafeResult result;
    result.status = work.status;
    result.log = work.log;
    return result;
}

SafeResult Process(const Engine &engine, const fs::path &file, const SafeOptions &options,
                   const Callbacks &cb, bool compress) {
    PeInfo pe;
    const Result check = CheckTarget(file, pe);
    if (!check.Succeeded()) return Fail(check.status);
    if (pe.isSigned && !options.allowSigned) return Fail(Status::SignedFile);

    // Held until the replacement: others may read or rename the file, not write to it
    Handle guard;
    guard.value = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (guard.value == INVALID_HANDLE_VALUE) return Fail(FromError(GetLastError()));

    // Same folder, so that the final replacement stays on one volume
    const TempFile temp{TempName(file)};
    const Result work = Produce(engine, file, temp.path, options, cb, compress);
    if (!work.Succeeded()) return Fail(work.status, work.log);

    fs::path backup;
    if (options.backup) {
        backup = FreeBackupName(file);
        if (backup.empty()) return Fail(Status::IoError, work.log);
    }

    // Atomic swap that keeps the attributes and permissions of the original
    if (!ReplaceFileW(file.c_str(), temp.path.c_str(), backup.empty() ? nullptr : backup.c_str(),
                      0, nullptr, nullptr)) {
        const DWORD error = GetLastError();
        guard.Close();
        // In one failure mode the original is left under the backup name
        if (!backup.empty() && !Exists(file) && Exists(backup))
            MoveFileW(backup.c_str(), file.c_str());
        return Fail(FromError(error), work.log);
    }

    SafeResult result;
    result.status = work.status;
    result.log = work.log;
    result.backupPath = backup;
    return result;
}

}  // namespace

Result CheckTarget(const fs::path &file, PeInfo &pe) {
    pe = {};
    const DWORD attributes = GetFileAttributesW(file.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) return {Status::FileNotFound, {}};
    if (attributes & FILE_ATTRIBUTE_DIRECTORY) return {Status::Unsupported, {}};
    if (IsSymlink(file, attributes)) return {Status::Unsupported, "symbolic link"};
    if (attributes & FILE_ATTRIBUTE_READONLY) return {Status::ReadOnly, {}};

    // Fails on a running program or a file that another process keeps open
    Handle probe;
    probe.value = CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (probe.value == INVALID_HANDLE_VALUE) return {FromError(GetLastError()), {}};
    BY_HANDLE_FILE_INFORMATION data{};
    if (!GetFileInformationByHandle(probe.value, &data)) return {Status::IoError, {}};
    // Replacing one name of a hard link would silently leave the others unchanged
    if (data.nNumberOfLinks > 1) return {Status::Unsupported, "hard link"};
    probe.Close();

    pe = ReadPeInfo(file);
    if (!pe.isPe) return {Status::Unsupported, "not a Windows PE file"};
    return {Status::Ok, {}};
}

SafeResult CompressInPlace(const Engine &engine, const fs::path &file, const SafeOptions &options,
                           const Callbacks &callbacks) {
    return Process(engine, file, options, callbacks, true);
}

SafeResult DecompressInPlace(const Engine &engine, const fs::path &file,
                             const SafeOptions &options, const Callbacks &callbacks) {
    return Process(engine, file, options, callbacks, false);
}

SafeResult CompressToFile(const Engine &engine, const fs::path &file, const fs::path &output,
                          const SafeOptions &options, const Callbacks &callbacks) {
    return ProcessToFile(engine, file, output, options, callbacks, true);
}

SafeResult DecompressToFile(const Engine &engine, const fs::path &file, const fs::path &output,
                            const SafeOptions &options, const Callbacks &callbacks) {
    return ProcessToFile(engine, file, output, options, callbacks, false);
}

}  // namespace exesqueeze
