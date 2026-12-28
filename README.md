# ExeSqueeze

A Windows (C++ / WinUI 3) application to compress and decompress executables, built on the UPX source code.

**Status:** Phase 3 (file safety). Phase 4 (WinUI 3 interface) is in progress: files can be compressed, decompressed and tested. Settings are kept in `%LOCALAPPDATA%\ExeSqueeze\settings.ini`.

## Build and test (Windows)

    powershell -ExecutionPolicy Bypass -File scripts\build.ps1

The WinUI 3 app (unpackaged, x64) is built separately with MSBuild:

    powershell -ExecutionPolicy Bypass -File scripts\build-ui.ps1

It produces `build\ui\x64\Release\ExeSqueeze.exe`.

To build the NSIS installer (NSIS 3.x required):

    powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1

The installer is written to `build\ExeSqueeze-1.0.0-Setup.exe`. A
`vc_redist.x64.exe` next to the installer is used automatically when
the Visual C++ runtime must be installed.

See `docs/ENGINE.md` and `docs/SAFETY.md` for the design and its limits.

## Disclaimer
ExeSqueeze is an unofficial project. It is not affiliated with, endorsed by or supported by the UPX authors. "UPX" is used only to identify the software it is built on.

## License
GPL-2.0-or-later. See `LICENSE`, `THIRD_PARTY_NOTICES.md` and `licenses/`.
This program is distributed without any warranty.

## UPX source
Git submodule in `third_party/upx`, pinned to `v5.3.1` (commit `19d7042e774bf70860c266a5770dc2f9b6729dac`). After cloning:

    git submodule update --init --recursive
