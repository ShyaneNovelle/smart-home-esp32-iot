$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path "reports" | Out-Null

$cppcheck = "$env:USERPROFILE\.platformio\packages\tool-cppcheck\cppcheck.exe"
if (-not (Test-Path $cppcheck)) {
    throw "PlatformIO cppcheck not found at $cppcheck"
}

Write-Host "=== Static Code Analysis (All 4 Nodes + Shared Logic) ===" -ForegroundColor Cyan
& $cppcheck `
    --enable=warning,style,performance,portability `
    --suppress=missingIncludeSystem `
    --inline-suppr `
    node-bathroom\src `
    node-bedroom\src `
    node-kitchen\src `
    node-living-room\src `
    unit_tests\lib `
    unit_tests\test 2>&1 | Tee-Object -FilePath "reports\cppcheck_all_nodes.txt"

Write-Host "`n=== Universal Unity Unit Tests (native) ===" -ForegroundColor Cyan
pio test -d unit_tests -e native | Tee-Object -FilePath "reports\unit_test_all_nodes.txt"
