# ExeSqueeze test matrix

Run the core suite from a Visual Studio developer environment:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

The suite currently covers:

- core facade round trip and UPX error mapping;
- cancellation and progress callbacks;
- Unicode and long paths;
- in-place and temporary-file safety;
- signed, read-only, locked and truncated/corrupted inputs.

## External UPX comparison

Provide an official UPX executable for the same embedded UPX version:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\compare-official-upx.ps1 `
  -OfficialUpx C:\Tools\upx.exe `
  -Sample build\app\tests\sample\Release\sample.exe
```

The script checks the embedded and official version strings, compresses the
sample with `--best`, and reports/compares exit status and packed size.

## Clean Windows install matrix

Test `ExeSqueeze-1.0.0-Setup.exe` on clean Windows 10 22H2 x64 and Windows
11 23H2+ x64 virtual machines:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\validate-installer.ps1 `
  -Installer C:\Deploy\ExeSqueeze-1.0.0-Setup.exe
```

The script performs silent install, verifies the installed executable and
registry entry, silent-uninstalls, and verifies that the install directory
and registry entry are removed. Run it only in a disposable VM or with
backups; upgrades/downgrades should be tested by installing two releases
sequentially.
