$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
Set-Location $projectRoot
$exe = Join-Path $projectRoot 'build\Release\mediqueue.exe'
if (-not (Test-Path $exe)) { throw 'Executable not found. Run scripts/setup-windows.ps1 first.' }
$dataDir = if ($env:MEDIQUEUE_DATA_DIR) {
    if ([IO.Path]::IsPathRooted($env:MEDIQUEUE_DATA_DIR)) { $env:MEDIQUEUE_DATA_DIR } else { Join-Path $projectRoot $env:MEDIQUEUE_DATA_DIR }
} else { Join-Path $projectRoot 'database' }
if (-not (Test-Path (Join-Path $dataDir 'mediqueue.db')) -or -not (Test-Path (Join-Path $dataDir '.initialized'))) {
    $admin = Read-Host 'Create the admin password (minimum 10 characters)' -AsSecureString
    $demo = Read-Host 'Create the shared demo doctor password (minimum 10 characters)' -AsSecureString
    function Convert-SecureToPlain($secure) {
        $ptr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secure)
        try { return [Runtime.InteropServices.Marshal]::PtrToStringBSTR($ptr) }
        finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($ptr) }
    }
    $env:MEDIQUEUE_ADMIN_PASSWORD = Convert-SecureToPlain $admin
    $env:MEDIQUEUE_DEMO_PASSWORD = Convert-SecureToPlain $demo
}
& $exe
