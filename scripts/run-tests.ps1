<#
.SYNOPSIS
  Builds (optionally) and runs the C unit tests (src\tests) and reports pass or fail.

.DESCRIPTION
  Each test program is src\bin\<Configuration>\tests\test_<module>.exe, one per project
  src\tests\<module>\test_<module>.vcxproj, built with cmocka. The script runs every one of them
  and exits with 0 when all pass, 1 when any test fails or a program is missing.

  -Build builds only the test projects and the libraries they link (MSBuild solution targets
  "Tests\test_<module>"). That needs neither the game executable nor a full build of the game,
  so a CI job can run:

    .\scripts\fetch-deps.ps1
    .\scripts\run-tests.ps1 -Build -Configuration Release -Xml test-results

  MSBuild comes from Visual Studio 2022 (toolset v143); another installed version is used only
  when 2022 is not found.

.EXAMPLE
  .\scripts\run-tests.ps1 -Build                         # Debug: build, then run
  .\scripts\run-tests.ps1 -Configuration Release        # run what is already built
  .\scripts\run-tests.ps1 -Build -Xml test-results      # also write JUnit XML per program
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')] [string]$Configuration = 'Debug',
    [switch]$Build,
    # Folder for one JUnit XML report per test program (cmocka's XML output); created if missing.
    [string]$Xml
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root 'src'
$projects = Get-ChildItem (Join-Path $src 'tests') -Filter 'test_*.vcxproj' -Recurse | Sort-Object BaseName
if (-not $projects) { throw 'No test projects found under src\tests.' }

if ($Build) {
    if (-not (Test-Path (Join-Path $root 'third_party\cmocka-2.0.5'))) {
        throw 'Missing third_party\cmocka-2.0.5. Run .\scripts\fetch-deps.ps1 first.'
    }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw 'Visual Studio Installer (vswhere.exe) not found. Install Visual Studio 2022.' }
    $find = @('-products', '*', '-requires', 'Microsoft.Component.MSBuild', '-find', 'MSBuild\**\Bin\MSBuild.exe')
    $msbuild = & $vswhere -version '[17.0,18.0)' @find | Select-Object -First 1
    if (-not $msbuild) { $msbuild = & $vswhere -latest @find | Select-Object -First 1 }
    if (-not $msbuild) { throw 'MSBuild not found. Install Visual Studio 2022 with the "Desktop development with C++" workload.' }

    $targets = ($projects | ForEach-Object { "Tests\$($_.BaseName)" }) -join ';'
    & $msbuild (Join-Path $src 'OpenSquadron.sln') "/t:$targets" "/p:Configuration=$Configuration" '/p:Platform=Win32' '/m' '/nologo' '/v:minimal'
    if ($LASTEXITCODE -ne 0) { throw "MSBuild failed with exit code $LASTEXITCODE" }
}

if ($Xml) {
    if (-not [IO.Path]::IsPathRooted($Xml)) { $Xml = Join-Path (Get-Location).Path $Xml }
    $Xml = [IO.Path]::GetFullPath($Xml)
    New-Item -ItemType Directory -Path $Xml -Force | Out-Null
}

$binDir = Join-Path $src "bin\$Configuration\tests"
$failed = @()
foreach ($p in $projects) {
    $exe = Join-Path $binDir "$($p.BaseName).exe"
    Write-Host "== $($p.BaseName) ($Configuration)"
    if (-not (Test-Path $exe)) {
        Write-Host "   missing: $exe (build it, or pass -Build)"
        $failed += $p.BaseName
        continue
    }
    if ($Xml) {
        $env:CMOCKA_MESSAGE_OUTPUT = 'STANDARD,XML'
        $env:CMOCKA_XML_FILE = Join-Path $Xml "$($p.BaseName).xml"
    }
    try {
        & $exe
        if ($LASTEXITCODE -ne 0) { $failed += $p.BaseName }
    }
    finally {
        Remove-Item Env:CMOCKA_MESSAGE_OUTPUT, Env:CMOCKA_XML_FILE -ErrorAction SilentlyContinue
    }
}

if ($failed) {
    Write-Host "FAILED: $($failed -join ', ') ($($failed.Count) of $($projects.Count) test programs)"
    exit 1
}
Write-Host "PASSED: all $($projects.Count) test programs ($Configuration)"
exit 0
