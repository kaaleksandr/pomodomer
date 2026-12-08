## @param OutputPath Path to the COFF resource object produced by windres.
param
(
    [Parameter(Mandatory)]
    [string]$OutputPath
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$version = & (Join-Path $PSScriptRoot 'get-version.ps1')
$windowsVersion = $version.Replace('.', ',') + ',0'
$generated = [IO.Path]::ChangeExtension($OutputPath, '.generated')
New-Item -ItemType Directory -Path $generated -Force | Out-Null
foreach ($name in 'app.rc', 'app.manifest')
{
    $template = Get-Content -Raw -LiteralPath (Join-Path $root "src/$name.in")
    $content = $template.Replace('@PROJECT_VERSION@', $version).Replace('@WINDOWS_VERSION@', $windowsVersion)
    $content = $content.Replace('@RESOURCE_ROOT@', '.')
    Set-Content -LiteralPath (Join-Path $generated $name) -Value $content -Encoding Ascii -NoNewline
}

& windres -I . (Join-Path $generated 'app.rc') -O coff -o $OutputPath
if ($LASTEXITCODE -ne 0)
{
    throw 'Resource compilation failed.'
}
