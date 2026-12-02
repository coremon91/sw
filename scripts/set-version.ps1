param([Parameter(Mandatory=$true)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$cmake=Join-Path $root 'CMakeLists.txt'
$m=[regex]::Match([IO.File]::ReadAllText($cmake),'project\(SW VERSION (\d+\.\d+\.\d+)')
if (-not $m.Success) { throw 'Current version not found' }
$old=$m.Groups[1].Value
$files=@('CMakeLists.txt','native/main.cpp','native/window.cpp','native/version.rc')
$updates=@()
foreach($file in $files){
 $path=Join-Path $root $file
 $text=[IO.File]::ReadAllText($path)
 if(-not $text.Contains($old)){throw "Old version missing: $file"}
 $text=$text.Replace($old,$Version)
 if($file -eq 'native/version.rc'){$text=$text.Replace(($old.Replace('.',',')+',0'),($Version.Replace('.',',')+',0'))}
 $updates+=@{Path=$path;Text=$text}
}
foreach($update in $updates){[IO.File]::WriteAllText($update.Path,$update.Text,[Text.UTF8Encoding]::new($false))}
Write-Host "Version labels: $old -> $Version. Features are unchanged; build and test separately."
