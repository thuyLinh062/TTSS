#include "dict_attack.hpp"
#include "sha256.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <string>
#include <string_view>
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
    std::vector<uint64_t> sizes = { 100000ULL, 500000ULL, 2000000ULL };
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
        std::cerr << "Khong tao duoc benchmark_raw.csv\n";
        return 1;
    }
    csv << std::fixed << std::setprecision(10);
    write_csv_header(csv);

    std::cout << "========== THU NGHIEM HIEU NANG TAN CONG TU DIEN (SHA-256) ==========\n";
    std::cout << "So lan lap moi cau hinh : " << repetitions << '\n';
    std::cout << "So CPU logic (hardware_concurrency): " << hardware_threads << '\n';
    std::cout << "So CPU ma OpenMP nhin thay       : " << omp_get_num_procs() << '\n';
    std::cout << "Cac muc thread                    : 1, 2, 4, 8, 12\n";
    std::cout << "Kich ban do                       : mat khau muc tieu KHONG co trong"
                 " danh sach (quet toan bo N phan tu)\n";
    std::cout << "File du lieu ket qua              : benchmark_raw.csv\n";

    for (uint64_t N : sizes) {
        std::cout << "\n-------------------------------------------------------\n";
        std::cout << "KICH THUOC N = " << N << " tu\n";

        std::cout << std::fixed << std::setprecision(6);

        std::vector<std::string> words;
        try {
            generate_words(N, words, 42);
        }
        catch (const std::bad_alloc&) {
            std::cerr << "Khong du bo nho de tao du lieu N=" << N << '\n';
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
            << " s (ket qua tim kiem = " << reference << ")\n";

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
    std::cout << "Luu y: thoi gian tren chi do phan tinh toan tan cong tu dien (bam + so sanh); "
                 "khong bao gom sinh du lieu va doc/ghi file. Mat khau muc tieu duoc chon KHONG\n"
                 "co trong danh sach de moi lan chay deu phai quet toan bo N phan tu, dam bao\n"
                 "phep so sanh Sequential/OpenMP cong bang va khong phu thuoc vi tri tim thay.\n";
    return 0;
}