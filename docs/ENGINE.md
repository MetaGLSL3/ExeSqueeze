# Engine design

    ExeSqueeze.exe (UI, Phase 4) -> core library -> pipe -> ExeSqueeze.Engine.exe (UPX)

## What we found in UPX 5.3.1
- Entry point: `main` calls `upx_main` (`src/main.cpp`), which parses options and calls `do_files` (`src/work.cpp`).
- Global state: `opt`, `exit_code`, `progname`, UI counters. `upx_main` resets some of it only.
- Errors: fatal paths call `exit()` or `std::terminate()`; per-file errors are exceptions caught in `do_files`.
- Exit codes: 0 ok, 1 error, 2 warning. Messages contain the exception name.
- The progress bar is only drawn on a terminal.

## Decisions
- One process per operation: no shared state, crashes stay isolated, cancel = kill the process.
- The engine is the upstream CMake target. `main` is renamed by a compile definition; no source file is changed.
- Protocol: UPX command-line arguments in, merged stdout and stderr out, exit code.
- A Windows job object kills the engine if the application exits.

## Progress
- No percentage progress: UPX prints none through a pipe. `Callbacks::progress` is therefore
  time-based, not percentage-based: called once at once (elapsed 0) and roughly every 150 ms
  while the engine runs (`process.cpp`). The UI drives an indeterminate bar from it (optionally
  showing elapsed time), not a percentage. A pseudo console (ConPTY) could recover UPX's own
  progress bar later, but that is extra complexity for a cosmetic gain.

## Unicode and long paths
- `engine.manifest` (the engine) and the new `host.manifest` (any executable that links `core`:
  the test harnesses now, the WinUI app in Phase 4) both declare `activeCodePage=UTF-8` and
  `longPathAware`. UTF-8 as the process code page is what lets non-ASCII file names survive the
  parent (wide `CreateProcessW` command line) to child (`main(argc, char **argv)`) boundary
  intact, since UPX's own entry point only takes narrow strings and we do not patch it.
- `core.cpp` resolves every input and output path to an absolute one (`fs::absolute`) before
  building the command line or touching the filesystem, instead of manually prefixing `\\?\`:
  that keeps `std::filesystem` and UPX's own path handling on the normal code path, which is less
  likely to break than hand-rolled extended-length prefixes.
- **Caveat:** `longPathAware` is necessary but not sufficient. Windows also needs the "Enable
  Win32 long paths" group policy (or registry key) turned on; without it, paths over ~260
  characters still fail regardless of the manifest. We don't enable this ourselves (it is a
  machine-wide, admin-level setting) and don't detect it at runtime; a path that is too long for
  the current machine surfaces as a normal `IoError`/`FileNotFound` from the underlying Win32 call.
- `tests/core_test.cpp` exercises both: non-ASCII file and folder names throughout, and a
  dedicated compress/decompress round trip under a generated path over 260 characters.

## Other limits
- UPX buffers its output, so log lines can arrive only when the operation ends.
- `Inspect` reports the format of packed files only.
- A decompressed PE file is not guaranteed to be byte-identical to the original.
- Errors are recognised from message text: re-run the tests after every UPX update.

## Verification
ExeSqueeze is Windows only.

| Target | Build | Tests |
|---|---|---|
| Windows, MinGW cross build | OK | OK under Wine 9 |
| Windows, MSVC | OK | OK (`core_roundtrip`, `file_safety`, Dec 2026) — rerun after the progress-callback/long-path changes above, not yet covered by this row |
