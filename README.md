# TTSS - Bai tap Tinh toan song song (OpenMP)

- **TTSS1**: Tinh tich vo huong hai vector (dot_product) ho tro tuan tu (seq) va song song (omp).
- **TTSS2**: Tan cong tu dien do ma bam SHA-256 (dict_attack) ho tro tuan tu (seq) va song song (omp).

## Cach chay
1. Mo TTSS.sln bang Visual Studio, chon cau hinh **Release | x64** va bat OpenMP (/openmp).
2. Nhan Ctrl + Shift + B de bien dich.
3. Chay truc tiep .\x64\Release\TTSS1.exe hoac .\x64\Release\TTSS2.exe de mo menu tuong tac.

## Yêu cầu môi trường và hướng dẫn cài đặt

### 1. Yêu cầu hệ thống

Dự án được phát triển và kiểm thử trên môi trường Windows với các công cụ:

- **Hệ điều hành:** Windows 10/11 (64-bit).
- **IDE:** Microsoft Visual Studio 2026 Community.
- **Trình biên dịch:** MSVC (`cl.exe`).
- **Thư viện song song:** OpenMP.
- **Shell:** Windows PowerShell.

### 2. Cài đặt môi trường

**Bước 1: Cài đặt Microsoft Visual Studio**

Tải Visual Studio Community tại:

https://visualstudio.microsoft.com/vs/community/

Trong quá trình cài đặt, chọn workload:

`Desktop development with C++`

Đảm bảo đã cài đặt các thành phần:
- MSVC C++ x64/x86 Build Tools.
- Windows SDK.
- Công cụ hỗ trợ phát triển C++.

**Bước 2: Kiểm tra đường dẫn Visual Studio**

Hai script build của dự án sử dụng đường dẫn Visual Studio cố định:

```text
C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat
```

Do đó, để chạy trực tiếp mà không chỉnh sửa mã nguồn, cần cài Visual Studio đúng phiên bản và vị trí trên.

Nếu Visual Studio được cài ở vị trí khác hoặc sử dụng phiên bản khác, cần cập nhật biến `$VcvarsPath` trong hai file:
- `scripts/run_tests.ps1`
- `scripts/run_benchmark.ps1`

để trỏ đến đúng file `vcvars64.bat` trên máy tính.

### 3. Hướng dẫn chạy chương trình

Mở PowerShell tại thư mục gốc của dự án.

**Chạy kiểm thử tính đúng đắn:**

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\run_tests.ps1
```

**Chạy benchmark đo hiệu năng:**

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\run_benchmark.ps1
```

Nếu PowerShell không cho phép thực thi script, có thể sử dụng tham số `-ExecutionPolicy Bypass` như các lệnh trên để bỏ qua chính sách thực thi trong phiên chạy đó.

### 4. Lưu ý khi chạy trên máy tính khác

- Dự án sử dụng MSVC và OpenMP để biên dịch chương trình song song.
- Không sử dụng MinGW g++ để chạy trực tiếp các script build hiện tại.
- Cần cài đặt đầy đủ Visual Studio C++ Build Tools trước khi thực hiện build.
- Đường dẫn Visual Studio trong script hiện được cấu hình cố định. Người dùng cần kiểm tra và cập nhật đường dẫn nếu môi trường cài đặt khác với môi trường phát triển ban đầu.
- Kết quả benchmark được xuất ra file `benchmark_raw.csv` sau khi chương trình chạy thành công.

## Vẽ biểu đồ kết quả benchmark

### Chuẩn bị
```powershell
python -m pip install matplotlib
```

### Cách chạy
```powershell
python .\scripts\plot_results.py --csv .\benchmark_raw.csv --out .\plots
```

*(Hoặc chạy ngắn gọn: `python .\scripts\plot_results.py`)*

### Kết quả xuất ra
* `plots/time_vs_N.png`
* `plots/speedup_vs_threads.png`
* `plots/efficiency_vs_threads.png`