<#
.SYNOPSIS
  Compares the sound of every song, sound effect and speech entry of the game with a saved reference.

.DESCRIPTION
  Builds and runs the unit tests (run-tests.ps1), then runs the data test src\tests\snd_data on the player's game.
  With -Save the data test writes the checksums of all renders to the reference file. Without it the test renders
  everything again and reports each entry that sounds different, with the second where the difference starts.

  To check a change of the sound library: save a reference on the code before the change, then compare on the code
  after it. With a reference that has no effects, only the songs and speech are compared with it.
  The reference holds checksums made from the game files, so keep it outside the repository.

  The game is found through -GameExe or the OsqGameExe environment variable, the reference file through -Reference or
  OsqAudioReference. See docs\testing\snd.md.

  Exit code: 0 when all entries are equal (or the reference was saved), 1 otherwise.

.EXAMPLE
  .\scripts\check-audio.ps1 -Save -Reference D:\osq\audio-reference.txt     # before the change
  .\scripts\check-audio.ps1 -Reference D:\osq\audio-reference.txt           # after the change
#>
[CmdletBinding()]
param(
    # Write the reference file instead of comparing with it.
    [switch]$Save,
    # Reference file; the folder must exist.
    [string]$Reference = $env:OsqAudioReference,
    # Path of the game executable; the game files are found in DATA\OUT next to it.
    [string]$GameExe = $env:OsqGameExe,
    # Debug renders only the first seconds of each entry and cannot save a reference.
    [ValidateSet('Debug', 'Release')] [string]$Configuration = 'Release',
    # Skip the build and the unit tests, and run the data test as it was built before.
    [switch]$NoBuild
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

if (-not $GameExe) { throw 'Set OsqGameExe or pass -GameExe: the path of the game executable.' }
if (-not (Test-Path -LiteralPath $GameExe -PathType Leaf)) { throw "Game executable not found: $GameExe" }
if (-not $Reference) { throw 'Set OsqAudioReference or pass -Reference: the path of the reference file.' }
if ($Save -and $Configuration -ne 'Release') { throw 'A reference is saved with -Configuration Release only.' }

$Reference = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Reference)
if ($Reference.StartsWith($root + '\', [StringComparison]::OrdinalIgnoreCase)) {
    throw "The reference is made from the game files. Keep it outside the repository: $Reference"
}
if (-not $Save -and -not (Test-Path -LiteralPath $Reference -PathType Leaf)) {
    throw "Reference file not found: $Reference. Save one with -Save on the code before the change."
}

$variables = 'OsqGameExe', 'OsqAudioReference', 'OsqAudioSave'
$before = @{}
foreach ($name in $variables) { $before[$name] = [Environment]::GetEnvironmentVariable($name) }
try {
    if (-not $NoBuild) {
        # Without the game the data tests are skipped here.
        foreach ($name in $variables) { [Environment]::SetEnvironmentVariable($name, $null) }
        & (Join-Path $PSScriptRoot 'run-tests.ps1') -Build -Configuration $Configuration
        if ($LASTEXITCODE -ne 0) { exit 1 }
    }

    $exe = Join-Path $root "src\bin\$Configuration\tests\test_snd_data.exe"
    if (-not (Test-Path -LiteralPath $exe)) { throw "Test program not found: $exe. Run without -NoBuild." }

    $env:OsqGameExe = (Resolve-Path -LiteralPath $GameExe).ProviderPath
    $env:OsqAudioReference = $Reference
    $env:OsqAudioSave = if ($Save) { '1' } else { $null }
    Write-Host "== all songs, effects and speech entries of the game ($Configuration)"
    & $exe
    $result = $LASTEXITCODE
}
finally {
    foreach ($name in $variables) { [Environment]::SetEnvironmentVariable($name, $before[$name]) }
}

if ($result -ne 0) {
    Write-Host 'FAILED: see the messages above.'
    exit 1
}
Write-Host $(if ($Save) { "SAVED: $Reference" } else { 'PASSED: every entry of the reference sounds the same.' })
exit 0
