// SPDX-License-Identifier: GPL-2.0-or-later
#include "process.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace exesqueeze::detail {
namespace {

// Keeps the whole output and reports it line by line
struct Collector {
    std::string &all;
    const std::function<void(const std::string &)> &onLine;
    std::string line;

    void Add(const char *data, size_t size) {
        all.append(data, size);
        for (size_t i = 0; i < size; ++i) {
            if (data[i] == '\n' || data[i] == '\r') Flush();
            else line += data[i];
        }
    }
    void Flush() {
        if (!line.empty() && onLine) onLine(line);
        line.clear();
    }
};

bool IsSet(const std::atomic<bool> *cancel) { return cancel && cancel->load(); }

// Quoting rules of the Microsoft C runtime
std::wstring Quote(const std::wstring &arg) {
    std::wstring out = L"\"";
    size_t slashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') { ++slashes; continue; }
        out.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
        slashes = 0;
        out += c;
    }
    out.append(slashes * 2, L'\\');
    return out + L'"';
}

}  // namespace

ProcessResult Run(const std::filesystem::path &exe, const std::vector<NativeArg> &args,
                  const std::function<void(const std::string &)> &onLine,
                  const std::atomic<bool> *cancel,
                  const std::function<void(std::chrono::milliseconds)> &onProgress) {
    ProcessResult result;
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE readEnd = nullptr, writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &sa, 0)) return result;
    SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);

    // The child inherits the write end of the pipe and nothing else
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<unsigned char> buffer(size);
    auto list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
    InitializeProcThreadAttributeList(list, 1, 0, &size);
    UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &writeEnd,
                              sizeof(writeEnd), nullptr, nullptr);

    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdOutput = writeEnd;
    si.StartupInfo.hStdError = writeEnd;
    si.lpAttributeList = list;

    std::wstring command = Quote(exe.wstring());
    for (const auto &arg : args) command += L' ' + Quote(arg);

    PROCESS_INFORMATION pi{};
    const BOOL created = CreateProcessW(
        exe.c_str(), command.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
        &si.StartupInfo, &pi);
    DeleteProcThreadAttributeList(list);
    CloseHandle(writeEnd);
    if (!created) {
        CloseHandle(readEnd);
        return result;
    }
    result.started = true;

    // The engine dies with the application
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    // Limits for untrusted input: no child processes, bounded memory, no crash dialog
    limits.BasicLimitInformation.LimitFlags =
        JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS |
        JOB_OBJECT_LIMIT_PROCESS_MEMORY | JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION;
    limits.BasicLimitInformation.ActiveProcessLimit = 1;
    limits.ProcessMemoryLimit = static_cast<SIZE_T>(2000) * 1024 * 1024;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
    AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);

    Collector collector{result.output, onLine, {}};
    const auto started = std::chrono::steady_clock::now();
    auto lastReported = started;
    constexpr auto progressInterval = std::chrono::milliseconds(150);
    if (onProgress) onProgress(std::chrono::milliseconds(0));  // report at once: the UI can show it
    char chunk[4096];
    for (;;) {
        if (!result.cancelled && IsSet(cancel)) {
            TerminateProcess(pi.hProcess, 1);
            result.cancelled = true;
        }
        const auto now = std::chrono::steady_clock::now();
        if (onProgress && now - lastReported >= progressInterval) {
            onProgress(std::chrono::duration_cast<std::chrono::milliseconds>(now - started));
            lastReported = now;
        }
        DWORD available = 0, read = 0;
        if (!PeekNamedPipe(readEnd, nullptr, 0, nullptr, &available, nullptr)) break;
        if (available == 0) { Sleep(20); continue; }
        if (!ReadFile(readEnd, chunk, sizeof(chunk), &read, nullptr) || read == 0) break;
        collector.Add(chunk, read);
    }
    collector.Flush();

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    result.exitCode = static_cast<int>(code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(job);
    CloseHandle(readEnd);
    return result;
}

}  // namespace exesqueeze::detail
