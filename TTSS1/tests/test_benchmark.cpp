#include "dot_product.hpp"

#include <algorithm>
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
#include <thread>
#include <vector>
#include <omp.h>

#ifdef _WIN32
// QUAN TRONG: windows.h mac dinh dinh nghia 2 macro "min" va "max" (kieu C
// cu), se de giao vao bat ky cho nao go "min"/"max" trong file nay - ke ca
// ben trong std::max(...)/std::min(...), gay loi bien dich sai cu phap.
// NOMINMAX phai duoc #define TRUOC khi include windows.h de tat 2 macro nay.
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
// day du cac thong tin con lai.
// =====================================================================
static std::string detect_os() {
#ifdef _WIN32
    const char* os = std::getenv("OS");
    const char* arch = std::getenv("PROCESSOR_ARCHITECTURE");
    std::ostringstream oss;
    oss << (os ? os : "Windows") << " (" << (arch ? arch : "kien truc khong xac dinh") << ")";
    return oss.str();
#else
    struct utsname uts;
    if (uname(&uts) == 0) {
        std::ostringstream oss;
        oss << uts.sysname << " " << uts.release << " (" << uts.machine << ")";
        return oss.str();
    }
    return "Khong xac dinh duoc (uname that bai)";
#endif
}

static std::string detect_cpu_name() {
#ifdef _WIN32
    const char* id = std::getenv("PROCESSOR_IDENTIFIER");
    return id ? std::string(id) : "Khong xac dinh duoc (bien PROCESSOR_IDENTIFIER rong)";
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
    return "Khong xac dinh duoc (khong doc duoc /proc/cpuinfo)";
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
    return "Khong xac dinh duoc";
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
    return "Khong xac dinh duoc";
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
    oss << "Khong xac dinh duoc trinh bien dich";
#endif
    return oss.str();
}

