// SPDX-License-Identifier: GPL-2.0-or-later
// Usage: safety_test <engine> <sample executable>
#include <windows.h>

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "exesqueeze/safety.h"

namespace fs = std::filesystem;
using namespace exesqueeze;

static int failures = 0;

static void Check(const char *what, bool ok) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}

static void Expect(const char *what, const Result &r, Status wanted) {
    std::printf("%s %-44s %s\n", r.status == wanted ? "PASS" : "FAIL", what, ToString(r.status));
    if (r.status != wanted) {
        ++failures;
        std::printf("%s\n", r.log.c_str());
    }
}

static std::string Bytes(const fs::path &p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

static void Write(const fs::path &p, const std::string &data) {
    std::ofstream(p, std::ios::binary) << data;
}

// Appends a dummy certificate table and points the security directory at it
static std::string FakeSign(std::string exe) {
    auto u32 = [&](size_t at) {
        unsigned v = 0;
        for (int i = 0; i < 4; ++i) v |= unsigned((unsigned char) exe[at + i]) << (8 * i);
        return v;
    };
    auto put = [&](size_t at, unsigned v) {
        for (int i = 0; i < 4; ++i) exe[at + i] = char(v >> (8 * i));
    };
    exe.resize((exe.size() + 7) / 8 * 8, '\0');
    const size_t opt = u32(0x3C) + 24;
    const bool x64 = (unsigned char) exe[opt + 1] == 2;
    const size_t dir = opt + (x64 ? 112 : 96) + 4 * 8;
    put(dir, unsigned(exe.size()));
    put(dir + 4, 16);
    exe += std::string("\x10\0\0\0\0\x02\x02\0FAKECERT", 16);
    return exe;
}

static int CountTemp(const fs::path &dir) {
    int n = 0;
    for (const auto &e : fs::directory_iterator(dir)) n += e.path().extension() == ".tmp";
    return n;
}

int wmain(int argc, wchar_t **argv) {
    SetConsoleOutputCP(CP_UTF8);  // so the non-ASCII paths below print correctly
    if (argc != 3) return 2;
    const Engine engine{fs::path(argv[1])};
    const fs::path dir = fs::temp_directory_path() / u8"exesqueeze safety é";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const std::string original = Bytes(argv[2]);
    const fs::path app = dir / "app.exe";
    Write(app, original);

    PeInfo pe;
    Expect("check target", CheckTarget(app, pe), Status::Ok);
    Check("sample is an unsigned PE", pe.isPe && !pe.isSigned);

    const fs::path copy = dir / "copy.exe", back = dir / "back.exe";
    Expect("compress to a new file", CompressToFile(engine, app, copy), Status::Ok);
    Check("source untouched", Bytes(app) == original);
    Check("output is smaller", fs::file_size(copy) < original.size());
    Expect("never overwrite an output", CompressToFile(engine, app, copy), Status::OutputExists);
    Expect("decompress to a new file", DecompressToFile(engine, copy, back), Status::Ok);
    // UPX does not promise identical bytes (docs/ENGINE.md), only the same size here
    Check("restored file has the original size", fs::file_size(back) == original.size());
    Expect("unpacked input", DecompressToFile(engine, app, dir / "no.exe"), Status::NotPacked);
    Check("no output on failure", !fs::exists(dir / "no.exe") && CountTemp(dir) == 0);
    fs::remove(copy);
    fs::remove(back);

    SafeResult r = CompressInPlace(engine, app);
    Expect("compress in place", r, Status::Ok);
    Check("backup holds the original", Bytes(r.backupPath) == original);
    Check("file is smaller", fs::file_size(app) < original.size());

    const std::string packed = Bytes(app);
    Expect("compress twice", CompressInPlace(engine, app), Status::AlreadyPacked);
    Check("file unchanged after refusal", Bytes(app) == packed);

    r = DecompressInPlace(engine, app);
    Expect("decompress in place", r, Status::Ok);
    Check("earlier backup is not overwritten",
          r.backupPath == dir / "app.exe.1.bak" && Bytes(dir / "app.exe.bak") == original);

    SafeOptions noBackup;
    noBackup.backup = false;
    const fs::path second = dir / "second.exe";
    Write(second, original);
    r = CompressInPlace(engine, second, noBackup);
    Expect("compress without backup", r, Status::Ok);
    Check("no backup written", r.backupPath.empty() && !fs::exists(dir / "second.exe.bak"));

    const fs::path ro = dir / "readonly.exe";
    Write(ro, original);
    SetFileAttributesW(ro.c_str(), FILE_ATTRIBUTE_READONLY);
    Expect("read-only file", CompressInPlace(engine, ro), Status::ReadOnly);
    Check("read-only file unchanged", Bytes(ro) == original);
    SetFileAttributesW(ro.c_str(), FILE_ATTRIBUTE_NORMAL);

    const HANDLE lock = CreateFileW(ro.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                    OPEN_EXISTING, 0, nullptr);
    Expect("locked file", CompressInPlace(engine, ro), Status::Locked);
    CloseHandle(lock);

    const fs::path link = dir / "link.exe";
    if (CreateHardLinkW(link.c_str(), ro.c_str(), nullptr)) {
        Expect("hard link", CompressInPlace(engine, ro), Status::Unsupported);
        fs::remove(link);
    }

    const fs::path sig = dir / "signed.exe";
    const std::string signedBytes = FakeSign(original);
    Write(sig, signedBytes);
    Check("signature detected", ReadPeInfo(sig).isSigned);
    Expect("signed file needs consent", CompressInPlace(engine, sig), Status::SignedFile);
    Check("signed file unchanged", Bytes(sig) == signedBytes);
    SafeOptions consent;
    consent.allowSigned = true;
    r = CompressInPlace(engine, sig, consent);
    Expect("signed file with consent", r, Status::Ok);
    Check("signed original kept in backup", Bytes(r.backupPath) == signedBytes);

    // Hostile inputs: truncated or corrupted headers
    const fs::path bad = dir / "bad.exe";
    for (size_t size : {size_t(0), size_t(1), size_t(64), size_t(200), original.size() / 2}) {
        const std::string cut = original.substr(0, size);
        Write(bad, cut);
        const SafeResult b = CompressInPlace(engine, bad);
        Check("truncated file is refused and unchanged", !b.Succeeded() && Bytes(bad) == cut);
    }
    std::string wild = original;
    wild.replace(0x3C, 4, "\xff\xff\xff\xff");
    Write(bad, wild);
    Expect("wild header offset", CompressInPlace(engine, bad), Status::Unsupported);

    std::atomic<bool> stop{true};
    Callbacks cancelled;
    cancelled.cancel = &stop;
    Write(bad, original);
    Expect("cancel", CompressInPlace(engine, bad, {}, cancelled), Status::Cancelled);
    Check("unchanged after cancel", Bytes(bad) == original);

    Check("no temporary file left", CountTemp(dir) == 0);
    fs::remove_all(dir);
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
