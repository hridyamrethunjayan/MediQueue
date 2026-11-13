$ErrorActionPreference = 'Stop'
if (-not $env:VCPKG_ROOT) { throw 'Set VCPKG_ROOT to your vcpkg folder first.' }
if (-not (Test-Path "$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake")) { throw 'vcpkg CMake toolchain was not found. Install/bootstrap vcpkg first.' }
cmake --preset windows-release
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
cmake --build --preset windows-release
if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
Write-Host 'MediQueue build completed.' -ForegroundColor Green
