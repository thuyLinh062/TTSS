# TTSS - Bài tập Tính toán song song (OpenMP)

* **TTSS1 (`dot_product`)**: Tính tích vô hướng hai vector kích thước lớn $N$, hỗ trợ chạy tuần tự (`seq`) và song song (`omp`).

* **TTSS2 (`dict_attack`)**: Tấn công từ điển dò mã băm **SHA-256**, hỗ trợ chạy tuần tự (`seq`) và song song (`omp`).

## 📂 Cấu trúc thư mục dự án

```
TTSS/
├── TTSS.slnx                  # Visual Studio Solution
├── wordlist.txt               # Tập từ điển mẫu dùng chung
├── TTSS1/                     # Bài toán 1: Tích vô hướng (Dot Product)
│   ├── dot_product.hpp/.cpp   # Khai báo & hàm giao tiếp thuật toán
│   ├── dot_compute.cpp        # Cài đặt tuần tự (seq) & song song (OpenMP)
│   ├── cli_menu.cpp           # Giao diện menu tương tác dòng lệnh
│   ├── tests/                 # Unit tests (test_dot.cpp, test_benchmark.cpp)
│   ├── scripts/               # Script tự động test, benchmark & vẽ biểu đồ
│   ├── plots/                 # Biểu đồ kết quả hiệu năng (PNG)
│   ├── benchmark_raw.csv      # Dữ liệu đo hiệu năng thô
│   └── benchmark_environment.txt # Thông số phần cứng máy đo
└── TTSS2/                     # Bài toán 2: Tấn công từ điển SHA-256
    ├── sha256.hpp             # Cài đặt thuật toán băm SHA-256
    ├── dict_attack.hpp/.cpp   # Khai báo & hàm giao tiếp tấn công từ điển
    ├── dict_compute.cpp       # Cài đặt dò tìm tuần tự & song song (OpenMP)
    ├── dict_menu.cpp          # Giao diện menu tương tác dòng lệnh
    ├── wordlist.txt           # Bộ từ điển kiểm thử
    ├── tests/                 # Unit tests
    ├── scripts/               # Script tự động test, benchmark & vẽ biểu đồ
    ├── plots/                 # Biểu đồ kết quả hiệu năng (PNG)
    ├── benchmark_raw.csv      # Dữ liệu đo hiệu năng thô
    └── benchmark_environment.txt # Thông số phần cứng máy đo


```

## ⚙️ Kỹ thuật song song & Thực nghiệm

* **TTSS1 (Parallel Dot Product):** Phân chia vòng lặp tính tích từng phần tử trên $P$ luồng bằng `#pragma omp parallel for reduction(+:sum)` nhằm loại bỏ xung đột ghi nhớ (race condition) và tối ưu hóa cộng dồn cục bộ.

* **TTSS2 (Parallel Dictionary Attack):** Chia không gian tìm kiếm trên tập từ điển cho các luồng độc lập; tích hợp cờ báo hiệu dừng sớm (early termination) ngay khi một luồng tìm thấy mật khẩu trùng khớp với mã băm SHA-256 mục tiêu.

* **Chỉ số đánh giá:** Đo thời gian thực thi qua nhiều kích thước dữ liệu ($N$) và số luồng ($P$), từ đó tính hệ số tăng tốc ($S_p = \frac{T_1}{T_p}$) và hiệu suất song song ($E_p = \frac{S_p}{p}$). Chi tiết cấu hình phần cứng đo đạc được lưu tại `benchmark_environment.txt`.

## 🛠️ Yêu cầu môi trường và hướng dẫn cài đặt

### 1. Yêu cầu hệ thống

Dự án được phát triển và kiểm thử trên môi trường Windows với các công cụ:

* **Hệ điều hành:** Windows 10/11 (64-bit).

* **IDE:** Microsoft Visual Studio 2022 / 2026 Community.

* **Trình biên dịch:** MSVC (`cl.exe`).

* **Thư viện song song:** OpenMP.

* **Shell:** Windows PowerShell.

### 2. Cài đặt môi trường

