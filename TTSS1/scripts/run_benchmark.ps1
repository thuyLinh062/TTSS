
# ==========================================
# RUN BENCHMARK - TTSS1
# Tu dong bien dich va chay benchmark
# ==========================================

$ProjectDir = Split-Path -Parent $PSScriptRoot

$BenchmarkFile = Join-Path $ProjectDir "tests\test_benchmark.cpp"
$ComputeFile   = Join-Path $ProjectDir "dot_compute.cpp"

$BuildDir    = Join-Path $ProjectDir "build\test_benchmark"
$BenchmarkExe = Join-Path $BuildDir "test_benchmark.exe"

# Kiem tra file nguon
$RequiredFiles = @($BenchmarkFile, $ComputeFile)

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
Write-Host "          BUILD BENCHMARK"
Write-Host "===================================="

Push-Location $ProjectDir

cl.exe /nologo /O2 /openmp /EHsc /std:c++17 `
    /I. `
    tests\test_benchmark.cpp `
    dot_compute.cpp `
    "/Fo$BuildDir/" `
    "/Fe$BenchmarkExe"

$BuildExitCode = $LASTEXITCODE

if ($BuildExitCode -ne 0) {
    Pop-Location
    Write-Host "`nBUILD BENCHMARK THAT BAI!" -ForegroundColor Red
    exit 1
}

Write-Host "`nBUILD BENCHMARK THANH CONG!" -ForegroundColor Green

Write-Host "`n===================================="
Write-Host "          RUN BENCHMARK"
Write-Host "===================================="

# Chay tai thu muc goc de CSV duoc tao tai TTSS1
& $BenchmarkExe @args
$BenchmarkExitCode = $LASTEXITCODE

Pop-Location

if ($BenchmarkExitCode -ne 0) {
    Write-Host "`nBENCHMARK THAT BAI!" -ForegroundColor Red
    exit $BenchmarkExitCode
}

Write-Host "`n===================================="
Write-Host "       BENCHMARK HOAN THANH"
Write-Host "====================================" -ForegroundColor Green

exit 0
