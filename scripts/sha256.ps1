param([Parameter(Mandatory)][string[]]$Files)
$ErrorActionPreference = 'Stop'
$lines = foreach ($file in $Files) {
    $resolved = (Resolve-Path $file).Path
    $hash = Get-FileHash $resolved -Algorithm SHA256
    "{0}  {1}" -f $hash.Hash.ToLower(), (Split-Path $resolved -Leaf)
}
$lines | Set-Content -Encoding ascii 'SHA256SUMS.txt'
