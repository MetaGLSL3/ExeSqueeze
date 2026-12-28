$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$stage = Join-Path $env:TEMP ("ExeSqueeze-source-" + [guid]::NewGuid())
$output = Join-Path $root 'build\ExeSqueeze-source.zip'
New-Item -ItemType Directory -Path $stage | Out-Null
try {
    Copy-Item (Join-Path $root '*') $stage -Recurse -Force -Exclude '.git', '.github', 'build'
    Remove-Item (Join-Path $stage '.git') -Recurse -Force -ErrorAction SilentlyContinue
    if (Test-Path (Join-Path $stage 'third_party\upx\.git')) {
        Remove-Item (Join-Path $stage 'third_party\upx\.git') -Force
    }
    New-Item -ItemType Directory -Path (Split-Path $output) -Force | Out-Null
    if (Test-Path $output) { Remove-Item $output -Force }
    Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $output
    Get-Item $output
}
finally { Remove-Item -Recurse -Force $stage -ErrorAction SilentlyContinue }
