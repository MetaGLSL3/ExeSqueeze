# Builds upstream UPX with MSVC and runs a compress / test / decompress round trip.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent

function Invoke-Checked([string]$Exe) {
    & $Exe @args
    if ($LASTEXITCODE -ne 0) { throw "$Exe $args failed ($LASTEXITCODE)" }
}

& "$PSScriptRoot/check-upx.ps1"
Invoke-Checked cmake -S "$root/third_party/upx" -B "$root/build/upx" -A x64
Invoke-Checked cmake --build "$root/build/upx" --config Release --parallel
Invoke-Checked cmake -S "$root/tests/sample" -B "$root/build/sample" -A x64
Invoke-Checked cmake --build "$root/build/sample" --config Release

$upx = "$root/build/upx/Release/upx.exe"
$original = "$root/build/sample/Release/sample.exe"
$copy = "$root/build/sample/roundtrip.exe"
Copy-Item $original $copy -Force

Invoke-Checked $upx --version
Invoke-Checked $upx --best $copy
Invoke-Checked $upx -t $copy
Invoke-Checked $copy
Invoke-Checked $upx -d $copy
Invoke-Checked $copy

# UPX does not guarantee a byte-identical restore of PE files, so report it only
$same = (Get-FileHash $original).Hash -eq (Get-FileHash $copy).Hash
Write-Host "Round trip OK (byte-identical: $same)"
