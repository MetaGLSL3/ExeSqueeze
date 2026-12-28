// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace exesqueeze {

enum class Status {
    Ok,
    Warning,          // UPX finished with a warning
    FileNotFound,
    OutputExists,
    AlreadyPacked,
    NotPacked,
    NotCompressible,
    Unsupported,      // format or file that UPX refuses
    IoError,
    Cancelled,
    EngineMissing,
    EngineFailure,    // crash or unknown error
    ReadOnly,
    Locked,           // running or opened by another process
    SignedFile,       // the user must accept losing the signature
    VerificationFailed
};

const char *ToString(Status status);

struct Result {
    Status status = Status::EngineFailure;
    std::string log;  // full engine output, UTF-8
    bool Succeeded() const { return status == Status::Ok || status == Status::Warning; }
};

struct CompressOptions {
    int level = 8;    // 1 to 9
    bool best = false;
    bool brute = false;
    bool ultraBrute = false;
    bool lzma = false;
};

struct FileInfo {
    bool packed = false;
    std::uint64_t fileSize = 0;      // size on disk
    std::uint64_t unpackedSize = 0;  // set only when packed
    double ratio = 0.0;              // percent, set only when packed
    std::string format;              // e.g. "win64/pe", set only when packed
};

struct Callbacks {
    std::function<void(const std::string &line)> log;  // called on the calling thread
    // UPX reports no percentage through the pipe (see docs/ENGINE.md), so this is time-based:
    // called once immediately when the engine starts (elapsed == 0), then roughly every 150 ms
    // while it is still running. Drive an indeterminate progress bar from it, not a percentage.
    std::function<void(std::chrono::milliseconds elapsed)> progress;
    const std::atomic<bool> *cancel = nullptr;
};

// Every call blocks: run it on a worker thread in the UI.
class Engine {
public:
    explicit Engine(std::filesystem::path engineExe) : exe_(std::move(engineExe)) {}

    Result Compress(const std::filesystem::path &input, const std::filesystem::path &output,
                    const CompressOptions &options = {}, const Callbacks &callbacks = {}) const;
    Result Decompress(const std::filesystem::path &input, const std::filesystem::path &output,
                      const Callbacks &callbacks = {}) const;
    Result Test(const std::filesystem::path &input, const Callbacks &callbacks = {}) const;
    Result Inspect(const std::filesystem::path &input, FileInfo &info,
                   const Callbacks &callbacks = {}) const;

private:
    std::filesystem::path exe_;
};

}  // namespace exesqueeze
