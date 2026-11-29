<#
.SYNOPSIS
  Downloads the third-party sources the build needs into third_party\.

.DESCRIPTION
  OpenSquadron does not redistribute third-party sources. This script fetches the exact
  upstream releases, verifies their SHA-256, unpacks them and copies the small build
  overlays from third_party\overlay\ (a Visual Studio project for zlib, a jconfig.h for
  the IJG JPEG library) on top.

    zlib 1.0.9   -> third_party\zlib-1.0.9
    IJG jpeg 6b  -> third_party\jpeg

  Run it once after cloning (and again with -Force to re-download).
#>
[CmdletBinding()]
param([switch]$Force)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tp = Join-Path $root 'third_party'
$tmp = Join-Path ([IO.Path]::GetTempPath()) ('opensquadron-deps-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tmp | Out-Null

$deps = @(
    @{ Name = 'zlib 1.0.9'; Url = 'https://zlib.net/fossils/zlib-1.0.9.tar.gz'
       Sha256 = 'AF0AA8EB33E1D0A9A6A16DD4B71EB3BA7931A6212F77F098504E3DD52ADBE39E'
       Dest = 'zlib-1.0.9'; Inner = 'zlib-1.0.9'; Kind = 'tar'; Overlay = 'zlib-1.0.9' },
    @{ Name = 'IJG libjpeg 6b'; Url = 'https://www.ijg.org/files/jpegsr6b.zip'
       Sha256 = 'BF8ED96B55DE0A7176F2E6F04ECAF55F6F3556F75EFBC511FE8E0557CE2CB00B'
       Dest = 'jpeg'; Inner = 'jpeg-6b'; Kind = 'zip'; Overlay = 'jpeg' }
)

try {
    foreach ($d in $deps) {
        $dest = Join-Path $tp $d.Dest
        if ((Test-Path $dest) -and -not $Force) { Write-Host "$($d.Name): already present ($dest)"; continue }
        $file = Join-Path $tmp ([IO.Path]::GetFileName($d.Url))
        Write-Host "$($d.Name): downloading $($d.Url)"
        Invoke-WebRequest -Uri $d.Url -OutFile $file -UseBasicParsing
        $hash = (Get-FileHash $file -Algorithm SHA256).Hash
        if ($hash -ne $d.Sha256) { throw "$($d.Name): SHA-256 mismatch (got $hash, expected $($d.Sha256))" }
        $x = Join-Path $tmp ('x-' + $d.Dest)
        New-Item -ItemType Directory -Path $x | Out-Null
        if ($d.Kind -eq 'tar') { tar -xf $file -C $x } else { Expand-Archive $file $x -Force }
        if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
        Move-Item (Join-Path $x $d.Inner) $dest
        Copy-Item (Join-Path $tp "overlay\$($d.Overlay)\*") $dest -Recurse -Force
        Write-Host "$($d.Name): ready in $dest"
    }
}
finally {
    Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
