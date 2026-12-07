#include "dict_attack.hpp"
#include "sha256.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include <omp.h>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <sys/utsname.h>
#include <unistd.h>
#endif

using Clock = std::chrono::steady_clock;

// =====================================================================
// GHI NHAN MOI TRUONG CHAY THU NGHIEM (yeu cau bai tap: CPU, so loi, RAM,
// he dieu hanh, compiler, co toi uu, phien ban thu vien). Phan nay duoc
// bo sung vi ban goc cua test_benchmark.cpp chi in so CPU logic, chua ghi
// day du cac thong tin con lai. (Giong het logic ben TTSS1, duoc lap lai
// o day vi hai du an khong dung chung thu vien.)
// =====================================================================
static std::string detect_os() {
#ifdef _WIN32
    const char* os = std::getenv("OS");
    const char* arch = std::getenv("PROCESSOR_ARCHITECTURE");
    std::ostringstream oss;
    oss << (os ? os : "Windows") << " (" << (arch ? arch : "kiến trúc không xác định") << ")";
    return oss.str();
#else
    struct utsname uts;
    if (uname(&uts) == 0) {
        std::ostringstream oss;
        oss << uts.sysname << " " << uts.release << " (" << uts.machine << ")";
        return oss.str();
    }
    return "Không xác định được (uname thất bại)";
#endif
}

static std::string detect_cpu_name() {
#ifdef _WIN32
    const char* id = std::getenv("PROCESSOR_IDENTIFIER");
    return id ? std::string(id) : "Không xác định được (biến PROCESSOR_IDENTIFIER rỗng)";
#else
    std::ifstream cpuinfo("/proc/cpuinfo");
    std::string line;
    while (std::getline(cpuinfo, line)) {
        if (line.rfind("model name", 0) == 0) {
            const size_t pos = line.find(':');
            if (pos != std::string::npos) {
                std::string name = line.substr(pos + 1);
                const size_t start = name.find_first_not_of(" \t");
                return (start == std::string::npos) ? name : name.substr(start);
            }
        }
    }
    return "Không xác định được (không đọc được /proc/cpuinfo)";
#endif
}

static std::string detect_ram() {
#ifdef _WIN32
    MEMORYSTATUSEX status;
    status.dwLength = sizeof(status);
    if (GlobalMemoryStatusEx(&status)) {
        const double gib = static_cast<double>(status.ullTotalPhys) / (1024.0 * 1024.0 * 1024.0);
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << gib << " GiB";
        return oss.str();
    }
    return "Không xác định được";
#else
    const long pages = sysconf(_SC_PHYS_PAGES);
    const long page_size = sysconf(_SC_PAGE_SIZE);
    if (pages > 0 && page_size > 0) {
        const double gib = (static_cast<double>(pages) * static_cast<double>(page_size)) /
            (1024.0 * 1024.0 * 1024.0);
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << gib << " GiB";
        return oss.str();
    }
    return "Không xác định được";
#endif
}

static std::string detect_compiler() {
    std::ostringstream oss;
#if defined(_MSC_VER)
    oss << "MSVC (cl.exe), _MSC_VER=" << _MSC_VER;
#elif defined(__clang__)
    oss << "Clang " << __clang_major__ << "." << __clang_minor__ << "." << __clang_patchlevel__;
#elif defined(__GNUC__)
    oss << "GCC " << __GNUC__ << "." << __GNUC_MINOR__ << "." << __GNUC_PATCHLEVEL__;
#else
    oss << "Không xác định được trình biên dịch";
#endif
    return oss.str();
}

static void print_environment_report(std::ostream& os) {
    os << "========== MÔI TRƯỜNG CHẠY THỬ NGHIỆM ==========\n";
    os << "Hệ điều hành        : " << detect_os() << "\n";
    os << "CPU                 : " << detect_cpu_name() << "\n";
    os << "Số CPU logic        : " << std::thread::hardware_concurrency()
       << " (OpenMP nhìn thấy: " << omp_get_num_procs() << " lõi)\n";
    os << "RAM (ước tính)      : " << detect_ram() << "\n";
    os << "GPU                 : Không sử dụng - chương trình chỉ tính toán trên CPU\n"
       << "                      đa luồng thông qua OpenMP (không có phiên bản GPU).\n";
    os << "Trình biên dịch     : " << detect_compiler() << "\n";
    os << "Chuẩn C++           : __cplusplus = " << __cplusplus << "\n";
#ifdef _OPENMP
    os << "OpenMP              : được bật, mã phiên bản đặc tả _OPENMP = " << _OPENMP << "\n";
#else
    os << "OpenMP              : CẢNH BÁO - KHÔNG được bật khi biên dịch chương trình này!\n";
#endif
    os << "Thư viện băm        : SHA-256 tự cài đặt riêng (sha256.hpp), không phụ thuộc\n"
       << "                      thư viện mã hóa ngoài (không OpenSSL/libsodium).\n";
    os << "Cờ biên dịch (build): /O2 /openmp /EHsc /std:c++17\n"
       << "                      (dùng theo scripts/run_benchmark.ps1, không đổi theo máy)\n";
    os << "==================================================\n";
}

