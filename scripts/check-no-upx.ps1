param([Parameter(Mandatory)][string[]]$Files)
$ErrorActionPreference = 'Stop'
foreach ($file in $Files) {
    $bytes = [IO.File]::ReadAllBytes((Resolve-Path $file))
    $text = [Text.Encoding]::ASCII.GetString($bytes)
    if ($text -match 'UPX0|UPX1|UPX!') {
        throw "$file appears to contain UPX packer markers."
    }
}
