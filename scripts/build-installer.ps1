param([string]$PublishDir)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not $PublishDir) { $PublishDir = Join-Path $root 'build\ui\x64\Release' }
$PublishDir = [IO.Path]::GetFullPath($PublishDir)
if (-not (Test-Path (Join-Path $PublishDir 'ExeSqueeze.exe'))) {
    throw "Publish output not found: $PublishDir"
}
$makensis = "${env:ProgramFiles(x86)}\NSIS\makensis.exe"
if (-not (Test-Path $makensis)) { $makensis = 'makensis.exe' }
if (-not (Get-Command $makensis -ErrorAction SilentlyContinue)) { throw 'NSIS makensis not found.' }

Push-Location (Join-Path $root 'installer')
try {
    & $makensis "/DPUBLISH_DIR=$PublishDir" "/DASSETS_DIR=$((Join-Path $root 'assets'))" "/DSOURCE_ROOT=$root" 'setup.nsi'
    if ($LASTEXITCODE -ne 0) { throw "NSIS compilation failed ($LASTEXITCODE)" }
}
finally { Pop-Location }
