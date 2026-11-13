$ErrorActionPreference = 'Stop'
ctest --preset windows-release
if ($LASTEXITCODE -ne 0) { throw 'One or more tests failed.' }
Write-Host 'MediQueue tests passed.' -ForegroundColor Green
