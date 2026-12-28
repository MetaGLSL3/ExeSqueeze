# Builds the engine and the core library with MSVC, then runs the tests.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent

function Invoke-Checked([string]$Exe) {
    & $Exe @args
    if ($LASTEXITCODE -ne 0) { throw "$Exe $args failed ($LASTEXITCODE)" }
}

& "$PSScriptRoot/check-upx.ps1"
Invoke-Checked cmake -S $root -B "$root/build/app" -A x64
Invoke-Checked cmake --build "$root/build/app" --config Release --parallel
Invoke-Checked ctest --test-dir "$root/build/app" -C Release --output-on-failure
