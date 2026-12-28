param([Parameter(Mandatory)][string[]]$Files)
$ErrorActionPreference = 'Stop'
$pfxBase64 = $env:EXESQUEEZE_SIGN_PFX_BASE64
$password = $env:EXESQUEEZE_SIGN_PASSWORD
if (-not $pfxBase64 -or -not $password) {
    Write-Host 'Code-signing secrets not configured; skipping.'
    exit 0
}
$pfx = Join-Path $env:RUNNER_TEMP 'ExeSqueeze-signing.pfx'
[IO.File]::WriteAllBytes($pfx, [Convert]::FromBase64String($pfxBase64))
$signtool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin" -Filter signtool.exe -Recurse |
    Where-Object { $_.FullName -match 'x64\\\\signtool.exe$' } |
    Sort-Object FullName -Descending |
    Select-Object -First 1
if (-not $signtool) { throw 'signtool.exe not found.' }
foreach ($file in $Files) {
    & $signtool.FullName sign /fd SHA256 /td SHA256 /f $pfx /p $password /tr http://timestamp.digicert.com $file
    if ($LASTEXITCODE -ne 0) { throw "Signing failed for $file ($LASTEXITCODE)" }
}
