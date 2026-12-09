<#
.SYNOPSIS
  Formats only the C lines you changed, with clang-format and the repository's .clang-format.

.DESCRIPTION
  The existing code is not reformatted in bulk. This script compares the working tree (committed,
  staged and unstaged changes) with a base revision and runs clang-format on the changed line ranges
  of .c and .h files only. New untracked files are formatted whole.

  The base is the merge base of HEAD and origin/main (main if there is no origin/main), so on a task
  branch the script covers everything the branch changes.

  clang-format 17 or newer is required. The script uses -ClangFormat if given, then clang-format on
  PATH, then the one installed with Visual Studio ("C++ Clang tools for Windows" component).

.EXAMPLE
  .\scripts\format-changed.ps1                 # format changed lines in place
  .\scripts\format-changed.ps1 -Check          # report only; exit code 1 if anything needs formatting
  .\scripts\format-changed.ps1 -Base HEAD      # only uncommitted changes
#>
[CmdletBinding()]
param(
    [string]$Base,
    [switch]$Check,
    [string]$ClangFormat
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $root

# Without a style file clang-format silently falls back to its own default style.
if (-not (Test-Path -LiteralPath (Join-Path $root '.clang-format') -PathType Leaf)) {
    throw "No .clang-format in $root. Update the branch from main before formatting."
}
$styleArgs = @('--style=file', '--fallback-style=none')

function Find-ClangFormat {
    if ($ClangFormat) {
        if (-not (Test-Path -LiteralPath $ClangFormat -PathType Leaf)) { throw "clang-format not found: $ClangFormat" }
        return $ClangFormat
    }
    $cmd = Get-Command clang-format -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $found = & $vswhere -products * -find 'VC\Tools\Llvm\bin\clang-format.exe' | Select-Object -First 1
        if ($found) { return $found }
    }
    throw 'clang-format not found. Install "C++ Clang tools for Windows" in Visual Studio, put clang-format on PATH, or pass -ClangFormat.'
}

$cf = Find-ClangFormat
$versionText = & $cf --version
if ($versionText -notmatch 'version (\d+)\.') { throw "Cannot read the clang-format version: $versionText" }
if ([int]$Matches[1] -lt 17) { throw "clang-format 17 or newer is required, found: $versionText" }

if (-not $Base) {
    $ref = 'origin/main'
    & git rev-parse --verify --quiet $ref | Out-Null
    if ($LASTEXITCODE -ne 0) { $ref = 'main' }
    $Base = & git merge-base HEAD $ref
    if ($LASTEXITCODE -ne 0) { throw "Cannot find the merge base of HEAD and $ref." }
}

# Changed line ranges per file, from a zero-context diff of the working tree against the base.
$ranges = [ordered]@{}
$file = $null
$diff = & git -c core.quotepath=off diff -U0 --no-color --no-ext-diff --diff-filter=AMR $Base -- '*.c' '*.h'
if ($LASTEXITCODE -ne 0) { throw "git diff against $Base failed." }
foreach ($line in $diff) {
    if ($line -match '^\+\+\+ b/(.+)$') {
        $file = $Matches[1]
        continue
    }
    if ($file -and $line -match '^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@') {
        $start = [int]$Matches[1]
        $count = if ($Matches[2]) { [int]$Matches[2] } else { 1 }
        if ($count -eq 0) { continue }   # pure deletion
        if (-not $ranges.Contains($file)) { $ranges[$file] = New-Object System.Collections.Generic.List[string] }
        $ranges[$file].Add("$start`:$($start + $count - 1)")
    }
}

# New files that are not tracked yet are formatted whole.
$untracked = & git -c core.quotepath=off ls-files --others --exclude-standard -- '*.c' '*.h'
foreach ($f in $untracked) { $ranges[$f] = $null }

if ($ranges.Count -eq 0) {
    Write-Host "No changed C files against $Base."
    exit 0
}

$needsFormat = @()
foreach ($f in $ranges.Keys) {
    $lineArgs = @()
    if ($ranges[$f]) { foreach ($r in $ranges[$f]) { $lineArgs += "--lines=$r" } }
    if ($Check) {
        # clang-format reports violations on stderr; in Windows PowerShell that would stop the script.
        $ErrorActionPreference = 'Continue'
        & $cf --dry-run --Werror @styleArgs @lineArgs -- $f 2>&1 | Out-Null
        $code = $LASTEXITCODE
        $ErrorActionPreference = 'Stop'
        if ($code -ne 0) { $needsFormat += $f }
    }
    else {
        & $cf -i @styleArgs @lineArgs -- $f
        if ($LASTEXITCODE -ne 0) { throw "clang-format failed on $f" }
        Write-Host "formatted: $f"
    }
}

if ($Check) {
    if ($needsFormat.Count -gt 0) {
        Write-Host 'Changed lines that need formatting (run .\scripts\format-changed.ps1):'
        $needsFormat | ForEach-Object { Write-Host "  $_" }
        exit 1
    }
    Write-Host "Changed lines are formatted ($($ranges.Count) files checked)."
}
