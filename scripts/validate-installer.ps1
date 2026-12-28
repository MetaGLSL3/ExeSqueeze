param([Parameter(Mandatory)][string]$Installer)
$ErrorActionPreference = 'Stop'
$Installer = (Resolve-Path $Installer).Path
$installDir = "${env:ProgramFiles}\ExeSqueeze"
$uninstallKey = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\ExeSqueeze'

& $Installer /S
if ($LASTEXITCODE -ne 0) { throw "Silent install failed ($LASTEXITCODE)" }
if (-not (Test-Path (Join-Path $installDir 'ExeSqueeze.exe'))) { throw 'ExeSqueeze.exe not found after install' }
if (-not (Test-Path $uninstallKey)) { throw 'Installed apps registry entry not found' }

$uninstaller = Join-Path $installDir 'Uninstall.exe'
if (-not (Test-Path $uninstaller)) { throw 'Uninstaller not found' }
& $uninstaller /S
if ($LASTEXITCODE -ne 0) { throw "Silent uninstall failed ($LASTEXITCODE)" }
if (Test-Path $installDir) { throw 'Install directory remains after uninstall' }
if (Test-Path $uninstallKey) { throw 'Registry entry remains after uninstall' }
Write-Host 'Installer validation passed.'