struct Statistics {
    double median = 0.0;
    double minimum = 0.0;
    double maximum = 0.0;
    double iqr = 0.0;
};

static double percentile(const std::vector<double>& sorted, double p) {
    if (sorted.empty()) return 0.0;
    const double pos = p * static_cast<double>(sorted.size() - 1);
    const size_t lo = static_cast<size_t>(std::floor(pos));
    const size_t hi = static_cast<size_t>(std::ceil(pos));
    const double fraction = pos - static_cast<double>(lo);
    return sorted[lo] * (1.0 - fraction) + sorted[hi] * fraction;
}

static Statistics calculate_statistics(std::vector<double> values) {
    Statistics s;
    if (values.empty()) return s;

    std::sort(values.begin(), values.end());
    s.minimum = values.front();
    s.maximum = values.back();
    s.median = percentile(values, 0.50);
    s.iqr = percentile(values, 0.75) - percentile(values, 0.25);
    return s;
}

// Sinh danh sach N "mat khau" gia lap (do dai 4-20 ky tu, bang chu+so), tai lap
// duoc theo seed, dung de do hieu nang doc lap voi wordlist that cua chuong trinh.
static void generate_words(
    uint64_t n,
    std::vector<std::string>& words,
    uint64_t seed = 42
) {
    static const char charset[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    const size_t charset_len = sizeof(charset) - 1;

    words.clear();
    words.resize(static_cast<size_t>(n));

    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> len_dist(4, 20);
    std::uniform_int_distribution<size_t> char_dist(0, charset_len - 1);

    for (uint64_t i = 0; i < n; ++i) {
        const int len = len_dist(rng);
        std::string w;
        w.resize(static_cast<size_t>(len));
        for (int c = 0; c < len; ++c) {
            w[static_cast<size_t>(c)] = charset[char_dist(rng)];
        }
        words[static_cast<size_t>(i)] = std::move(w);
    }
}

static std::vector<std::string_view> to_views(const std::vector<std::string>& words) {
    std::vector<std::string_view> v;
    v.reserve(words.size());
    for (const auto& w : words) v.emplace_back(w);
    return v;
}

static double measure_sequential(
    const std::vector<std::string_view>& words,
    const std::array<uint8_t, 32>& target_digest,
    int64_t& result
) {
    const auto start = Clock::now();
    result = attack_sequential(words, target_digest);
    const auto stop = Clock::now();
    return std::chrono::duration<double>(stop - start).count();
}

static double measure_openmp(
    const std::vector<std::string_view>& words,
    const std::array<uint8_t, 32>& target_digest,
    int threads,
    int64_t& result
) {
    omp_set_dynamic(0);
    omp_set_num_threads(threads);

    const auto start = Clock::now();
    result = attack_openmp(words, target_digest);
    const auto stop = Clock::now();
    return std::chrono::duration<double>(stop - start).count();
}

static void write_csv_header(std::ofstream& out) {
    out << "N,threads,run,seq_time,omp_time,speedup,efficiency_percent,"
           "omp_result,correct\n";
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    // Chuyen console Windows sang UTF-8 de in tieng Viet co dau khong bi loi font
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    std::vector<uint64_t> sizes = { 100000ULL, 500000ULL, 1000000ULL, 5000000ULL };
    int repetitions = 5;

    if (argc >= 5) {
        sizes.clear();
        try {
            for (int i = 1; i <= 4; ++i) {
                const unsigned long long value = std::stoull(argv[i]);
                if (value == 0) throw std::runtime_error("N phải lớn hơn 0");
                sizes.push_back(static_cast<uint64_t>(value));
            }
            if (argc >= 6) repetitions = std::stoi(argv[5]);
        }
        catch (...) {
            std::cerr << "Tham số không hợp lệ. Cách dùng: test_benchmark.exe [N1 N2 N3 N4 [số_lần]]\n";
            return 1;
        }
    }
    else if (argc == 2) {
        try {
            repetitions = std::stoi(argv[1]);
        }
        catch (...) {
            std::cerr << "Số lần lặp không hợp lệ.\n";
            return 1;
        }
    }

    if (repetitions < 5) {
        std::cerr << "Yêu cầu bài tập: mỗi cấu hình phải chạy ít nhất 5 lần.\n";
        return 1;
    }

    const std::vector<int> thread_counts = { 1, 2, 4, 8, 12 };
    const unsigned int hardware_threads = std::thread::hardware_concurrency();

    // Mat khau muc tieu CO CHU Y KHONG nam trong danh sach sinh ra (xem generate_words):
    // dung truong hop "khong tim thay" (quet toan bo N phan tu) lam khoi luong cong viec
    // chuan de do, tuong tu cach dot_product luon tinh toan tren toan bo N phan tu
    // (khong co duong thoat som nao lam sai lech phep so sanh giua cac lan chay).
    const std::string sentinel_password = "__TTSS2_BENCHMARK_SENTINEL_KHONG_TON_TAI__";
    std::array<uint8_t, 32> target_digest{};
    SHA256::hash_bytes(reinterpret_cast<const uint8_t*>(sentinel_password.data()),
        sentinel_password.size(), target_digest);

    std::ofstream csv("benchmark_raw.csv");
    if (!csv) {
        std::cerr << "Không tạo được benchmark_raw.csv\n";
        return 1;
    }
    csv << std::fixed << std::setprecision(10);
    write_csv_header(csv);

    // Ghi bao cao moi truong ra console VA ra file rieng (benchmark_environment.txt)
    // de luu lai cung voi benchmark_raw.csv, phuc vu yeu cau "ghi ro moi truong".
    print_environment_report(std::cout);
    {
        std::ofstream env_file("benchmark_environment.txt");
        if (env_file) {
            print_environment_report(env_file);
        }
        else {
            std::cerr << "Cảnh báo: không tạo được benchmark_environment.txt\n";
        }
    }

    std::cout << "\n========== THỬ NGHIỆM HIỆU NĂNG TẤN CÔNG TỪ ĐIỂN (SHA-256) ==========\n";
    std::cout << "Số lần lặp mỗi cấu hình : " << repetitions << '\n';
    std::cout << "Số CPU logic (hardware_concurrency): " << hardware_threads << '\n';
    std::cout << "Số CPU mà OpenMP nhìn thấy       : " << omp_get_num_procs() << '\n';
    std::cout << "Các mức thread                    : 1, 2, 4, 8, 12\n";
    std::cout << "Kịch bản đo                       : mật khẩu mục tiêu KHÔNG có trong"
                 " danh sách (quét toàn bộ N phần tử)\n";
    std::cout << "File dữ liệu kết quả              : benchmark_raw.csv\n";
    std::cout << "File môi trường                   : benchmark_environment.txt\n";

    for (uint64_t N : sizes) {
        std::cout << "\n-------------------------------------------------------\n";
        std::cout << "KÍCH THƯỚC N = " << N << " từ\n";

        std::cout << std::fixed << std::setprecision(6);

        std::vector<std::string> words;
        try {
            generate_words(N, words, 42);
        }
        catch (const std::bad_alloc&) {
            std::cerr << "Không đủ bộ nhớ để tạo dữ liệu N=" << N << '\n';
            return 2;
        }
        const std::vector<std::string_view> views = to_views(words);

        // =====================================================
        // 1. WARM-UP CAC CAU HINH TRUOC KHI DO CHINH THUC
        // =====================================================

        int64_t warmup_seq = -1;
        measure_sequential(views, target_digest, warmup_seq);

        for (int p : thread_counts) {
            int64_t warmup_omp = -1;
            measure_openmp(views, target_digest, p, warmup_omp);
        }

        // =====================================================
        // 2. KHOI TAO CAC VECTOR LUU THOI GIAN DO
        // =====================================================

        std::vector<double> seq_times;
        seq_times.reserve(static_cast<size_t>(repetitions));

        // Moi phan tu tuong ung voi mot muc thread:
        // omp_times[0] = 1 thread
        // omp_times[1] = 2 threads
        // omp_times[2] = 4 threads
        // omp_times[3] = 8 threads
        // omp_times[4] = 12 threads

        std::vector<std::vector<double>> omp_times(
            thread_counts.size()
        );

        std::vector<bool> all_correct(
            thread_counts.size(), true
        );

        for (auto& times : omp_times) {
            times.reserve(static_cast<size_t>(repetitions));
        }

        // =====================================================
        // 3. DO CAC CAU HINH THEO THU TU NGAU NHIEN
        // =====================================================

        int64_t reference = -1;

        for (int r = 0; r < repetitions; ++r) {

            // 0: Sequential
            // 1: OpenMP 1 thread
            // 2: OpenMP 2 threads
            // 3: OpenMP 4 threads
            // 4: OpenMP 8 threads
            // 5: OpenMP 12 threads

            std::vector<int> order;

            // 0 dai dien cho Sequential
            order.push_back(0);

            // Tu dong them cac cau hinh OpenMP
            for (size_t i = 0; i < thread_counts.size(); ++i) {
                order.push_back(static_cast<int>(i + 1));
            }

            // Su dung seed co the lap lai de ket qua thu tu
            // xao tron co tinh tai lap giua cac lan chay.
            std::mt19937 rng(
                static_cast<unsigned int>(42 + N + r)
            );

            std::shuffle(order.begin(), order.end(), rng);

            double seq_elapsed = 0.0;
            int64_t seq_result = -1;

            std::vector<double> current_omp_times(
                thread_counts.size(), 0.0
            );

            std::vector<int64_t> current_omp_results(
                thread_counts.size(), -1
            );

            // Thuc hien lan luot theo thu tu da xao tron.
            for (int config : order) {

                if (config == 0) {

                    // Do Sequential
                    seq_elapsed = measure_sequential(
                        views, target_digest, seq_result
                    );

                }
                else {

                    // Do OpenMP
                    const size_t index =
                        static_cast<size_t>(config - 1);

                    const int p = thread_counts[index];

                    current_omp_times[index] =
                        measure_openmp(
                            views,
                            target_digest,
                            p,
                            current_omp_results[index]
                        );
                }
            }

            // Luu ket qua Sequential cua luot hien tai.
            seq_times.push_back(seq_elapsed);
            reference = seq_result;

            // Luu ket qua OpenMP va kiem tra tinh dung dan.
            for (size_t i = 0; i < thread_counts.size(); ++i) {

                omp_times[i].push_back(
                    current_omp_times[i]
                );

                const bool correct = (seq_result == current_omp_results[i]);

                all_correct[i] =
                    all_correct[i] && correct;

                // Ghi ket qua tung lan chay vao CSV.
                const int p = thread_counts[i];

                const double speedup_run =
                    seq_elapsed / current_omp_times[i];

                const double efficiency_run =
                    speedup_run / p * 100.0;

                csv << N << ','
                    << p << ','
                    << (r + 1) << ','
                    << seq_elapsed << ','
                    << current_omp_times[i] << ','
                    << speedup_run << ','
                    << efficiency_run << ','
                    << current_omp_results[i] << ','
                    << (correct ? "true" : "false")
                    << '\n';
            }
        }

        // =====================================================
        // 4. TINH THONG KE CHO SEQUENTIAL
        // =====================================================

        const Statistics seq_stats =
            calculate_statistics(seq_times);

        std::cout << "\nSequential: median="
            << seq_stats.median
            << " s, min=" << seq_stats.minimum
            << " s, max=" << seq_stats.maximum
            << " s, IQR=" << seq_stats.iqr
            << " s (kết quả tìm kiếm = " << reference << ")\n";

        // =====================================================
        // 5. TINH THONG KE CHO CAC CAU HINH OPENMP
        // =====================================================

        std::cout << std::fixed << std::setprecision(6);

        std::cout << "\n" << std::left
            << std::setw(9) << "Threads"
            << std::setw(15) << "OMP median(s)"
            << std::setw(13) << "Speedup"
            << std::setw(17) << "Efficiency(%)"
            << std::setw(13) << "Min(s)"
            << std::setw(13) << "Max(s)"
            << "IQR(s)\n";

        for (size_t i = 0; i < thread_counts.size(); ++i) {

            const int p = thread_counts[i];

            const Statistics omp_stats =
                calculate_statistics(omp_times[i]);

            const double speedup =
                seq_stats.median / omp_stats.median;

            const double efficiency =
                speedup / p * 100.0;

            std::cout << std::left
                << std::setw(9) << p
                << std::setw(15) << omp_stats.median
                << std::setw(13) << speedup
                << std::setw(17) << efficiency
                << std::setw(13) << omp_stats.minimum
                << std::setw(13) << omp_stats.maximum
                << omp_stats.iqr << '\n';

            if (!all_correct[i]) {
                std::cerr
                    << "CẢNH BÁO: Kết quả OpenMP không khớp Sequential tại N="
                    << N << ", threads=" << p << '\n';

                return 3;
            }
        }
    }

    csv.close();
    std::cout << "\nĐã hoàn thành. Dữ liệu chi tiết được lưu trong benchmark_raw.csv\n";
    std::cout << "Lưu ý: thời gian trên chỉ đo phần tính toán tấn công từ điển (băm + so sánh); "
                 "không bao gồm sinh dữ liệu và đọc/ghi file. Mật khẩu mục tiêu được chọn KHÔNG\n"
                 "có trong danh sách để mỗi lần chạy đều phải quét toàn bộ N phần tử, đảm bảo\n"
                 "phép so sánh Sequential/OpenMP công bằng và không phụ thuộc vị trí tìm thấy.\n";
    return 0;
}