static void print_environment_report(std::ostream& os) {
    os << "========== MOI TRUONG CHAY THU NGHIEM ==========\n";
    os << "He dieu hanh        : " << detect_os() << "\n";
    os << "CPU                 : " << detect_cpu_name() << "\n";
    os << "So CPU logic        : " << std::thread::hardware_concurrency()
       << " (OpenMP nhin thay: " << omp_get_num_procs() << " loi)\n";
    os << "RAM (uoc tinh)      : " << detect_ram() << "\n";
    os << "GPU                 : Khong su dung - chuong trinh chi tinh toan tren CPU\n"
       << "                      da luong thong qua OpenMP (khong co phien ban GPU).\n";
    os << "Trinh bien dich     : " << detect_compiler() << "\n";
    os << "Chuan C++           : __cplusplus = " << __cplusplus << "\n";
#ifdef _OPENMP
    os << "OpenMP              : duoc bat, ma phien ban dac ta _OPENMP = " << _OPENMP << "\n";
#else
    os << "OpenMP              : CANH BAO - KHONG duoc bat khi bien dich chuong trinh nay!\n";
#endif
    os << "Co bien dich (build): /O2 /openmp /EHsc /std:c++17\n"
       << "                      (dung theo scripts/run_benchmark.ps1, khong doi theo may)\n";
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

static void generate_vectors(
    uint64_t n,
    std::vector<double>& A,
    std::vector<double>& B,
    uint64_t seed = 42
) {
    A.resize(static_cast<size_t>(n));
    B.resize(static_cast<size_t>(n));

    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> dist(-1.0, 1.0);

    for (uint64_t i = 0; i < n; ++i) {
        A[static_cast<size_t>(i)] = dist(rng);
        B[static_cast<size_t>(i)] = dist(rng);
    }
}

static double measure_sequential(
    const std::vector<double>& A,
    const std::vector<double>& B,
    double& result
) {
    const auto start = Clock::now();
    result = dot_sequential(A, B);
    const auto stop = Clock::now();
    return std::chrono::duration<double>(stop - start).count();
}

static double measure_openmp(
    const std::vector<double>& A,
    const std::vector<double>& B,
    int threads,
    double& result
) {
    omp_set_dynamic(0);
    omp_set_num_threads(threads);

    const auto start = Clock::now();
    result = dot_openmp(A, B);
    const auto stop = Clock::now();
    return std::chrono::duration<double>(stop - start).count();
}

static bool close_enough(double a, double b) {
    const double tolerance = 1e-8 * std::max(1.0, std::abs(a));
    return std::abs(a - b) <= tolerance;
}

static void write_csv_header(std::ofstream& out) {
    out << "N,threads,run,seq_time,omp_time,speedup,efficiency_percent,"
           "omp_result,correct\n";
}

int main(int argc, char* argv[]) {
    std::vector<uint64_t> sizes = { 100000ULL, 1000000ULL, 10000000ULL };
    int repetitions = 5;

    if (argc >= 4) {
        sizes.clear();
        try {
            for (int i = 1; i <= 3; ++i) {
                const unsigned long long value = std::stoull(argv[i]);
                if (value == 0) throw std::runtime_error("N phai lon hon 0");
                sizes.push_back(static_cast<uint64_t>(value));
            }
            if (argc >= 5) repetitions = std::stoi(argv[4]);
        }
        catch (...) {
            std::cerr << "Tham so khong hop le. Cach dung: test_benchmark.exe [N_nho N_vua N_lon [so_lan]]\n";
            return 1;
        }
    }
    else if (argc == 2) {
        try {
            repetitions = std::stoi(argv[1]);
        }
        catch (...) {
            std::cerr << "So lan lap khong hop le.\n";
            return 1;
        }
    }

    if (repetitions < 5) {
        std::cerr << "Yeu cau bai tap: moi cau hinh phai chay it nhat 5 lan.\n";
        return 1;
    }

    const std::vector<int> thread_counts = { 1, 2, 4, 8, 12 };
    const unsigned int hardware_threads = std::thread::hardware_concurrency();

    std::ofstream csv("benchmark_raw.csv");
    if (!csv) {
        std::cerr << "Khong tao duoc benchmark_raw.csv\n";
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
            std::cerr << "Canh bao: khong tao duoc benchmark_environment.txt\n";
        }
    }

    std::cout << "\n========== THU NGHIEM HIEU NANG TICH VO HUONG ==========\n";
    std::cout << "So lan lap moi cau hinh : " << repetitions << '\n';
    std::cout << "So CPU logic (hardware_concurrency): " << hardware_threads << '\n';
    std::cout << "So CPU ma OpenMP nhin thay       : " << omp_get_num_procs() << '\n';
    std::cout << "Cac muc thread                    : 1, 2, 4, 8, 12\n";
    std::cout << "File du lieu ket qua              : benchmark_raw.csv\n";
    std::cout << "File moi truong                   : benchmark_environment.txt\n";

    for (uint64_t N : sizes) {
        std::cout << "\n-------------------------------------------------------\n";
        std::cout << "KICH THUOC N = " << N
                  << " | Bo nho A+B xap xi = "
                  << std::fixed << std::setprecision(2)
                  << (2.0 * static_cast<double>(N) * sizeof(double) / (1024.0 * 1024.0))
                  << " MiB\n";

        // Chuyen sang 6 chu so thap phan cho cac ket qua thoi gian
        std::cout << std::fixed << std::setprecision(6);

        std::vector<double> A, B;
        try {
            generate_vectors(N, A, B, 42);
        }
        catch (const std::bad_alloc&) {
            std::cerr << "Khong du bo nho de tao du lieu N=" << N << '\n';
            return 2;
        }


        // =====================================================
        // 1. WARM-UP CAC CAU HINH TRUOC KHI DO CHINH THUC
        // =====================================================

        double warmup_seq = 0.0;
        measure_sequential(A, B, warmup_seq);

        for (int p : thread_counts) {
            double warmup_omp = 0.0;
            measure_openmp(A, B, p, warmup_omp);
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

        double reference = 0.0;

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
            double seq_result = 0.0;

            std::vector<double> current_omp_times(
                thread_counts.size(), 0.0
            );

            std::vector<double> current_omp_results(
                thread_counts.size(), 0.0
            );

            // Thuc hien lan luot theo thu tu da xao tron.
            for (int config : order) {

                if (config == 0) {

                    // Do Sequential
                    seq_elapsed = measure_sequential(
                        A, B, seq_result
                    );

                }
                else {

                    // Do OpenMP
                    const size_t index =
                        static_cast<size_t>(config - 1);

                    const int p = thread_counts[index];

                    current_omp_times[index] =
                        measure_openmp(
                            A,
                            B,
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

                const bool correct = close_enough(
                    seq_result,
                    current_omp_results[i]
                );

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
            << " s\n";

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
                    << "CANH BAO: Ket qua OpenMP khong khop Sequential tai N="
                    << N << ", threads=" << p << '\n';

                return 3;
            }
        }
    }

    csv.close();
    std::cout << "\nDa hoan thanh. Du lieu chi tiet duoc luu trong benchmark_raw.csv\n";
    std::cout << "Luu y: thoi gian tren chi do phan tinh toan dot product; "
                 "khong bao gom sinh du lieu va doc/ghi file.\n";
    return 0;
}