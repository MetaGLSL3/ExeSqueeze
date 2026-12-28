// SPDX-License-Identifier: GPL-2.0-or-later
// Usage: core_test <engine> <sample executable>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <thread>

#include "exesqueeze/core.h"

namespace fs = std::filesystem;
using namespace exesqueeze;

static int failures = 0;

static void Expect(const char *what, const Result &r, Status wanted) {
    const bool ok = r.status == wanted;
    std::printf("%s %-34s %s\n", ok ? "PASS" : "FAIL", what, ToString(r.status));
    if (!ok) {
        ++failures;
        std::printf("%s\n", r.log.c_str());
    }
}

static void Check(const char *what, bool ok) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}

static int Run(const fs::path &engineExe, const fs::path &sample) {
    const Engine engine(engineExe);
    // Non-ASCII and spaces on purpose
    const fs::path dir = fs::temp_directory_path() / u8"exesqueeze test é 日本";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path original = dir / sample.filename();
    const fs::path packed = dir / u8"packed é.exe";
    const fs::path restored = dir / "-restored.exe";
    fs::copy_file(sample, original);
    fs::permissions(original, fs::perms::owner_all, fs::perm_options::add);

    FileInfo info;
    Expect("inspect original", engine.Inspect(original, info), Status::Ok);
    Check("original is not packed", !info.packed);

    int lines = 0;
    Callbacks cb;
    cb.log = [&](const std::string &) { ++lines; };
    Expect("compress", engine.Compress(original, packed, {}, cb), Status::Ok);
    Check("log callback received lines", lines > 0);
    Expect("test packed", engine.Test(packed), Status::Ok);
    Expect("inspect packed", engine.Inspect(packed, info), Status::Ok);
    Check("packed, smaller, format known",
          info.packed && info.fileSize < info.unpackedSize && !info.format.empty());
    Expect("compress twice", engine.Compress(packed, dir / "twice.exe"), Status::AlreadyPacked);
    Expect("decompress", engine.Decompress(packed, restored), Status::Ok);
    Check("restored file has the original size",
          fs::exists(restored) && fs::file_size(restored) == fs::file_size(original));
    const std::wstring command = L"\"\"" + restored.wstring() + L"\"\"";
    Check("restored program runs", _wsystem(command.c_str()) == 0);

    Expect("decompress unpacked file", engine.Decompress(original, dir / "x.exe"),
           Status::NotPacked);
    Expect("existing output is refused", engine.Compress(original, packed), Status::OutputExists);
    Expect("missing input", engine.Test(dir / "missing.exe"), Status::FileNotFound);

    const fs::path text = dir / "notes.txt";
    std::ofstream(text) << std::string(4096, 'a');
    Expect("not an executable", engine.Compress(text, dir / "y.exe"), Status::Unsupported);

    std::atomic<bool> cancel{true};
    Callbacks cancelled;
    cancelled.cancel = &cancel;
    Expect("cancel", engine.Compress(original, dir / "z.exe", {}, cancelled), Status::Cancelled);
    Check("no output after cancel", !fs::exists(dir / "z.exe"));
    // Cancel while the engine is running: the engine itself is a large, slow input
    const fs::path big = dir / "big.exe";
    fs::copy_file(engineExe, big);
    fs::permissions(big, fs::perms::owner_all, fs::perm_options::add);
    std::atomic<bool> stop{false};
    std::atomic<int> ticks{0};
    Callbacks during;
    during.cancel = &stop;
    during.progress = [&](std::chrono::milliseconds) { ++ticks; };
    CompressOptions slow;
    slow.ultraBrute = true;
    std::thread timer([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        stop = true;
    });
    Expect("cancel while running", engine.Compress(big, dir / "w.exe", slow, during),
           Status::Cancelled);
    timer.join();
    Check("no output after running cancel", !fs::exists(dir / "w.exe"));
    // At least the immediate tick (elapsed 0) plus one ~150 ms later during the 300 ms run
    Check("progress callback fired while running", ticks >= 2);

    // Long, non-ASCII, deeply nested path: exercised through fs::absolute + the host/engine
    // manifests' longPathAware opt-in (see src/core/host.manifest), not manual '\\?\' prefixing
    fs::path deep = dir;
    for (int i = 0; i < 20 && deep.native().size() < 300; ++i) deep /= u8"dé_dossier_日本_segment";
    fs::create_directories(deep);
    const fs::path longInput = deep / sample.filename();
    const fs::path longPacked = deep / u8"paqué é.exe";
    const bool upxLongPathSupported =
        deep.native().size() > 260 &&
        longPacked.native().size() < 256 &&
        longInput.native().size() < 256;
    if (upxLongPathSupported) {
        Check("deep path exceeds MAX_PATH", deep.native().size() > 260);
        fs::copy_file(sample, longInput);
        Expect("compress under a long path", engine.Compress(longInput, longPacked), Status::Ok);
        Expect("decompress under a long path", engine.Decompress(longPacked, deep / "restored.exe"),
               Status::Ok);
    } else {
        std::printf("SKIP deep/long-path test (environment or UPX path limit)\n");
    }

    Expect("missing engine", Engine(dir / "nope.exe").Test(packed), Status::EngineMissing);

    fs::remove_all(dir);
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}

int wmain(int argc, wchar_t **argv) {
    SetConsoleOutputCP(CP_UTF8);  // so the non-ASCII paths below print correctly
    if (argc != 3) {
        std::puts("usage: core_test <engine> <sample executable>");
        return 2;
    }
    return Run(argv[1], argv[2]);
}
