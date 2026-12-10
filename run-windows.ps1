[CmdletBinding()]
param(
    [switch]$NoRun,
    [string]$VcpkgRoot = $env:VCPKG_ROOT,
    [string]$Vcvars64,
    # Options passed to the game, e.g. -GameArgs '--quality','ultra','--fullscreen'
    [string[]]$GameArgs = @()
)

$ErrorActionPreference = 'Stop'
$project = $PSScriptRoot
if (!$VcpkgRoot) { throw 'Set VCPKG_ROOT or pass -VcpkgRoot before starting the launcher.' }
$vcpkg = (Resolve-Path -LiteralPath $VcpkgRoot).Path
$setup = Split-Path -Parent $vcpkg
$prefix = Join-Path $vcpkg 'installed\x64-windows'
$toolchain = Join-Path $vcpkg 'scripts\buildsystems\vcpkg.cmake'
if (!$Vcvars64) {
    $vsRoot = if ($env:VSINSTALLDIR) { $env:VSINSTALLDIR } else { Join-Path $setup 'MSVC' }
    $Vcvars64 = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
}
$vcvars = $Vcvars64
$build = Join-Path $project 'build\windows-release'
$compat = Join-Path $build 'compat-include'

foreach ($required in @((Join-Path $project 'CMakeLists.txt'), $vcvars, $toolchain, (Join-Path $prefix 'include'))) {
    if (!(Test-Path -LiteralPath $required)) {
        throw "Required path missing: $required"
    }
}

Push-Location -LiteralPath $project
try {
    Write-Host '=== Loading MSVC x64 environment ===' -ForegroundColor Cyan
    $envLines = & cmd.exe /d /c ('call "{0}" >nul && set' -f $vcvars)
    if ($LASTEXITCODE -ne 0) { throw 'MSVC initialization failed.' }
    foreach ($line in $envLines) {
        if ($line -match '^([^=]+)=(.*)$') {
            [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
        }
    }
    $cl = (Get-Command cl.exe -ErrorAction Stop).Source
    $cmake = (Get-Command cmake.exe -ErrorAction Stop).Source
    $ninja = (Get-Command ninja.exe -ErrorAction Stop).Source
    $env:VCPKG_ROOT = $vcpkg
    $env:VCPKG_DEFAULT_TRIPLET = 'x64-windows'
    $env:PATH = "$prefix\bin;$env:PATH"

    # Fedora and vcpkg may use different stb header paths.
    # Supply a forwarding header in the build directory only if needed.
    New-Item -ItemType Directory -Force -Path $compat | Out-Null
    $flatStb = Join-Path $prefix 'include\stb_image.h'
    $nestedStb = Join-Path $prefix 'include\stb\stb_image.h'
    if ((Test-Path $flatStb) -and !(Test-Path $nestedStb)) {
        New-Item -ItemType Directory -Force -Path (Join-Path $compat 'stb') | Out-Null
        Set-Content -Encoding ASCII -LiteralPath (Join-Path $compat 'stb\stb_image.h') -Value '#include <stb_image.h>'
    } elseif ((Test-Path $nestedStb) -and !(Test-Path $flatStb)) {
        Set-Content -Encoding ASCII -LiteralPath (Join-Path $compat 'stb_image.h') -Value '#include <stb/stb_image.h>'
    } elseif (!(Test-Path $flatStb) -and !(Test-Path $nestedStb)) {
        throw 'stb_image.h not found in the standalone vcpkg installation.'
    }
    $env:INCLUDE = "$compat;$prefix\include;$env:INCLUDE"

    Write-Host '=== Configuring Windows x64 Release ===' -ForegroundColor Cyan
    $configure = @(
        '-S', $project,
        '-B', $build,
        '-G', 'Ninja',
        '-DCMAKE_BUILD_TYPE=Release',
        "-DCMAKE_MAKE_PROGRAM=$ninja",
        "-DCMAKE_C_COMPILER=$cl",
        "-DCMAKE_CXX_COMPILER=$cl",
        "-DCMAKE_TOOLCHAIN_FILE=$toolchain",
        '-DVCPKG_TARGET_TRIPLET=x64-windows',
        '-DVCPKG_MANIFEST_MODE=OFF'
    )
    & $cmake @configure
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed. See output above.' }

    Write-Host '=== Compiling Frontline 1944 ===' -ForegroundColor Cyan
    & $cmake --build $build --parallel 6
    if ($LASTEXITCODE -ne 0) { throw 'Build failed. See compiler output above.' }

    $exe = Join-Path $build 'frontline_1944.exe'
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Executable missing: $exe" }
    Write-Host "Build successful: $exe" -ForegroundColor Green
    if (!$NoRun) {
        Write-Host '=== Launching Frontline 1944 ===' -ForegroundColor Cyan
        # Current directory is the repository root for relative assets/shaders.
        & $exe @GameArgs
        if ($LASTEXITCODE -ne 0) { throw "Game exited with code $LASTEXITCODE" }
    }
} finally {
    Pop-Location
}
