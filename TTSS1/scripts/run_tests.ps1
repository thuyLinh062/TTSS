#powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1
#.\scripts\run_tests.ps1

# ==========================================
# RUN TESTS - TTS1
# ==========================================
# 1. Xac dinh thu muc goc TTS1
$ProjectDir = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)

# 2. Duong dan den build script va file exe
$BuildScript = Join-Path $ProjectDir "scripts/build.ps1"
$TestExe = Join-Path $ProjectDir "build/test_dot.exe"

Write-Host "===================================="
Write-Host "         KIEM THU TTS1"
Write-Host "===================================="

# 3. Build chuong trinh kiem thu
Write-Host "`n[1] BIEN DICH CHUONG TRINH..."

& $BuildScript

if ($LASTEXITCODE -ne 0) {
    Write-Host "BUILD THAT BAI!" -ForegroundColor Red
    exit 1
}

# 4. Kiem tra file exe
if (!(Test-Path $TestExe)) {
    Write-Host "Khong tim thay test_dot.exe!" -ForegroundColor Red
    exit 1
}

# 5. Chay bo kiem thu
Write-Host "`n[2] BAT DAU CHAY CAC TEST..."

& $TestExe

# 6. Kiem tra trang thai ket thuc
if ($LASTEXITCODE -ne 0) {
    Write-Host "`nKIEM THU THAT BAI HOAC CHUONG TRINH BI LOI!" -ForegroundColor Red
    exit 1
}

Write-Host "`n===================================="
Write-Host "         HOAN THANH KIEM THU"
Write-Host "====================================" -ForegroundColor Green
