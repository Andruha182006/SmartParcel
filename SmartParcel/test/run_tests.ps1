# Host-юніт-тести прошивки SmartParcel для Windows.
# Нативно gcc у Windows зазвичай немає — тому запускайте у WSL:
#   wsl bash ./test/run_tests.sh
# Або якщо стоїть gcc у PATH (MSYS2/MinGW):
#   .\test\run_tests.ps1

$ErrorActionPreference = "Stop"
Push-Location (Join-Path $PSScriptRoot "..")

$cc = if ($env:CC) { $env:CC } else { "gcc" }
$out = "build-test"
New-Item -ItemType Directory -Force -Path $out | Out-Null

$src = "main/nmea.c main/bmp280.c main/imu.c main/telemetry.c"
$tests = @("test_nmea", "test_bmp280", "test_imu", "test_telemetry")

$fail = $false
foreach ($t in $tests) {
    Write-Host "== compiling $t =="
    & $cc -O1 -g -Wall -Wextra -Werror -std=gnu11 `
        -I main -I test -I test/unity -I test/stubs `
        $src.Split() "test/unity/unity.c" "test/$t.c" `
        -lm -o "$out/$t.exe"
    if ($LASTEXITCODE -ne 0) { $fail = $true; continue }

    Write-Host "== running $t =="
    & "$out/$t.exe" | Select-Object -Last 5
    if ($LASTEXITCODE -ne 0) { $fail = $true }
}

Pop-Location
if ($fail) { Write-Host "== UNIT TESTS FAILED =="; exit 1 }
Write-Host "== ALL UNIT TESTS PASSED =="