param([string]$QtRoot = '', [switch]$NoAja, [string]$FFmpegRoot = '', [string]$DependencyRoot = '', [switch]$CheckOnly, [switch]$CompileOnly)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
if (-not $DependencyRoot) { $DependencyRoot = $projectRoot }
if (-not $QtRoot) { $QtRoot = Join-Path $DependencyRoot '.deps/Qt/6.8.3/msvc2022_64' }
if (-not $FFmpegRoot) { $FFmpegRoot = Join-Path $DependencyRoot '.deps/ffmpeg' }
$ajaRoot = Join-Path $DependencyRoot 'vendor-sdk/aja'
$cmake = Join-Path $DependencyRoot '.tools/python-packages/cmake/data/bin/cmake.exe'
if (-not (Test-Path $cmake)) { $cmake = (Get-Command cmake -ErrorAction Stop).Source }
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json | ConvertFrom-Json
if (-not $vs) { throw 'Install the Visual Studio Desktop development with C++ workload.' }
$versionMatch = [regex]::Match([IO.File]::ReadAllText((Join-Path $projectRoot 'CMakeLists.txt')), 'project\(SW VERSION (\d+\.\d+\.\d+)')
if (-not $versionMatch.Success) { throw 'Project version not found.' }
$version = $versionMatch.Groups[1].Value
$buildDir = Join-Path $projectRoot "build/$version"
$packageDir = Join-Path $projectRoot ("dist/SW-" + $version + "-" + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$cudaRoot = Join-Path $DependencyRoot '.deps/cuda/nvidia/cuda_runtime'
$cudaLicense = Join-Path $DependencyRoot '.deps/cuda/nvidia_cuda_runtime_cu12-12.9.79.dist-info/licenses/License.txt'
$ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
$qtDeploy = Join-Path $QtRoot 'bin/windeployqt.exe'
$qtLicenses = Join-Path $QtRoot 'LICENSES'
if (-not (Test-Path $qtLicenses)) { $qtLicenses = Join-Path $DependencyRoot '.deps/Qt/licenses' }
$required = @($cmake,$ctest,$qtDeploy,$qtLicenses,$cudaLicense,
    (Join-Path $QtRoot 'lib/cmake/Qt6/Qt6Config.cmake'),
    (Join-Path $FFmpegRoot 'include/libavcodec/avcodec.h'),
    (Join-Path $cudaRoot 'lib/x64/cudart.lib'),
    (Join-Path $cudaRoot 'include/cuda_runtime_api.h'),
    (Join-Path $cudaRoot 'bin/cudart64_12.dll'),
    'C:/Program Files/Blackmagic Design/Blackmagic Desktop Video/DeckLinkAPI64.dll')
if (-not $NoAja) { $required += (Join-Path $ajaRoot 'CMakeLists.txt'); $required += (Join-Path $ajaRoot 'LICENSE') }
foreach ($path in $required) { if (-not (Test-Path -LiteralPath $path)) { throw "Required file/folder missing: $path" } }
Write-Host "Project: $projectRoot"
Write-Host "Version: $version"
Write-Host "Dependencies: $DependencyRoot"
Write-Host "Build: $buildDir"
Write-Host "Package: $packageDir"
if ($CheckOnly) { Write-Host 'Dependency check passed. No build performed.'; return }
$major = [int]($vs.installationVersion.Split('.')[0])
$generator = if ($major -ge 18) { 'Visual Studio 18 2026' } else { 'Visual Studio 17 2022' }
Push-Location $projectRoot
try {
    $ajaOption = if ($NoAja) { 'OFF' } else { 'ON' }
    & $cmake -S . -B "$buildDir" -G $generator -A x64 "-DCMAKE_PREFIX_PATH=$QtRoot" "-DSW_WITH_AJA=$ajaOption" "-DSW_AJA_ROOT=$ajaRoot" "-DSW_FFMPEG_ROOT=$FFmpegRoot" "-DSW_CUDA_ROOT=$cudaRoot"
    if ($LASTEXITCODE) { throw 'Configuration failed.' }
    & $cmake --build "$buildDir" --config Release --parallel 8
    if ($LASTEXITCODE) { throw 'Build failed.' }
    if ($CompileOnly) { Write-Host 'Compilation finished. Tests and deployment NOT performed.'; return }
    & $ctest --test-dir "$buildDir" -C Release --output-on-failure
    if ($LASTEXITCODE) { throw 'Tests failed.' }
    if (Test-Path -LiteralPath $packageDir) { throw 'Package already exists; refusing to overwrite.' }
    & $cmake --install "$buildDir" --config Release --prefix "$packageDir"
    if ($LASTEXITCODE) { throw 'Packaging failed.' }
    $env:VCINSTALLDIR = Join-Path $vs.installationPath 'VC/'
    $env:VSINSTALLDIR = $vs.installationPath
    & $qtDeploy --release --no-translations --no-compiler-runtime (Join-Path $packageDir 'sw_switcher.exe')
    if ($LASTEXITCODE) { throw 'Qt deployment failed.' }
    $licenseDir = Join-Path $packageDir 'licenses'
    New-Item -ItemType Directory -Path $licenseDir -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $projectRoot 'THIRD_PARTY_NOTICES.md') -Destination $licenseDir
    if (-not $NoAja) { Copy-Item -LiteralPath (Join-Path $ajaRoot 'LICENSE') -Destination (Join-Path $licenseDir 'AJA-MIT.txt') }
    Copy-Item -LiteralPath $cudaLicense -Destination (Join-Path $licenseDir 'NVIDIA-CUDA.txt')
    Copy-Item -LiteralPath $qtLicenses -Destination (Join-Path $licenseDir 'Qt') -Recurse
    Copy-Item -LiteralPath (Join-Path $projectRoot 'docs') -Destination (Join-Path $packageDir 'docs') -Recurse
    foreach ($name in @('DeckLink-receive.cmd','KONA-receive.cmd','UHD-loopback.cmd')) {
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $packageDir
    }
    if (Test-Path (Join-Path $FFmpegRoot 'BUILD-INFO.txt')) {
        Copy-Item -LiteralPath (Join-Path $FFmpegRoot 'BUILD-INFO.txt') -Destination (Join-Path $licenseDir 'FFmpeg-BUILD-INFO.txt')
    }
    $guiTest = Start-Process -FilePath (Join-Path $packageDir 'sw_switcher.exe') -ArgumentList '--self-test-layout' -WindowStyle Hidden -PassThru
    if (-not $guiTest.WaitForExit(60000)) { $guiTest.Kill(); throw 'GUI self-test timed out.' }
    if ($guiTest.ExitCode -ne 0) { throw "GUI self-test failed: $($guiTest.ExitCode)" }
    [IO.File]::WriteAllText((Join-Path $projectRoot 'dist/last-successful-build.txt'), $packageDir, [Text.UTF8Encoding]::new($false))
    Write-Host "Ready: $packageDir/sw_switcher.exe"
    Write-Host 'Automated checks passed. Four live SDI window-state checks are still required.'
} finally { Pop-Location }
