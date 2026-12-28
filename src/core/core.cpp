// SPDX-License-Identifier: GPL-2.0-or-later
#include "exesqueeze/core.h"

#include <algorithm>
#include <regex>
#include <system_error>

#include "process.h"

namespace fs = std::filesystem;

namespace exesqueeze {
namespace {

using detail::NativeArg;

NativeArg Arg(const char *ascii) { return fs::path(ascii).native(); }

bool Has(const std::string &text, const char *needle) {
    return text.find(needle) != std::string::npos;
}

// UPX exit codes: 0 = ok, 1 = error, 2 = warning. Details come from exception names.
Status Classify(const detail::ProcessResult &p) {
    if (!p.started) return Status::EngineMissing;
    if (p.cancelled) return Status::Cancelled;
    if (p.exitCode == 0) return Status::Ok;
    const std::string &out = p.output;
    if (Has(out, "AlreadyPackedException")) return Status::AlreadyPacked;
    if (Has(out, "NotPackedException")) return Status::NotPacked;
    if (Has(out, "NotCompressibleException")) return Status::NotCompressible;
    if (Has(out, "FileNotFoundException")) return Status::FileNotFound;
    if (Has(out, "FileAlreadyExistsException")) return Status::OutputExists;
    if (Has(out, "UnknownExecutableFormatException") || Has(out, "CantPackException") ||
        Has(out, "CantUnpackException") || Has(out, "OverlayException") ||
        Has(out, "too small") || Has(out, "not a regular file"))
        return Status::Unsupported;
    if (Has(out, "IOException")) return Status::IoError;
    if (p.exitCode == 2) return Status::Warning;
    return Status::EngineFailure;
}

// Resolves to an absolute path so long and relative paths survive the trip through the engine's
// own argument parsing and working directory unchanged. Falls back to the input unchanged if the
// absolute form cannot be computed (e.g. no current directory): the later file checks then fail
// with a normal Status rather than throwing.
fs::path Resolved(const fs::path &p) {
    std::error_code ec;
    fs::path abs = fs::absolute(p, ec);
    return ec ? p : abs;
}

detail::ProcessResult Invoke(const fs::path &exe, std::vector<NativeArg> args,
                             const fs::path &input, const Callbacks &cb) {
    // An absolute path, so that no other program of the same name can be picked up
    if (!exe.is_absolute()) return {};
    args.insert(args.begin(), Arg("--no-env"));   // ignore the UPX environment variable
    args.insert(args.begin(), Arg("--no-color"));
    args.push_back(Arg("--"));                    // a file name may start with '-'
    args.push_back(Resolved(input).native());
    return detail::Run(exe, args, cb.log, cb.cancel, cb.progress);
}

Result Transform(const fs::path &exe, std::vector<NativeArg> args, const fs::path &input,
                 const fs::path &output, const Callbacks &cb) {
    std::error_code ec;
    if (!fs::is_regular_file(input, ec)) return {Status::FileNotFound, {}};
    if (fs::exists(output, ec)) return {Status::OutputExists, {}};
    if (cb.cancel && cb.cancel->load()) return {Status::Cancelled, {}};

    args.push_back(Arg("-o"));
    args.push_back(Resolved(output).native());
    const auto p = Invoke(exe, std::move(args), input, cb);
    Result result{Classify(p), p.output};
    if (!result.Succeeded()) fs::remove(output, ec);  // never leave a partial file
    return result;
}

}  // namespace

const char *ToString(Status status) {
    switch (status) {
        case Status::Ok: return "Ok";
        case Status::Warning: return "Warning";
        case Status::FileNotFound: return "FileNotFound";
        case Status::OutputExists: return "OutputExists";
        case Status::AlreadyPacked: return "AlreadyPacked";
        case Status::NotPacked: return "NotPacked";
        case Status::NotCompressible: return "NotCompressible";
        case Status::Unsupported: return "Unsupported";
        case Status::IoError: return "IoError";
        case Status::Cancelled: return "Cancelled";
        case Status::EngineMissing: return "EngineMissing";
        case Status::EngineFailure: return "EngineFailure";
        case Status::ReadOnly: return "ReadOnly";
        case Status::Locked: return "Locked";
        case Status::SignedFile: return "SignedFile";
        case Status::VerificationFailed: return "VerificationFailed";
    }
    return "Unknown";
}

Result Engine::Compress(const fs::path &input, const fs::path &output,
                        const CompressOptions &o, const Callbacks &cb) const {
    std::vector<NativeArg> args;
    const std::string level = "-" + std::to_string(std::clamp(o.level, 1, 9));
    args.push_back(Arg(o.best ? "--best" : level.c_str()));
    if (o.brute) args.push_back(Arg("--brute"));
    if (o.ultraBrute) args.push_back(Arg("--ultra-brute"));
    if (o.lzma) args.push_back(Arg("--lzma"));
    return Transform(exe_, std::move(args), input, output, cb);
}

Result Engine::Decompress(const fs::path &input, const fs::path &output,
                          const Callbacks &cb) const {
    return Transform(exe_, {Arg("-d")}, input, output, cb);
}

Result Engine::Test(const fs::path &input, const Callbacks &cb) const {
    const auto p = Invoke(exe_, {Arg("-t")}, input, cb);
    return {Classify(p), p.output};
}

Result Engine::Inspect(const fs::path &input, FileInfo &info, const Callbacks &cb) const {
    info = {};
    std::error_code ec;
    if (!fs::is_regular_file(input, ec)) return {Status::FileNotFound, {}};
    info.fileSize = fs::file_size(input, ec);
    if (ec) return {Status::IoError, {}};

    const auto p = Invoke(exe_, {Arg("-l")}, input, cb);
    Result result{Classify(p), p.output};
    if (result.status == Status::NotPacked) return {Status::Ok, p.output};
    if (!result.Succeeded()) return result;

    // "   123456 ->     45678   37.00%    win64/pe     name"
    static const std::regex row(R"((\d+)\s*->\s*(\d+)\s+(\d+\.\d+)%\s+(\S+))");
    std::smatch m;
    if (!std::regex_search(p.output, m, row)) return {Status::EngineFailure, p.output};
    info.packed = true;
    info.unpackedSize = std::stoull(m[1]);
    info.ratio = std::stod(m[3]);
    info.format = m[4];
    return result;
}

}  // namespace exesqueeze
