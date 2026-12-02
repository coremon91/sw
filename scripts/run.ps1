param([switch]$Demo)
$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent $PSScriptRoot
$marker=Join-Path $projectRoot 'dist/last-successful-build.txt'
if (-not (Test-Path -LiteralPath $marker)) { throw 'No successful build recorded. Run scripts/build.ps1 first, or open an existing version in dist manually.' }
$package=[IO.File]::ReadAllText($marker).Trim()
$exe=Join-Path $package 'sw_switcher.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw "Build executable missing: $exe" }
if ($Demo) { & $exe --demo } else { & $exe }
