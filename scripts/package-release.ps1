# Packages build\Release\InfluClick.exe into dist\InfluClick-<version>-win64.zip.
# Used by the GitHub release workflow and by hand, so both produce the same archive.
#
# Archive layout:
#   InfluClick-<version>-win64\
#     InfluClick.exe
#     LICENSE, LICENSE.txt, README.md, SECURITY.md, THIRD_PARTY_NOTICES.txt, SHA256SUMS.txt
#     docs\app.png, docs\100-cps.png, docs\1000-cps.png

param(
    [Parameter(Mandatory = $true)][string]$Version
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$exe  = Join-Path $root 'build\Release\InfluClick.exe'
$dist = Join-Path $root 'dist'
$name = "InfluClick-$Version-win64"
$dir  = Join-Path $dist $name
$zip  = Join-Path $dist "$name.zip"

# bail out before touching dist\ if the exe was not built
if (-not (Test-Path $exe)) {
    throw "missing build output: build\Release\InfluClick.exe - run 'build.bat' first"
}

Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $dir | Out-Null

Copy-Item $exe (Join-Path $dir 'InfluClick.exe')

# keep both names so the README link and the release notes both work
$license = Join-Path $root 'LICENSE'
Copy-Item $license (Join-Path $dir 'LICENSE')
Copy-Item $license (Join-Path $dir 'LICENSE.txt')
foreach ($f in @('README.md', 'SECURITY.md', 'THIRD_PARTY_NOTICES.txt')) {
    Copy-Item (Join-Path $root $f) (Join-Path $dir $f)
}

# README links to these screenshots, so they have to travel with the zip
$docs = Join-Path $dir 'docs'
New-Item -ItemType Directory -Force -Path $docs | Out-Null
foreach ($img in @('app.png', '100-cps.png', '1000-cps.png')) {
    Copy-Item (Join-Path $root "docs\$img") (Join-Path $docs $img)
}

$hash = (Get-FileHash (Join-Path $dir 'InfluClick.exe') -Algorithm SHA256).Hash
"$hash  InfluClick.exe" | Set-Content -Encoding ascii (Join-Path $dir 'SHA256SUMS.txt')

Remove-Item $zip -Force -ErrorAction SilentlyContinue
Compress-Archive -Path $dir -DestinationPath $zip -Force

Write-Host "DONE: dist\$name.zip"
Get-ChildItem $dir -Recurse -File | Sort-Object FullName | ForEach-Object {
    $rel = $_.FullName.Substring($dir.Length + 1)
    "  {0,-24} {1,8} bytes" -f $rel, $_.Length
}
