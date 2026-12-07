# BẢNG PHÂN CÔNG NHIỆM VỤ PROJECT TÍNH TOÁN SONG SONG (CONTRIBUTIONS)

**Dự án:** Tính toán song song | **Nhóm:** 10

---

## 1. Bảng phân công vai trò, nhiệm vụ và sản phẩm bàn giao

| Thành viên & Vai trò | Nhiệm vụ kỹ thuật chi tiết | Sản phẩm bàn giao (Deliverables) | Tỷ lệ |
| :--- | :--- | :--- | :---: |
| **Thành viên 1**<br>**Phạm Ngọc Khương**<br>MSSV: `202418927` | • **Cài đặt thuật toán:** Xây dựng phiên bản tuần tự (Sequential) và song song (OpenMP) cho Bài 1 (`dot_compute.cpp`) và Bài 2 (`dict_compute.cpp`).<br>• **Cài đặt SHA-256:** Tự cài đặt bằng C++ thuần tệp `TTSS2/sha256.hpp` theo đặc tả [NIST FIPS 180-4](https://nvlpubs.nist.gov/nistpubs/fips/nist.fips.180-4.pdf). Kết quả băm được kiểm chứng bằng các vector chuẩn (`test t01–t07`). Dùng bộ đệm trên stack (`stack_buf`) để không cấp phát heap trong vùng song song OpenMP.<br>• **Tách thời gian thực thi:** Đo riêng 3 phần: `T_init` (khởi tạo), `T_IO` (đọc/ghi file), `T_compute` (tính toán).<br>• **Tính chỉ số:** Hàm `calc_metrics` tính Speedup và Efficiency trong chương trình; xuất kết quả ra CSV.<br>• **Cấu hình Compiler:** Cấu hình dự án Visual Studio, biên dịch và thử nghiệm các cờ `/O2`, `/openmp`, `/EHsc`, `/std:c++17` trên MSVC. | • Mã nguồn C++ hoàn chỉnh (`TTSS1`, `TTSS2`, `sha256.hpp`) có đo thời gian theo từng phần.<br>• Giao diện CLI và menu tương tác (`cli_menu.cpp`, `dict_menu.cpp`).<br>• Từ điển mẫu `wordlist.txt`.<br>• Cấu hình dự án Visual Studio và OpenMP. | **34%** |
| **Thành viên 2**<br>**Trần Thùy Linh**<br>MSSV: `202418935` | •  Xây dựng bộ kiểm thử: `test_dot.cpp` (34 test) và `test_dict.cpp` (33 test).<br>• **Chuẩn bị dữ liệu đo:** Bài 1 dùng 3 kích thước vector. Bài 2 dùng 4 kích thước từ điển, sinh tự động bằng `generate_words` (`seed 42`) trong `test_benchmark.cpp`; mật khẩu đích không có trong từ điển (trường hợp xấu nhất).<br>• **Ghi nhận môi trường:** Thu thập thông số CPU, RAM, OS, phiên bản compiler, OpenMP vào `benchmark_environment.txt`.<br>• **Thực nghiệm:** Viết script chạy tự động. Mỗi cấu hình ($\text{số luồng} \times \text{kích thước}$) chạy 1 lần warm-up, sau đó đo 5 lần, thứ tự cấu hình được xáo trộn.<br>• **Xử lý thống kê:** Tính Median và IQR; tính Speedup $S(p)$ và Efficiency $E(p)$ trên dữ liệu benchmark; vẽ biểu đồ. | • Script build, test, benchmark (`build.ps1`, `run_tests.ps1`, `run_benchmark.ps1`).<br>• Bộ Unit Test tự động (`test_dot.cpp`, `test_dict.cpp`) và chương trình đo `test_benchmark.cpp`.<br>• File dữ liệu thô `benchmark_raw.csv`, `benchmark_environment.txt`.<br>• Bộ biểu đồ Speedup/Efficiency (`plot_results.py` $\rightarrow$ `plots/*.png`). | **33%** |
| **Thành viên 3**<br>**Nguyễn Phạm Thu Uyên**<br>MSSV: `202419015` | • **Thiết kế PCAM:** Trình bày 4 bước PCAM (Partitioning, Communication, Agglomeration, Mapping) cho cả 2 bài toán.<br>• **Phân tích kết quả:** Phân tích `T_compute` so với `T_IO`. Giải thích vì sao Speedup đạt hoặc không đạt như kỳ vọng: TTSS1 *memory-bound* (nghẽn băng thông bộ nhớ), TTSS2 *compute-bound* (giới hạn bởi phần tuần tự và chi phí tạo, đồng bộ luồng).<br>• **Hoàn thiện tài liệu:** Tổng hợp bảng số liệu; chỉnh sửa `README.md`; soạn `AI_USAGE.md`, `CONTRIBUTIONS.md`; hoàn thiện báo cáo, slide. | • Báo cáo Bài tập lớn hoàn chỉnh.<br>• Slide.<br>• Tài liệu dự án (`README.md`, `AI_USAGE.md`, `CONTRIBUTIONS.md`). | **33%** |

---

## 2. Xác nhận của các thành viên

Tất cả thành viên xác nhận bảng phân công và tỷ lệ đóng góp trên. Mọi thành viên đều hiểu toàn bộ mã nguồn và sẵn sàng bảo vệ đồ án.