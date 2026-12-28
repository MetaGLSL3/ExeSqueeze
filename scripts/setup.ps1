# Installs the development tools with winget. Run from an elevated PowerShell.
$ErrorActionPreference = 'Stop'
$config = Join-Path (Split-Path $PSScriptRoot -Parent) '.vsconfig'

function Install-Package([string]$Id, [string[]]$Extra = @()) {
    Write-Host "==> $Id"
    winget install --id $Id -e --source winget --accept-package-agreements --accept-source-agreements @Extra
    if ($LASTEXITCODE -ne 0) { Write-Warning "$Id returned $LASTEXITCODE (it may already be installed)" }
}

Install-Package 'Git.Git'
Install-Package 'Kitware.CMake'
Install-Package 'NSIS.NSIS'
# Visual Studio 2026 Community, with the Windows SDK pulled in by the workloads
Install-Package 'Microsoft.VisualStudio.Community' @('--override', "--passive --wait --includeRecommended --config `"$config`"")

Write-Host 'Done. If Visual Studio was already installed, import .vsconfig from the Visual Studio Installer.'
Write-Host 'The Windows App SDK is restored per project through NuGet (Phase 4).'
