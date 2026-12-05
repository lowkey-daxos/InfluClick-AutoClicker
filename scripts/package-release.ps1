# Packages build\Release\InfluClick.exe into dist\InfluClick-<version>-win64.zip.
# Used by the GitHub release workflow and by hand, so both produce the same archive.
#
# Archive layout:
#   InfluClick-<version>-win64\
#     InfluClick.exe
#     LICENSE.txt, README.md, THIRD_PARTY_NOTICES.txt, SHA256SUMS.txt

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

# LICENSE keeps its .txt extension in the archive, the rest stays as is.
Copy-Item (Join-Path $root 'LICENSE') (Join-Path $dir 'LICENSE.txt')
foreach ($f in @('README.md', 'THIRD_PARTY_NOTICES.txt')) {
    Copy-Item (Join-Path $root $f) (Join-Path $dir $f)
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
