## @param OutputName Base filename of the executable written to the build directory.
param
(
    [ValidatePattern('^[A-Za-z0-9_-]+$')]
    [string]$OutputName = 'pomodomer'
)

$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try
{
    New-Item -ItemType Directory -Path 'build' -Force | Out-Null
    & .\tools\compile-resources.ps1 -OutputPath build/app-resource.o
    $outputPath = "build/$OutputName.exe"
    & g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -finput-charset=UTF-8 -mwindows -static -static-libgcc -static-libstdc++ src/main.cpp build/app-resource.o -o $outputPath -luser32 -lgdi32 -lshell32 -lgdiplus -lcomctl32 -lole32 -luuid -ldwmapi
    if ($LASTEXITCODE -ne 0)
    {
        throw 'Compilation failed.'
    }
    Write-Host "Built: $outputPath"
}
finally
{
    Pop-Location
}
