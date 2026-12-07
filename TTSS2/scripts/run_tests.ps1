# ==========================================
# RUN TESTS - TTSS2
# Tu dong bien dich va chay test_dot
# ==========================================

$ProjectDir = Split-Path -Parent $PSScriptRoot

$TestFile    = Join-Path $ProjectDir "tests\test_dict.cpp"
$ComputeFile = Join-Path $ProjectDir "dict_compute.cpp"
$MenuFile    = Join-Path $ProjectDir "dict_menu.cpp"

$BuildDir = Join-Path $ProjectDir "build\test_dict"
$TestExe  = Join-Path $BuildDir "test_dict.exe"

# Kiem tra cac file nguon
$RequiredFiles = @($TestFile, $ComputeFile, $MenuFile)

foreach ($File in $RequiredFiles) {
    if (!(Test-Path $File)) {
        Write-Host "Khong tim thay file: $File" -ForegroundColor Red
        exit 1
    }
}

# Tao thu muc build
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

# Nap moi truong MSVC neu chua co cl.exe
if (-not (Get-Command "cl.exe" -ErrorAction SilentlyContinue)) {

    $VcvarsPath = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"

    if (!(Test-Path $VcvarsPath)) {
        Write-Host "Khong tim thay vcvars64.bat!" -ForegroundColor Red
        Write-Host "Hay mo x64 Native Tools Command Prompt for VS."
        exit 1
    }

    Write-Host "Dang nap moi truong MSVC x64..." -ForegroundColor Yellow

    cmd.exe /c "`"$VcvarsPath`" && set" | ForEach-Object {
        if ($_ -match "^(.*?)=(.*)$") {
            [System.Environment]::SetEnvironmentVariable(
                $matches[1], $matches[2], "Process"
            )
        }
    }
}

if (-not (Get-Command "cl.exe" -ErrorAction SilentlyContinue)) {
    Write-Host "Khong the khoi tao trinh bien dich MSVC!" -ForegroundColor Red
    exit 1
}

Write-Host "`n===================================="
Write-Host "             BUILD TEST"
Write-Host "===================================="

Push-Location $ProjectDir

cl.exe /nologo /O2 /openmp /EHsc /std:c++17 `
    /I. `
    tests\test_dict.cpp `
    dict_compute.cpp `
    dict_menu.cpp `
    "/Fo$BuildDir/" `
    "/Fe$TestExe"

$BuildExitCode = $LASTEXITCODE

if ($BuildExitCode -ne 0) {
    Pop-Location
    Write-Host "`nBUILD TEST THAT BAI!" -ForegroundColor Red
    exit 1
}

Write-Host "`nBUILD TEST THANH CONG!" -ForegroundColor Green

Write-Host "`n===================================="
Write-Host "             RUN TESTS"
Write-Host "===================================="

& $TestExe
$TestExitCode = $LASTEXITCODE

Pop-Location

if ($TestExitCode -ne 0) {
    Write-Host "`nCO TEST THAT BAI!" -ForegroundColor Red
    exit $TestExitCode
}

Write-Host "`n===================================="
Write-Host "        TAT CA TEST THANH CONG"
Write-Host "====================================" -ForegroundColor Green

exit 0