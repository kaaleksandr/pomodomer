$ErrorActionPreference = 'Stop'
$header = Get-Content -LiteralPath (Join-Path $PSScriptRoot '../src/version.h')
$components = foreach ($name in 'MAJOR', 'MINOR', 'PATCH')
{
    $macro = "POMODOMER_VERSION_$name"
    $define = "^[ \t]*#[ \t]*define[ \t]+$macro"
    $lines = @($header -cmatch "$define\b")
    if ($lines.Count -ne 1 -or $lines[0] -cnotmatch "$define[ \t]+(0|[1-9][0-9]{0,4})[ \t]*$")
    {
        throw "src/version.h must define $macro once as a decimal integer from 0 to 65535 with no leading zeroes."
    }
    $value = [int]$Matches[1]
    if ($value -gt 65535)
    {
        throw "$macro must be at most 65535."
    }
    $value
}
$components -join '.'
