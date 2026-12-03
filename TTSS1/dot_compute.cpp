#include "dot_product.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <omp.h>
#include <random>
#include <stdexcept>

using Clock = std::chrono::steady_clock;
// Hàm tính toán speedup và efficiency
Metrics calc_metrics(double t_seq, double t_omp, int threads) {
    Metrics m;
    if (t_omp > 0.0 && threads > 0) {
        m.speedup = t_seq / t_omp;
        m.efficiency = (m.speedup / threads) * 100.0;
    }
    return m;
}
// Hàm sinh dữ liệu nhị phân cho bài toán tích vô hướng
bool generate_binary_data(const std::string& filepath, uint64_t N, uint64_t seed) {
    if (N == 0) {
        std::cerr << "Lỗi: Số lượng phần tử N phải lớn hơn 0!\n";
        return false;
    }

    std::ofstream out(filepath, std::ios::binary);
    if (!out) {
        std::cerr << "Lỗi: Không thể mở file để ghi: " << filepath << "\n";
        return false;
    }
    out.write(reinterpret_cast<const char*>(&N), sizeof(uint64_t));
    
    uint64_t actual_seed = seed;
	if (actual_seed == 0) { // Nếu seed = 0, sinh seed ngẫu nhiên dựa trên thời gian hiện tại
        std::random_device rd;
        actual_seed = (static_cast<uint64_t>(rd()) << 32) ^
            static_cast<uint64_t>(Clock::now().time_since_epoch().count());
        if (actual_seed == 0) actual_seed = 1;
    }

    std::mt19937_64 rng(actual_seed);   
	std::uniform_real_distribution<double> dist(-1.0, 1.0); // Phân phối đều trong khoảng [-1.0, 1.0]

    const size_t CHUNK = 1 << 20; 
	std::vector<double> buf(CHUNK); // Bộ đệm để sinh dữ liệu theo từng chunk
	// Sinh dữ liệu cho hai vector A và B
    for (int vec_id = 0; vec_id < 2; ++vec_id) {
        uint64_t remaining = N;
        while (remaining > 0) {
            size_t current = static_cast<size_t>(std::min<uint64_t>(CHUNK, remaining));
            for (size_t i = 0; i < current; ++i) buf[i] = dist(rng);
            out.write(reinterpret_cast<const char*>(buf.data()), current * sizeof(double));
            if (!out) {
                std::cerr << "Lỗi: Ghi dữ liệu ra file thất bại!\n";
                return false;
            }
            remaining -= current;
        }
    }
    std::cout << "Đã sinh xong file dữ liệu N=" << N << " (seed=" << actual_seed << ") tại: " << filepath << "\n";
    return true;
}
// Hàm tính tích vô hướng theo cách tuần tự
double dot_sequential(const std::vector<double>& A, const std::vector<double>& B) {
    if (A.size() != B.size()) {
        throw std::invalid_argument("Hai vector A và B phải có cùng kích thước!");
    }
    double sum = 0.0;
    const size_t N = A.size();
    for (size_t i = 0; i < N; ++i) {
        sum += A[i] * B[i];
    }
    return sum;
}
// Hàm tính tích vô hướng theo cách song song sử dụng OpenMP
double dot_openmp(const std::vector<double>& A, const std::vector<double>& B) {
    if (A.size() != B.size()) {
        throw std::invalid_argument("Hai vector A và B phải có cùng kích thước!");
    }
    double sum = 0.0;
    const int64_t N = static_cast<int64_t>(A.size());
#pragma omp parallel for reduction(+:sum) schedule(static)
    for (int64_t i = 0; i < N; ++i) {
        sum += A[i] * B[i];
    }
    return sum;
}
// Hàm in kết quả benchmark ra màn hình hoặc file CSV
void print_benchmark_result(const Config& cfg, uint64_t N, double result, bool is_match,
    double t_init, double t_io, double t_comp_seq, double t_comp_omp) {
    const bool is_compare = (cfg.mode == "compare");
    const bool has_metrics = (cfg.mode == "omp" || is_compare);
    double t_comp = (cfg.mode == "seq") ? t_comp_seq : t_comp_omp;
    double t_tot = t_init + t_io + t_comp;

    Metrics m;
    if (has_metrics) {
        m = calc_metrics(t_comp_seq, t_comp_omp, cfg.threads);
    }

    if (cfg.csv_output) {
        // 10 cot CSV:
        // mode,threads,N,t_init,t_io,t_comp,t_total,speedup,efficiency,result
        std::cout << cfg.mode << ","
            << cfg.threads << ","
            << N << ","
            << std::fixed << std::setprecision(6)
            << t_init << ","
            << t_io << ","
            << t_comp << ","
            << t_tot << ",";

        if (has_metrics) {
            std::cout << std::setprecision(10)
                << m.speedup << ","
                << m.efficiency;
        }
        else {
            //để trống hai cột speedup và efficiency cho chế độ seq 
            std::cout << ",";
        }

        std::cout << ","
            << std::setprecision(10)
            << result << "\n";
    }
    else {
        std::cout << "\n=== KẾT QUẢ BÀI 1: TÍCH VÔ HƯỚNG ===\n"
            << "Chế độ       : " << cfg.mode << " (Threads: " << cfg.threads << " / Số luồng CPU: " << omp_get_num_procs() << ")\n"
            << "Kích thước N : " << N << "\n"
            << "Kết quả      : " << std::fixed << std::setprecision(10) << result << "\n"
            << std::setprecision(6)
            << "T_init (s)   : " << t_init << "\n"
            << "T_IO (s)     : " << t_io << "\n"
            << "T_compute (s): " << t_comp << "\n"
            << "T_total (s)  : " << t_tot << "\n";

        if (has_metrics) {
            std::cout << "------------------------------------\n"
                << "T_seq_ref (s): " << t_comp_seq << "\n"
                << std::setprecision(4)
                << "Speedup      : " << m.speedup << "x\n"
                << "Efficiency   : " << m.efficiency << "%\n"
                << "Kiểm tra khớp: " << (is_match ? "CHÍNH XÁC (Sai số < 1e-6)" : "SAI LỆCH!") << "\n";
        }
    }
}
// Hàm chạy benchmark
bool run_benchmark(Config cfg) {
    // giai đoạn 1: T_init
    auto t0_init = Clock::now();
    if (cfg.mode == "omp" || cfg.mode == "compare") {
        omp_set_dynamic(0);
        omp_set_num_threads(cfg.threads);
    }
    else {
        cfg.threads = 1;
    }

    std::ifstream in(cfg.input_file, std::ios::binary);
    if (!in) {
        std::cerr << "Lỗi: Không thể mở file input: " << cfg.input_file << "\n";
        return false;
    }

    uint64_t N = 0;
    in.read(reinterpret_cast<char*>(&N), sizeof(N));
    if (in.gcount() != static_cast<std::streamsize>(sizeof(N)) || N == 0) {
        std::cerr << "Lỗi: File nhị phân thiếu header hoặc N=0!\n";
        return false;
    }

    // Kiểm tra dung lượng thực tế của file so với header N trước khi cấp phát RAM
    in.seekg(0, std::ios::end);
    const std::streamoff end_pos = in.tellg();
    if (end_pos < static_cast<std::streamoff>(sizeof(N))) {
        std::cerr << "Lỗi: Không thể xác định kích thước file!\n";
        return false;
    }
    const uint64_t file_size = static_cast<uint64_t>(end_pos);
    const uint64_t payload = file_size - sizeof(N);
    if (payload % (2 * sizeof(double)) != 0 || payload / (2 * sizeof(double)) != N) {
        std::cerr << "Lỗi: Kích thước file (" << file_size << " bytes) không khớp với header N=" << N << "!\n";
        return false;
    }
    in.seekg(sizeof(N), std::ios::beg);

    std::vector<double> A(static_cast<size_t>(N));
    std::vector<double> B(static_cast<size_t>(N));
    auto t1_init = Clock::now();

    //giai đoạn2: T_IO
    auto t0_io = Clock::now();
    in.read(reinterpret_cast<char*>(A.data()), static_cast<std::streamsize>(N * sizeof(double)));
    in.read(reinterpret_cast<char*>(B.data()), static_cast<std::streamsize>(N * sizeof(double)));
    if (!in) {
        std::cerr << "Lỗi: Đọc dữ liệu từ file thất bại (file bị cắt ngắn hoặc hỏng)!\n";
        return false;
    }
    in.close();
    auto t1_io = Clock::now();

    // giai đoạn 3: T_compute
    double t_comp_seq = 0.0;
    double t_comp_omp = 0.0;
    double result = 0.0;
    bool is_match = true;

    if (cfg.mode == "seq") {
        auto t0 = Clock::now();
        result = dot_sequential(A, B);
        auto t1 = Clock::now();
        t_comp_seq = std::chrono::duration<double>(t1 - t0).count();
    }
    else {
        if (cfg.mode == "compare") {
            volatile double warmup = dot_openmp(A, B);
            (void)warmup;
        }

        // Chạy tuần tự làm mốc chuẩn T_seq
        auto t0_s = Clock::now();
        double res_seq = dot_sequential(A, B);
        auto t1_s = Clock::now();
        t_comp_seq = std::chrono::duration<double>(t1_s - t0_s).count();

        // Chạy song song OpenMP để lấy T_omp
        auto t0_o = Clock::now();
        result = dot_openmp(A, B);
        auto t1_o = Clock::now();
        t_comp_omp = std::chrono::duration<double>(t1_o - t0_o).count();

        is_match = (std::abs(res_seq - result) < 1e-6);
    }

    double t_init = std::chrono::duration<double>(t1_init - t0_init).count();
    double t_io = std::chrono::duration<double>(t1_io - t0_io).count();

    print_benchmark_result(cfg, N, result, is_match, t_init, t_io, t_comp_seq, t_comp_omp);
    return true;
}