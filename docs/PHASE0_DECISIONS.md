# Phase 0: Decisions and Licensing

This is a technical reading of the license files, not legal advice.

## 1. Name
**ExeSqueeze** (proposed, can be changed). "UPX GUI" is already used by existing tools and could suggest an official product.
A quick web search showed no app with this exact name. This is **not** a trademark or domain check.

## 2. License
The application is released under **GPL-2.0-or-later**.

## 3. Special exception for compressed programs
UPX allows free distribution of compressed programs, including proprietary ones, only if UPX and its stubs are **unmodified**. With a modified version, this permission only covers GPL-compatible programs.

Decisions:
- No patches to the UPX sources or stubs.
- Our code wraps UPX from the outside.
- CI checks that the submodule is clean.

Open question: does an unmodified source tree built inside our own program still count as an "unmodified UPX version"? Ask the authors before v1.0 and do not promise users the exception until answered. Draft:

> Hello, we are writing a GPL-2.0-or-later Windows GUI that compiles the unmodified UPX v5.3.1 sources and stubs into its own engine executable, with our own entry point. Does your special exception for compressed executables apply to files produced this way? Thank you.

## 4. GPL and the Windows App SDK
The Windows App SDK is distributed under Microsoft terms. Linking it with GPL code, and shipping both together, may be a license conflict.

Decision:
- `ExeSqueeze.exe` (WinUI 3 UI) does **not** link UPX.
- `ExeSqueeze.Engine.exe` contains UPX, is built from source and does not link the Windows App SDK.
- They communicate through a simple, documented pipe protocol.

UPX remains built into the product, with no external `upx.exe` to download. This lowers the risk but does not guarantee compatibility: confirm it (authors or a lawyer) before release.

## 5. MVP scope
Platform: Windows only.

In scope:
- Compress, decompress, test and list
- Drag and drop, multiple files
- Levels 1 to 9, best, brute, LZMA
- Backup before overwriting (on by default)
- Progress, cancel, log
- English UI, x64 app, NSIS installer

Out of scope for v1.0: ARM64 build, command-line mode, auto-update, other languages, modified stubs, any "protection" or anti-unpacking feature.
