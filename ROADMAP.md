# ROADMAP: ExeSqueeze (C++ / WinUI 3)

A native Windows app that compresses and decompresses executables, with the **UPX source code built into its core** (no external `upx.exe`).

**Stack:** C++20, C++/WinRT, WinUI 3 (Windows App SDK), MSVC, CMake, NSIS
**Target:** Windows 10 1809+ and Windows 11 (x64 first)
**UI language:** English

---

## Phase 0: Decisions and Licensing

- [x] Choose the app name: `ExeSqueeze` (quick web check only)
- [x] License the whole application under **GPL-2.0-or-later** (required when linking UPX code)
- [x] Read UPX `LICENSE` and `COPYING`, including the special exception for compressed executables
- [x] Check the licenses of all vendored UPX dependencies and list them in `THIRD_PARTY_NOTICES.md`
- [x] State clearly that this is an unofficial GUI, not affiliated with the UPX authors
- [x] Define MVP scope: compress, decompress, test, list

## Phase 1: Environment and Repository

- [x] Install Visual Studio with the C++ desktop and WinUI workloads
- [x] Install the Windows SDK, Windows App SDK, CMake, Git and NSIS 3.x
- [x] Create the Git repository with `.gitignore`, `LICENSE` and `README.md`
- [x] Add UPX as a submodule pinned to a release tag (`v5.3.1`), with its own submodules
- [x] Set up the folder layout:
  - [x] `src/app/` (WinUI 3 front end)
  - [x] `src/core/` (engine wrapper)
  - [x] `third_party/upx/`
  - [x] `assets/`
  - [x] `installer/`
  - [x] `tests/`
- [x] Build upstream UPX unmodified with MSVC to validate the toolchain

## Phase 2: Embed UPX in the Core

UPX is designed as a command-line program, not as a library. This is the riskiest phase.

- [x] Study the UPX entry point, option handling, file processing and error handling
- [x] List global state, `exit()` calls, console output and exceptions that cross the API boundary
- [x] Create the `ExeSqueeze.Engine.exe` target from unmodified UPX sources, with our own entry point
- [x] Never patch UPX sources or stubs (CI checks that the submodule is clean)
- [x] Write a C++ facade:
  - [x] `Compress(input, output, options)`
  - [x] `Decompress(input, output)`
  - [x] `Test(input)`
  - [x] `Inspect(input)` (format, sizes, ratio, packed or not)
- [x] Map UPX errors and warnings to typed results
- [x] Redirect console output to a logging callback
- [x] Add a progress callback (time-based: UPX gives no percentage, see docs/ENGINE.md)
- [x] Reset global state between operations, and serialize calls (assume not thread-safe)
- [x] Connect the facade to the engine process through a pipe; the UI will not link UPX
- [x] Support Unicode and long paths (`host.manifest`/`engine.manifest` opt-ins, `fs::absolute`)
- [x] **Milestone:** a console test harness compresses and restores a sample `.exe`

## Phase 3: File Safety

- [x] Write to a temporary file, verify it, then replace the target atomically
- [x] Create an optional backup (`.bak`), enabled by default
- [x] Warn before modifying signed binaries (compression breaks the Authenticode signature)
- [x] Detect already packed, unsupported, read-only and locked files
- [x] Never execute the processed files
- [x] Treat every input file as untrusted

## Phase 4: WinUI 3 Interface

- [x] Create the unpackaged WinUI 3 project (C++/WinRT)
- [x] Main window with Mica backdrop and custom title bar
- [x] Drag and drop for files and folders
- [x] File picker (correctly initialized with the window handle)
- [x] File list: name, format, original size, new size, ratio, status
- [x] Options panel:
  - [x] Compression level (`-1` to `-9`, `--best`)
  - [x] `--brute` and `--ultra-brute`
  - [x] LZMA toggle
  - [x] Backup and output folder
- [x] Actions: Compress, Decompress, Test, Cancel
- [x] Per-file and global progress bars
- [x] Log panel with copy and export
- [x] Confirmation dialog for signed files (`SignedFile`)
- [x] Settings page (theme, default options)
- [x] About page (app version, UPX version, licenses, source link)
- [x] Light, dark and high-contrast themes
- [x] Keyboard navigation and screen reader labels
- [x] Strings stored in `.resw` files (`en-US`)

## Phase 5: Icon and Visual Assets

- [x] Design an original icon (a box being squeezed by two arrows)
- [x] Create the master file `assets/icon.svg`
- [x] Export `assets/app.ico` with 16, 20, 24, 32, 40, 48, 64, 128 and 256 px
- [x] Check readability at 16 px on light and dark backgrounds
- [x] Embed the icon in the `.exe` through the `.rc` file
- [x] Set the window and taskbar icon
- [x] Create `installer.ico` and `uninstaller.ico`
- [x] Create NSIS bitmaps: header (150x57) and welcome sidebar (164x314)

## Phase 6: NSIS Installer

- [x] Publish a self-contained build (Windows App SDK runtime included)
- [x] Bundle or check the Visual C++ runtime
- [x] Write `installer/setup.nsi` using Modern UI 2
- [x] Set the installer and uninstaller icons and bitmaps
- [x] Pages: welcome, license, components, directory, install, finish
- [x] Per-machine install in `Program Files`
- [x] Start menu shortcut, optional desktop shortcut
- [x] Optional Explorer context menu for `.exe` and `.dll`
- [x] Register in "Installed apps" (name, version, publisher, icon, size)
- [x] Detect a running instance, handle upgrades and downgrades
- [x] Clean uninstall (files, shortcuts, registry keys)
- [x] Silent install and uninstall (`/S`)

## Phase 7: Testing

- [x] Unit tests for the core facade
- [x] Round-trip tests: compress, decompress, compare with the original
- [ ] Compare results with the official UPX build of the same version
- [ ] Test x86 and x64 EXE and DLL files, .NET binaries, corrupted files
- [ ] Test large files, batches, cancellation, Unicode paths
- [ ] Test install, upgrade and uninstall on clean Windows 10 and 11 VMs

## Phase 8: CI and Release

- [x] GitHub Actions: build, test, package the installer
- [x] Do not UPX-compress the app or installer binaries (reduces antivirus false positives)
- [ ] Code-sign the app and the installer
- [x] Publish SHA-256 checksums
- [x] Publish the complete corresponding source for each release
- [x] Write the user guide and `CHANGELOG.md`
- [ ] **Release v1.0.0**

## Backlog (after v1.0)

- [ ] ARM64 build
- [ ] Command-line mode
- [ ] Compression presets
- [ ] Additional UI languages
- [ ] Automatic update check
- [ ] Portable ZIP edition
