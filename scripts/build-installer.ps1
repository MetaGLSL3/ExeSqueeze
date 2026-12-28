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

$staging = Join-Path $env:TEMP ("ExeSqueeze-publish-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $staging | Out-Null
Copy-Item (Join-Path $PublishDir '*') $staging -Recurse -Force
Get-ChildItem $staging -Recurse -File |
    Where-Object { $_.Extension -in '.pdb','.exp','.lib','.ilk','.obj','.iobj','.ipdb','.map','.log' } |
    Remove-Item -Force

Push-Location (Join-Path $root 'installer')
try {
    $output = Join-Path $root "build\ExeSqueeze-1.0.0-Setup.exe"
    & $makensis "/DPUBLISH_DIR=$staging" "/DASSETS_DIR=$((Join-Path $root 'assets'))" "/DSOURCE_ROOT=$root" "/DOUTFILE=$output" 'setup.nsi'
    if ($LASTEXITCODE -ne 0) { throw "NSIS compilation failed ($LASTEXITCODE)" }
}
finally {
    Pop-Location
    Remove-Item -Recurse -Force $staging -ErrorAction SilentlyContinue
}
