# ExeSqueeze user guide

## Compress files

Drag an executable or folder into ExeSqueeze, select Compress, and confirm
the operation. Signed binaries require an explicit confirmation because
compression invalidates Authenticode signatures.

## Decompress and test

Select one or more UPX-packed files and choose Decompress or Test.
Decompression writes to the selected output location; testing does not execute
the input.

## Options

Choose a compression level, optional brute-force modes and LZMA. Backups are
enabled by default. Output folder and default options can be changed in
Settings.

## Installer

The per-machine installer installs under Program Files, adds Start menu
shortcuts and optionally adds Explorer context-menu entries. Silent install:

```text
ExeSqueeze-1.0.0-Setup.exe /S
```

Silent uninstall:

```text
"%ProgramFiles%\ExeSqueeze\Uninstall.exe" /S
```
