<#
.SYNOPSIS
  Builds OpenSquadron (Win32, MSVC v143) with MSBuild from Visual Studio 2022.

.DESCRIPTION
  The build reads the end-credits script and the copyright screen lines from your own copy of the
  game (Rogue Squadron.EXE v1.01.00). Pass its path with -GameExe.

.EXAMPLE
  .\build.ps1 -GameExe 'X:\Rogue Squadron 3D\ROGUE\Rogue Squadron.EXE'              # Release
  .\build.ps1 -GameExe 'X:\Rogue Squadron 3D\ROGUE\Rogue Squadron.EXE' -Configuration Debug
  .\build.ps1 -GameExe 'X:\Rogue Squadron 3D\ROGUE\Rogue Squadron.EXE' -Clean       # rebuild all
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)] [string]$GameExe,
    [ValidateSet('Debug', 'Release')] [string]$Configuration = 'Release',
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot

$GameExe = [IO.Path]::GetFullPath($GameExe)
if (-not (Test-Path -LiteralPath $GameExe -PathType Leaf)) { throw "Game executable not found: $GameExe" }

foreach ($dep in 'third_party\zlib-1.0.9', 'third_party\jpeg') {
    if (-not (Test-Path (Join-Path $root $dep))) {
        throw "Missing $dep. Run .\scripts\fetch-deps.ps1 first."
    }
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'Visual Studio Installer (vswhere.exe) not found. Install Visual Studio 2022.' }
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found. Install Visual Studio 2022 with the "Desktop development with C++" workload.' }

$target = if ($Clean) { 'Rebuild' } else { 'Build' }
& $msbuild (Join-Path $root 'src\OpenSquadron.sln') "/t:$target" "/p:Configuration=$Configuration" "/p:OsqGameExe=$GameExe" '/p:Platform=Win32' '/m' '/nologo' '/v:minimal'
if ($LASTEXITCODE -ne 0) { throw "MSBuild failed with exit code $LASTEXITCODE" }
Write-Host "Done: src\bin\$Configuration\OpenSquadron.exe"
