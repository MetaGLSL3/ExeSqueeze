param(
    [Parameter(Mandatory)][string]$OfficialUpx,
    [Parameter(Mandatory)][string]$Sample
)
$ErrorActionPreference = 'Stop'
$OfficialUpx = (Resolve-Path $OfficialUpx).Path
$Sample = (Resolve-Path $Sample).Path
$officialVersion = (& $OfficialUpx --version 2>&1 | Select-Object -First 1) -join "`n"
if ($officialVersion -notmatch 'UPX 5\.3\.1') {
    throw "Official UPX version does not match embedded UPX 5.3.1: $officialVersion"
}
$temp = Join-Path ([IO.Path]::GetTempPath()) ("exesqueeze-upx-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $temp | Out-Null
try {
    $officialOutput = Join-Path $temp 'official.exe'
    & $OfficialUpx --best -q -o $officialOutput $Sample
    if ($LASTEXITCODE -ne 0) { throw "Official UPX failed ($LASTEXITCODE)" }
    [pscustomobject]@{
        OfficialVersion = $officialVersion
        OriginalSize = (Get-Item $Sample).Length
        OfficialPackedSize = (Get-Item $officialOutput).Length
    } | Format-List
}
finally {
    Remove-Item -Recurse -Force $temp -ErrorAction SilentlyContinue
}
