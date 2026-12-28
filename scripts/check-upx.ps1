# Fails if UPX is not the pinned, unmodified source tree.
$ErrorActionPreference = 'Stop'
$upx = Join-Path (Split-Path $PSScriptRoot -Parent) 'third_party/upx'
$expected = '19d7042e774bf70860c266a5770dc2f9b6729dac'

if (-not (Test-Path "$upx/vendor/ucl/src")) { throw 'Run: git submodule update --init --recursive' }
$head = git -C $upx rev-parse HEAD
if ($head -ne $expected) { throw "UPX is at $head, expected $expected (v5.3.1)" }
$dirty = git -C $upx status --porcelain --ignore-submodules=none
if ($dirty) { throw "UPX sources are modified:`n$($dirty -join "`n")" }
Write-Host 'UPX v5.3.1: clean'
