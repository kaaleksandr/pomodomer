## @param Preview Also write PNG previews during the regression run.
param
(
    [switch]$Preview
)

$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try
{
    New-Item -ItemType Directory -Path 'build' -Force | Out-Null
    & .\tools\compile-resources.ps1 -OutputPath build/test-resource.o
    & g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -finput-charset=UTF-8 tests/regression.cpp build/test-resource.o -o build/regression.exe -luser32 -lgdi32 -lshell32 -lgdiplus -lcomctl32 -lole32 -luuid -ldwmapi
    if ($LASTEXITCODE -ne 0)
    {
        throw 'Test compilation failed.'
    }
    if ($Preview)
    {
        & .\build\regression.exe --preview
    }
    else
    {
        & .\build\regression.exe
    }
    if ($LASTEXITCODE -ne 0)
    {
        throw 'Regression checks failed.'
    }
}
finally
{
    Pop-Location
}
