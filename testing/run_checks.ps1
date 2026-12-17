$ErrorActionPreference = "Stop"
$TestingDir = $PSScriptRoot
$RepoRoot   = Split-Path -Parent $TestingDir
$ReportsDir = Join-Path $TestingDir "reports"

New-Item -ItemType Directory -Force -Path $ReportsDir | Out-Null

$cppcheck = "$env:USERPROFILE\.platformio\packages\tool-cppcheck\cppcheck.exe"
if (-not (Test-Path $cppcheck)) {
    throw "PlatformIO cppcheck not found at $cppcheck"
}

Write-Host "=== Static Code Analysis (All 4 Nodes + Shared Logic) ===" -ForegroundColor Cyan
& $cppcheck `
    --enable=warning,style,performance,portability `
    --suppress=missingIncludeSystem `
    --inline-suppr `
    (Join-Path $RepoRoot "node-bathroom\src") `
    (Join-Path $RepoRoot "node-bedroom\src") `
    (Join-Path $RepoRoot "node-kitchen\src") `
    (Join-Path $RepoRoot "node-living-room\src") `
    (Join-Path $TestingDir "lib") `
    (Join-Path $TestingDir "test") 2>&1 | Tee-Object -FilePath (Join-Path $ReportsDir "cppcheck_all_nodes.txt")

Write-Host "`n=== Universal Unity Unit Tests (native) ===" -ForegroundColor Cyan
pio test -d $TestingDir -e native | Tee-Object -FilePath (Join-Path $ReportsDir "unit_test_all_nodes.txt")
