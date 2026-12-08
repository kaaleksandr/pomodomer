param([string]$Tag = "v$(& "$PSScriptRoot/get-version.ps1")")

$ErrorActionPreference = 'Stop'
$buildDir = Join-Path (Split-Path -Parent $PSScriptRoot) 'build'
$sourceExe = Get-Item -LiteralPath (Join-Path $buildDir 'pomodomer.exe')
$info = $sourceExe.VersionInfo
$version = '{0}.{1}.{2}' -f $info.FileMajorPart, $info.FileMinorPart, $info.FileBuildPart
if ("v$version" -cne $Tag -or $info.FilePrivatePart -ne 0)
{
    throw "Executable version $version.$($info.FilePrivatePart) does not match release tag $Tag."
}

$reader = [IO.BinaryReader]::new($sourceExe.OpenRead())
try
{
    # The DOS header stores the PE header offset at byte 0x3c.
    $reader.BaseStream.Position = 0x3c
    $reader.BaseStream.Position = $reader.ReadUInt32()
    if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne 0x8664)
    {
        throw 'Expected a Windows x64 executable.'
    }
}
finally
{
    $reader.Dispose()
}

$releaseDir = Join-Path $buildDir 'release'
New-Item -ItemType Directory -Path $releaseDir -Force | Out-Null
$baseName = "pomodomer-$version-windows-x64"
$exePath = Join-Path $releaseDir "$baseName.exe"
$zipPath = Join-Path $releaseDir "$baseName.zip"
Copy-Item -LiteralPath $sourceExe.FullName -Destination $exePath -Force
Compress-Archive -LiteralPath $sourceExe.FullName -DestinationPath $zipPath -Force

$checksums = foreach ($path in $exePath, $zipPath)
{
    $digest = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
    "$digest  $([IO.Path]::GetFileName($path))"
}
$manifest = Join-Path $releaseDir 'SHA256SUMS.txt'
[IO.File]::WriteAllText($manifest, ($checksums -join "`n") + "`n", [Text.Encoding]::ASCII)
