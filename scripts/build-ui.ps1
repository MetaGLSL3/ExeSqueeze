# Restores the NuGet packages and builds the WinUI 3 app with MSBuild.
param([ValidateSet('Debug', 'Release')][string]$Configuration = 'Release')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' |
    Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found. Run scripts\setup.ps1.' }

# core.lib and the engine, which the app links and ships
& cmake -S $root -B "$root/build/app" -A x64
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)" }
& cmake --build "$root/build/app" --config $Configuration --target core upx --parallel
if ($LASTEXITCODE -ne 0) { throw "CMake build failed ($LASTEXITCODE)" }

& $msbuild "$root\src\app\ExeSqueeze.vcxproj" -restore -m "-p:Configuration=$Configuration" -p:Platform=x64
if ($LASTEXITCODE -ne 0) { throw "MSBuild failed ($LASTEXITCODE)" }
