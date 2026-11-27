# Xac dinh thu muc goc TTSS1
$ProjectDir = Split-Path -Parent $PSScriptRoot

# Tao thu muc build neu chua co
$BuildDir = Join-Path $ProjectDir "build"
if (!(Test-Path $BuildDir)) {
    New-Item -ItemType Directory -Path $BuildDir | Out-Null
}

# Danh sach file can bien dich
$TestFile    = Join-Path $ProjectDir "tests\test_dot.cpp"
$ComputeFile = Join-Path $ProjectDir "dot_compute.cpp"
$MenuFile    = Join-Path $ProjectDir "cli_menu.cpp"

# File dau ra
$OutputFile  = Join-Path $BuildDir "test_dot.exe"

# Kiem tra file dau vao
$RequiredFiles = @($TestFile, $ComputeFile, $MenuFile)
foreach ($File in $RequiredFiles) {
    if (!(Test-Path $File)) {
        Write-Host "Khong tim thay file: $File" -ForegroundColor Red
        exit 1
    }
}

# Tu dong nap moi truong MSVC x64 neu chua co cl.exe trong PATH
if (-not (Get-Command "cl.exe" -ErrorAction SilentlyContinue)) {
    $VcvarsPath = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
    if (Test-Path $VcvarsPath) {
        Write-Host "Dang nap moi truong MSVC x64..." -ForegroundColor Yellow
        cmd.exe /c "`"$VcvarsPath`" && set" | ForEach-Object {
            if ($_ -match "^(.*?)=(.*)$") {
                [System.Environment]::SetEnvironmentVariable($matches[1], $matches[2], "Process")
            }
        }
    } else {
        Write-Host "Khong tim thay vcvars64.bat. Hay mo x64 Native Tools Command Prompt!" -ForegroundColor Red
        exit 1
    }
}

Write-Host "===== BUILD TEST DOT (MSVC cl.exe x64) =====" -ForegroundColor Cyan

# Chuyen vao thu muc goc truoc de duong dan /Fo va /Fe ngan gon, khong bi loi ngoac kep
Push-Location $ProjectDir

# Tao thu muc con build\test_dot cho gon
$ObjDir = "build\test_dot\"
if (!(Test-Path $ObjDir)) {
    New-Item -ItemType Directory -Path $ObjDir | Out-Null
}

cl.exe /nologo /O2 /openmp /EHsc /std:c++17 `
    /I. `
    tests\test_dot.cpp `
    dot_compute.cpp `
    cli_menu.cpp `
    "/Fo$ObjDir" `
    "/Fe$OutputFile"

$BuildExitCode = $LASTEXITCODE

if ($BuildExitCode -ne 0) {
    Pop-Location
    Write-Host "BUILD THAT BAI!" -ForegroundColor Red
    exit 1
}

Write-Host "BUILD THANH CONG!" -ForegroundColor Green
Write-Host "File dau ra: $OutputFile`n"

# Chay bo kiem thu ngay tai thu muc goc ProjectDir
Write-Host "===== CHAY BO KIEM THU =====" -ForegroundColor Cyan
& $OutputFile
$TestExitCode = $LASTEXITCODE

Pop-Location
exit $TestExitCode