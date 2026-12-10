<#
.SYNOPSIS
  Creates the unit-test project of a module (src\tests\<module>\) and adds it to the solution.

.DESCRIPTION
  Fills the template in src\tests\template\ and writes test_<module>.c and test_<module>.vcxproj.
  Every -Library is an engine library project (.vcxproj) the test links: the test project gets a
  ProjectReference to it and its include\ folder on the include path. List the libraries the
  module under test needs as well, until the test program links.

  The project is added to the "Tests" folder of src\OpenSquadron.sln, so a full build and
  scripts\run-tests.ps1 -Build pick it up. The new test file holds one skipped placeholder test.

.EXAMPLE
  .\scripts\new-test.ps1 -Module str -Library src\libs\engine\core\str\str.vcxproj
  .\scripts\run-tests.ps1 -Build
#>
[CmdletBinding()]
param(
    # Module name: lower case letters, digits and underscores (test_<Module>.exe).
    [Parameter(Mandatory = $true)] [ValidatePattern('^[a-z][a-z0-9_]*$')] [string]$Module,
    # Library projects to link, relative to the repository root or absolute.
    [Parameter(Mandatory = $true)] [string[]]$Library
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root 'src'
$templateDir = Join-Path $src 'tests\template'
$dest = Join-Path $src "tests\$Module"
$sln = Join-Path $src 'OpenSquadron.sln'
$testsFolderGuid = '{C3AB48FF-BE38-4108-9E3C-FF3E8CC52954}'

if (Test-Path $dest) { throw "$dest already exists." }

function Get-RelativePath([string]$from, [string]$to) {
    # Path of $to relative to the folder $from (works in Windows PowerShell 5.1 too).
    $base = New-Object Uri ($from.TrimEnd('\') + '\')
    return [Uri]::UnescapeDataString($base.MakeRelativeUri((New-Object Uri $to)).ToString()).Replace('/', '\')
}

$includes = ''
$references = ''
foreach ($lib in $Library) {
    $path = if ([IO.Path]::IsPathRooted($lib)) { [IO.Path]::GetFullPath($lib) } else { [IO.Path]::GetFullPath((Join-Path $root $lib)) }
    if (-not (Test-Path -LiteralPath $path -PathType Leaf) -or [IO.Path]::GetExtension($path) -ne '.vcxproj') {
        throw "Not a library project: $lib"
    }
    $guid = ([xml](Get-Content -LiteralPath $path -Raw)).Project.PropertyGroup.ProjectGuid | Where-Object { $_ } | Select-Object -First 1
    if (-not $guid) { throw "No ProjectGuid in $lib" }
    $libDir = Split-Path -Parent $path
    if (Test-Path (Join-Path $libDir 'include')) {
        $includes += '$(SolutionDir)' + (Get-RelativePath $src (Join-Path $libDir 'include')) + ';'
    }
    $references += "    <ProjectReference Include=`"$(Get-RelativePath $dest $path)`">`r`n" +
                   "      <Project>$guid</Project>`r`n" +
                   "    </ProjectReference>`r`n"
}

$projectGuid = '{' + [Guid]::NewGuid().ToString().ToUpperInvariant() + '}'
function Expand-Template([string]$name) {
    $text = Get-Content -LiteralPath (Join-Path $templateDir $name) -Raw
    $text = $text.Replace('@MODULE@', $Module).Replace('@GUID@', $projectGuid)
    $text = $text.Replace('@INCLUDES@', $includes).Replace("@REFERENCES@", $references)
    return ($text -replace "`r?`n", "`r`n")
}

$utf8 = New-Object Text.UTF8Encoding($false)
New-Item -ItemType Directory -Path $dest | Out-Null
[IO.File]::WriteAllText((Join-Path $dest "test_$Module.c"), (Expand-Template 'test_module.c.in'), $utf8)
[IO.File]::WriteAllText((Join-Path $dest "test_$Module.vcxproj"), (Expand-Template 'test_module.vcxproj.in'), $utf8)

# Solution: project entry, its Debug/Release configurations and its place in the Tests folder.
$text = [IO.File]::ReadAllText($sln)
if (-not $text.Contains($testsFolderGuid)) { throw "Solution folder Tests ($testsFolderGuid) not found in $sln" }
$nl = "`r`n"
$cpp = '{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}'
$entry = "Project(`"$cpp`") = `"test_$Module`", `"tests\$Module\test_$Module.vcxproj`", `"$projectGuid`"$nl" + "EndProject$nl"
$configs = ''
foreach ($c in 'Debug', 'Release') {
    foreach ($platform in 'Any CPU', 'Win32') {
        $configs += "`t`t$projectGuid.$c|$platform.ActiveCfg = $c|Win32$nl"
        $configs += "`t`t$projectGuid.$c|$platform.Build.0 = $c|Win32$nl"
    }
}
$anchors = @("${nl}Global$nl", "`tEndGlobalSection$nl`tGlobalSection(SolutionProperties)", "`tEndGlobalSection$nl`tGlobalSection(ExtensibilityGlobals)")
foreach ($a in $anchors) { if (-not $text.Contains($a)) { throw "Unexpected layout of $sln (missing: $($a.Trim()))" } }
$text = $text.Insert($text.IndexOf($anchors[0]) + $nl.Length, $entry)
$text = $text.Insert($text.IndexOf($anchors[1]), $configs)
$text = $text.Insert($text.IndexOf($anchors[2]), "`t`t$projectGuid = $testsFolderGuid$nl")
[IO.File]::WriteAllText($sln, $text, (New-Object Text.UTF8Encoding($true)))

Write-Host "Created $dest (test_$Module.c, test_$Module.vcxproj) and added test_$Module to the Tests folder of the solution."
Write-Host "Next: write the tests, then .\scripts\run-tests.ps1 -Build"