**Bước 1: Cài đặt Microsoft Visual Studio**

Tải Visual Studio Community tại: https://visualstudio.microsoft.com/vs/community/

Trong quá trình cài đặt, chọn workload **`Desktop development with C++`** và đảm bảo đã tích chọn:

* MSVC C++ x64/x86 Build Tools.

* Windows SDK.

* Công cụ hỗ trợ phát triển C++.

**Bước 2: Kiểm tra đường dẫn Visual Studio (`vcvars64.bat`)**

Các script build tự động của dự án sử dụng đường dẫn Visual Studio cố định:

```
C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat


```

Nếu Visual Studio trên máy bạn cài ở ổ đĩa khác hoặc dùng phiên bản khác,  mở và cập nhật lại biến `$VcvarsPath` trong 4 tệp sau:

* `TTSS1/scripts/run_tests.ps1` và `TTSS1/scripts/run_benchmark.ps1`

* `TTSS2/scripts/run_tests.ps1` và `TTSS2/scripts/run_benchmark.ps1`

## 🚀 Hướng dẫn biên dịch và chạy chương trình

### Cách 1: Chạy trực tiếp bằng Visual Studio (Menu tương tác)

1. Mở tệp **`TTSS.slnx`** bằng Visual Studio.

2. Trên thanh công cụ, chọn cấu hình **`Release`** và nền tảng **`x64`** (đảm bảo đã bật tùy chọn `/openmp` trong *Project Properties* $\rightarrow$ *C/C++* $\rightarrow$ *Language* $\rightarrow$ *Open MP Support*).

3. Nhấn **`Ctrl + Shift + B`** để biên dịch toàn bộ Solution.

4. Chạy trực tiếp tệp thực thi `.\x64\Release\TTSS1.exe` hoặc `.\x64\Release\TTSS2.exe` để mở menu tương tác.

### Cách 2: Chạy kiểm thử và Benchmark tự động qua PowerShell

Mở PowerShell và **di chuyển vào thư mục bài toán tương ứng** (`TTSS1` hoặc `TTSS2`):

```
cd TTSS1   # Hoặc: cd TTSS2


```

**1. Chạy kiểm thử tính đúng đắn (Unit Tests):**

```
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\run_tests.ps1


```

**2. Chạy benchmark đo hiệu năng:**

```
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\run_benchmark.ps1


```

*(Kết quả đo được tự động xuất ra tệp `benchmark_raw.csv` ngay trong thư mục `TTSS1` hoặc `TTSS2`.)*

## 📊 Vẽ biểu đồ kết quả benchmark

### Chuẩn bị thư viện Python

```
python -m pip install matplotlib


```

### Cách chạy

Tại thư mục `TTSS1` (hoặc `TTSS2`), chạy lệnh:

```
python .\scripts\plot_results.py --csv .\benchmark_raw.csv --out .\plots


```

*(Hoặc chạy ngắn gọn: `python .\scripts\plot_results.py`)*

### Kết quả xuất ra (trong thư mục `plots/`)

* `plots/time_vs_N.png`: Biểu đồ thời gian thực thi theo kích thước dữ liệu đầu vào $N$.

* `plots/speedup_vs_threads.png`: Biểu đồ hệ số tăng tốc ($S_p$) theo số luồng.

* `plots/efficiency_vs_threads.png`: Biểu đồ hiệu suất song song ($E_p$) theo số luồng.

## ⚠️ Lưu ý khi chạy trên máy tính khác

* Dự án sử dụng MSVC và OpenMP để biên dịch chương trình song song.

* Không sử dụng MinGW g++ để chạy trực tiếp các script build hiện tại.

* Cần cài đặt đầy đủ Visual Studio C++ Build Tools trước khi thực hiện build.

* Đường dẫn Visual Studio trong script hiện được cấu hình cố định. Người dùng cần kiểm tra và cập nhật đường dẫn nếu môi trường cài đặt khác với môi trường phát triển ban đầu.

* Kết quả benchmark được xuất ra file benchmark_raw.csv sau khi chương trình chạy thành công.