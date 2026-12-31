<#
.SYNOPSIS
  Builds OpenSquadron (Win32, MSVC v143) with MSBuild from Visual Studio 2022.

.DESCRIPTION
  Builds src\OpenSquadron.sln. The game executable is not needed to build; OpenSquadron.exe reads its data
  from Rogue Squadron.EXE v1.01.00 at start (run it from the game directory).

.EXAMPLE
  .\build.ps1              # Release
  .\build.ps1 -Configuration Debug
  .\build.ps1 -Clean       # rebuild all
  .\build.ps1 -Version 0.1.0   # Release with the version 0.1.0 in OpenSquadron.exe (release builds)
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')] [string]$Configuration = 'Release',
    [switch]$Clean,
    # Version built into OpenSquadron.exe (X.Y.Z or X.Y.Z-suffix); without it the build is 0.0.0-dev.
    [ValidatePattern('^\d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?$')] [string]$Version
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot

foreach ($dep in 'third_party\zlib-1.0.9', 'third_party\libjpeg-turbo-3.2.2') {
    if (-not (Test-Path (Join-Path $root $dep))) {
        throw "Missing $dep. Run .\scripts\fetch-deps.ps1 first."
    }
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'Visual Studio Installer (vswhere.exe) not found. Install Visual Studio 2022.' }
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found. Install Visual Studio 2022 with the "Desktop development with C++" workload.' }

$target = if ($Clean) { 'Rebuild' } else { 'Build' }
$props = @("/p:Configuration=$Configuration", '/p:Platform=Win32')
if ($Version) { $props += "/p:OsqVersion=$Version" }
& $msbuild (Join-Path $root 'src\OpenSquadron.sln') "/t:$target" @props '/m' '/nologo' '/v:minimal'
if ($LASTEXITCODE -ne 0) { throw "MSBuild failed with exit code $LASTEXITCODE" }
Write-Host "Done: src\bin\$Configuration\OpenSquadron.exe"
