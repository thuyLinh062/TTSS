#include "dot_product.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include <omp.h>

using Clock = std::chrono::steady_clock;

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

    std::cout << "========== THU NGHIEM HIEU NANG TICH VO HUONG ==========\n";
    std::cout << "So lan lap moi cau hinh : " << repetitions << '\n';
    std::cout << "So CPU logic (hardware_concurrency): " << hardware_threads << '\n';
    std::cout << "So CPU ma OpenMP nhin thay       : " << omp_get_num_procs() << '\n';
    std::cout << "Cac muc thread                    : 1, 2, 4, 8\n";
    std::cout << "File du lieu ket qua              : benchmark_raw.csv\n";

    for (uint64_t N : sizes) {
        std::cout << "\n-------------------------------------------------------\n";
        std::cout << "KICH THUOC N = " << N
                  << " | Bo nho A+B xap xi = "
                  << std::fixed << std::setprecision(2)
                  << (2.0 * static_cast<double>(N) * sizeof(double) / (1024.0 * 1024.0))
                  << " MiB\n";

        std::vector<double> A, B;
        try {
            generate_vectors(N, A, B, 42);
        }
        catch (const std::bad_alloc&) {
            std::cerr << "Khong du bo nho de tao du lieu N=" << N << '\n';
            return 2;
        }

        // Warm-up ca hai phien ban de giam anh huong khoi tao ban dau.
        double warmup_seq = 0.0, warmup_omp = 0.0;
        measure_sequential(A, B, warmup_seq);
        measure_openmp(A, B, 1, warmup_omp);

        std::vector<double> seq_times;
        seq_times.reserve(static_cast<size_t>(repetitions));
        double reference = 0.0;

        // Do baseline tuan tu nhieu lan.
        for (int r = 0; r < repetitions; ++r) {
            double result = 0.0;
            const double elapsed = measure_sequential(A, B, result);
            seq_times.push_back(elapsed);
            reference = result;
        }

        const Statistics seq_stats = calculate_statistics(seq_times);
        std::cout << "\nSequential: median=" << seq_stats.median
                  << " s, min=" << seq_stats.minimum
                  << " s, max=" << seq_stats.maximum
                  << " s, IQR=" << seq_stats.iqr << " s\n";

        std::cout << std::fixed << std::setprecision(6);
        std::cout << "\n" << std::left
                  << std::setw(9) << "Threads"
                  << std::setw(15) << "OMP median(s)"
                  << std::setw(13) << "Speedup"
                  << std::setw(17) << "Efficiency(%)"
                  << std::setw(13) << "Min(s)"
                  << std::setw(13) << "Max(s)"
                  << "IQR(s)\n";

        for (int p : thread_counts) {
            std::vector<double> omp_times;
            omp_times.reserve(static_cast<size_t>(repetitions));
            bool all_correct = true;

            // Warm-up rieng cho tung muc thread.
            double warmup = 0.0;
            measure_openmp(A, B, p, warmup);

            for (int r = 1; r <= repetitions; ++r) {
                double result = 0.0;
                const double elapsed = measure_openmp(A, B, p, result);
                const bool correct = close_enough(reference, result);
                all_correct = all_correct && correct;
                omp_times.push_back(elapsed);

                // Ghi tung lan chay de co the kiem tra va ve bieu do sau nay.
                const double speedup_run = seq_stats.median / elapsed;
                const double efficiency_run = speedup_run / p * 100.0;
                csv << N << ',' << p << ',' << r << ','
                    << seq_stats.median << ',' << elapsed << ','
                    << speedup_run << ',' << efficiency_run << ','
                    << result << ',' << (correct ? "true" : "false") << '\n';
            }

            const Statistics omp_stats = calculate_statistics(omp_times);
            const double speedup = seq_stats.median / omp_stats.median;
            const double efficiency = speedup / p * 100.0;

            std::cout << std::left
                      << std::setw(9) << p
                      << std::setw(15) << omp_stats.median
                      << std::setw(13) << speedup
                      << std::setw(17) << efficiency
                      << std::setw(13) << omp_stats.minimum
                      << std::setw(13) << omp_stats.maximum
                      << omp_stats.iqr << '\n';

            if (!all_correct) {
                std::cerr << "CANH BAO: Ket qua OpenMP khong khop Sequential tai N="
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
