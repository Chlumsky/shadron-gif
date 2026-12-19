# Packages the built binaries into release zip files named and structured like the previous releases
# (a single binary at the root of each zip), and extracts the release notes from CHANGELOG.md.
# Used by the release job of .github/workflows/build.yml, but can also be run locally. Requires PowerShell 7.
#
# Usage: package-release.ps1 -Version 1.5 -ArtifactDir artifacts -OutputDir release   (-Version also accepts a tag such as v1.5)
# ArtifactDir must contain the artifact folders of the build jobs:
#   shadron-gif-windows-x64\shadron-gif.dll, shadron-gif-windows-x86\shadron-gif.dll, shadron-gif-macos\shadron-gif.dylib
# OutputDir receives shadron-gif-<version>-win64.zip, -win32.zip, -macos.zip and notes.md.

#Requires -Version 7

param(
    [Parameter(Mandatory = $true)] [string] $Version,
    [Parameter(Mandatory = $true)] [string] $ArtifactDir,
    [Parameter(Mandatory = $true)] [string] $OutputDir,
    [string] $Changelog = (Join-Path $PSScriptRoot '..\CHANGELOG.md')
)

$ErrorActionPreference = 'Stop'
$Version = $Version -replace '^v', ''

$packages = @(
    @{ Artifact = 'shadron-gif-windows-x64'; File = 'shadron-gif.dll'; Zip = "shadron-gif-$Version-win64.zip" },
    @{ Artifact = 'shadron-gif-windows-x86'; File = 'shadron-gif.dll'; Zip = "shadron-gif-$Version-win32.zip" },
    @{ Artifact = 'shadron-gif-macos'; File = 'shadron-gif.dylib'; Zip = "shadron-gif-$Version-macos.zip" }
)

Add-Type -AssemblyName System.IO.Compression.ZipFile

New-Item -ItemType Directory -Force $OutputDir | Out-Null
$OutputDir = (Resolve-Path $OutputDir).Path

foreach ($package in $packages) {
    $binary = Join-Path (Join-Path $ArtifactDir $package.Artifact) $package.File
    if (-not (Test-Path $binary)) {
        throw "Missing build output: $binary"
    }
    # Guards against releasing binaries whose embedded version doesn't match the tag
    if ($package.File.EndsWith('.dll')) {
        $fileVersion = (Get-Item $binary).VersionInfo.FileVersion
        if (-not ($fileVersion -eq $Version -or $fileVersion.StartsWith("$Version."))) {
            throw "$binary has version $fileVersion, which doesn't match release version $Version"
        }
    }
    $zip = Join-Path $OutputDir $package.Zip
    if (Test-Path $zip) {
        Remove-Item $zip
    }
    # A standard Deflate zip at the highest compression level, which the unzip tools built into Windows and macOS can open
    $archive = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, (Resolve-Path $binary).Path, $package.File, [System.IO.Compression.CompressionLevel]::SmallestSize) | Out-Null
    } finally {
        $archive.Dispose()
    }
    Write-Output ("{0}: {1} -> {2} bytes" -f $package.Zip, (Get-Item $binary).Length, (Get-Item $zip).Length)
}

# Release notes are the bullet points of this version's section in the changelog
$changelogText = [IO.File]::ReadAllText((Resolve-Path $Changelog).Path)
$section = [regex]::Match($changelogText, '(?ms)^## Version ' + [regex]::Escape($Version) + '(?=\s)[^\r\n]*\r?\n(.*?)(?=^## |\z)')
if (-not $section.Success -or -not $section.Groups[1].Value.Trim()) {
    throw "No changelog section found for version $Version"
}
$notes = $section.Groups[1].Value.Trim()
[IO.File]::WriteAllText((Join-Path $OutputDir 'notes.md'), $notes + "`n", (New-Object System.Text.UTF8Encoding $false))
Write-Output "Release notes:"
Write-Output $notes
