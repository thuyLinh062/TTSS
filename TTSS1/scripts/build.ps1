
# Xac dinh thu muc goc TTS1
$ProjectDir = Split-Path -Parent $PSScriptRoot

# Tao thu muc build neu chua co
$BuildDir = Join-Path $ProjectDir "build"

if (!(Test-Path $BuildDir)) {
    New-Item -ItemType Directory -Path $BuildDir | Out-Null
}

# Danh sach file can bien dich
$TestFile = Join-Path $ProjectDir "tests/test_dot.cpp"
$ComputeFile = Join-Path $ProjectDir "dot_compute.cpp"
$MenuFile = Join-Path $ProjectDir "cli_menu.cpp"

# File dau ra
$OutputFile = Join-Path $BuildDir "test_dot.exe"

# Kiem tra file dau vao
$RequiredFiles = @($TestFile, $ComputeFile, $MenuFile)

foreach ($File in $RequiredFiles) {
    if (!(Test-Path $File)) {
        Write-Host "Khong tim thay file: $File" -ForegroundColor Red
        exit 1
    }
}

Write-Host "===== BUILD TEST DOT ====="

# Bien dich C++
g++ -O2 -fopenmp -std=c++17 `
    -I $ProjectDir `
    $TestFile `
    $ComputeFile `
    $MenuFile `
    -o $OutputFile

if ($LASTEXITCODE -ne 0) {
    Write-Host "BUILD THAT BAI!" -ForegroundColor Red
    exit 1
}

Write-Host "BUILD THANH CONG!" -ForegroundColor Green
Write-Host "File dau ra: $OutputFile"
