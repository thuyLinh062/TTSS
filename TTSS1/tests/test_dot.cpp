#include "dot_product.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <omp.h>
#include <sstream>
#include <string>
#include <vector>

// ---------------------------------------------------------------
// Tien ich
// ---------------------------------------------------------------
static int g_failed_checks = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        if (!(cond)) {                                                      \
            std::cout << "      [loi] dong " << __LINE__ << ": " #cond "\n"; \
            ++g_failed_checks;                                              \
            return false;                                                   \
        }                                                                   \
    } while (0)

static bool near(double a, double b, double eps = 1e-8) {
    return std::fabs(a - b) <= eps;
}

// Sinh vector gia ngau nhien don gian, khong phu thuoc code can test
static std::vector<double> make_vec(size_t n, uint64_t seed) {
    std::vector<double> v(n);
    uint64_t x = seed;
    for (size_t i = 0; i < n; ++i) {
        x = x * 6364136223846793005ULL + 1442695040888963407ULL;
        v[i] = (static_cast<double>(x >> 11) / 9007199254740992.0) * 2.0 - 1.0; // [-1,1)
    }
    return v;
}

// Ghi file .bin theo dung dinh dang cua chuong trinh: [N][A...][B...]
static void write_bin(const std::string& path, const std::vector<double>& A,
                      const std::vector<double>& B) {
    std::ofstream out(path, std::ios::binary);
    uint64_t N = A.size();
    out.write(reinterpret_cast<const char*>(&N), sizeof(N));
    out.write(reinterpret_cast<const char*>(A.data()), N * sizeof(double));
    out.write(reinterpret_cast<const char*>(B.data()), N * sizeof(double));
}

static std::string read_all(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Chay run_benchmark, bat stdout/stderr
static bool run_capture(Config cfg, std::string& out_text) {
    std::ostringstream cap_out, cap_err;
    std::streambuf* old_out = std::cout.rdbuf(cap_out.rdbuf());
    std::streambuf* old_err = std::cerr.rdbuf(cap_err.rdbuf());
    bool ok = run_benchmark(cfg);
    std::cout.rdbuf(old_out);
    std::cerr.rdbuf(old_err);
    out_text = cap_out.str() + cap_err.str();
    return ok;
}

// Chay generate_binary_data, bat stdout/stderr
static bool gen_quiet(const std::string& path, uint64_t N) {
    std::ostringstream cap_out, cap_err;
    std::streambuf* old_out = std::cout.rdbuf(cap_out.rdbuf());
    std::streambuf* old_err = std::cerr.rdbuf(cap_err.rdbuf());
    bool ok = generate_binary_data(path, N);
    std::cout.rdbuf(old_out);
    std::cerr.rdbuf(old_err);
    return ok;
}

// ---------------------------------------------------------------
// NHOM 1: dot_sequential (test 1-7)
// ---------------------------------------------------------------
static bool t01_seq_basic() {
    CHECK(near(dot_sequential({1, 2, 3}, {4, 5, 6}), 32.0, 1e-12));
    return true;
}
static bool t02_seq_single_element() {
    CHECK(near(dot_sequential({3.5}, {2.0}), 7.0, 1e-12));
    return true;
}
static bool t03_seq_empty() {
    CHECK(dot_sequential({}, {}) == 0.0);
    return true;
}
static bool t04_seq_orthogonal() {
    CHECK(dot_sequential({1, 0, 0}, {0, 1, 0}) == 0.0);
    CHECK(dot_sequential({1, 2}, {-2, 1}) == 0.0);
    return true;
}
static bool t05_seq_negative_numbers() {
    // (-1)*4 + 2*(-5) + (-3)*(-6) = -4 - 10 + 18 = 4
    CHECK(near(dot_sequential({-1, 2, -3}, {4, -5, -6}), 4.0, 1e-12));
    return true;
}
static bool t06_seq_commutative() {
    auto A = make_vec(1000, 1), B = make_vec(1000, 2);
    CHECK(near(dot_sequential(A, B), dot_sequential(B, A), 1e-12));
    return true;
}
static bool t07_seq_linearity() {
    auto A = make_vec(1000, 3), B = make_vec(1000, 4);
    std::vector<double> A2(A.size());
    for (size_t i = 0; i < A.size(); ++i) A2[i] = 2.0 * A[i];
    CHECK(near(dot_sequential(A2, B), 2.0 * dot_sequential(A, B), 1e-9));
    return true;
}

// ---------------------------------------------------------------
// NHOM 2: dot_openmp (test 8-14)
// ---------------------------------------------------------------
static bool t08_omp_basic() {
    omp_set_num_threads(8);
    CHECK(near(dot_openmp({1, 2, 3}, {4, 5, 6}), 32.0, 1e-12));
    return true;
}
static bool t09_omp_more_threads_than_elements() {
    omp_set_num_threads(8);
    CHECK(near(dot_openmp({3.5}, {2.0}), 7.0, 1e-12));
    CHECK(near(dot_openmp({1, 2, 3}, {4, 5, 6}), 32.0, 1e-12));
    return true;
}
static bool t10_omp_empty() {
    omp_set_num_threads(4);
    CHECK(dot_openmp({}, {}) == 0.0);
    return true;
}
static bool t11_omp_all_ones_exact() {
    // Tong cua 1,000,000 so 1.0 la so nguyen nen chinh xac tuyet doi
    std::vector<double> A(1000000, 1.0), B(1000000, 1.0);
    omp_set_num_threads(4);
    CHECK(dot_openmp(A, B) == 1000000.0);
    return true;
}
static bool t12_omp_matches_seq_random() {
    auto A = make_vec(1000000, 11), B = make_vec(1000000, 12);
    omp_set_num_threads(4);
    CHECK(near(dot_openmp(A, B), dot_sequential(A, B), 1e-8));
    return true;
}
static bool t13_omp_various_thread_counts() {
    auto A = make_vec(500000, 21), B = make_vec(500000, 22);
    double ref = dot_sequential(A, B);
    for (int p : {1, 2, 3, 4, 8}) {
        omp_set_num_threads(p);
        CHECK(near(dot_openmp(A, B), ref, 1e-8));
    }
    return true;
}
static bool t14_omp_n_not_divisible_by_threads() {
    // N = 1001, 7 luong: khong chia het, van phai dung
    auto A = make_vec(1001, 31), B = make_vec(1001, 32);
    omp_set_num_threads(7);
    CHECK(near(dot_openmp(A, B), dot_sequential(A, B), 1e-10));
    return true;
}

// ---------------------------------------------------------------
// NHOM 3: generate_binary_data (test 15-19)
// ---------------------------------------------------------------
static bool t15_gen_file_size() {
    const std::string f = "tmp_gen_size.bin";
    uint64_t N = 5000;
    CHECK(gen_quiet(f, N));
    std::string data = read_all(f);
    std::remove(f.c_str());
    CHECK(data.size() == 8 + 2 * N * sizeof(double)); // 8 byte header + A + B
    return true;
}
static bool t16_gen_header_equals_N() {
    const std::string f = "tmp_gen_header.bin";
    CHECK(gen_quiet(f, 1234));
    std::ifstream in(f, std::ios::binary);
    uint64_t n = 0;
    in.read(reinterpret_cast<char*>(&n), sizeof(n));
    in.close();
    std::remove(f.c_str());
    CHECK(n == 1234);
    return true;
}
static bool t17_gen_reproducible_seed() {
    const std::string f1 = "tmp_gen_r1.bin", f2 = "tmp_gen_r2.bin";
    CHECK(gen_quiet(f1, 3000));
    CHECK(gen_quiet(f2, 3000));
    std::string a = read_all(f1), b = read_all(f2);
    std::remove(f1.c_str());
    std::remove(f2.c_str());
    CHECK(!a.empty());
    CHECK(a == b); // seed co dinh = 42 -> 2 lan sinh phai giong het nhau
    return true;
}
static bool t18_gen_values_in_range_and_vectors_differ() {
    const std::string f = "tmp_gen_range.bin";
    uint64_t N = 4000;
    CHECK(gen_quiet(f, N));
    std::ifstream in(f, std::ios::binary);
    uint64_t n = 0;
    in.read(reinterpret_cast<char*>(&n), sizeof(n));
    std::vector<double> A(N), B(N);
    in.read(reinterpret_cast<char*>(A.data()), N * sizeof(double));
    in.read(reinterpret_cast<char*>(B.data()), N * sizeof(double));
    in.close();
    std::remove(f.c_str());
    bool differ = false;
    for (uint64_t i = 0; i < N; ++i) {
        CHECK(A[i] >= -1.0 && A[i] <= 1.0);
        CHECK(B[i] >= -1.0 && B[i] <= 1.0);
        if (A[i] != B[i]) differ = true;
    }
    CHECK(differ); // A va B khong duoc trung nhau
    return true;
}
static bool t19_error_handling_bad_paths() {
    // Ghi vao thu muc khong ton tai -> phai tra ve false
    CHECK(gen_quiet("thu_muc_khong_ton_tai_xyz/out.bin", 10) == false);
    // Doc file khong ton tai -> phai tra ve false
    Config cfg;
    cfg.mode = "seq";
    cfg.input_file = "file_khong_ton_tai_xyz.bin";
    std::string text;
    CHECK(run_capture(cfg, text) == false);
    CHECK(text.find("Loi") != std::string::npos);
    return true;
}

// ---------------------------------------------------------------
// NHOM 4: run_benchmark end-to-end (test 20)
// ---------------------------------------------------------------
static bool t20_benchmark_end_to_end_csv() {
    const std::string f = "tmp_small.bin";
    write_bin(f, {1, 2, 3, 4}, {5, 6, 7, 8}); // dap an dung = 70

    for (const char* mode : {"seq", "omp"}) {
        Config cfg;
        cfg.mode = mode;
        cfg.threads = 2;
        cfg.input_file = f;
        cfg.csv_output = true;
        std::string text;
        bool ok = run_capture(cfg, text);
        CHECK(ok);

        // Dong CSV: mode,threads,N,t_init,t_io,t_comp,t_total,result
        std::vector<std::string> parts;
        std::stringstream ss(text);
        std::string tok;
        while (std::getline(ss, tok, ',')) parts.push_back(tok);
        CHECK(parts.size() == 8);
        CHECK(parts[0] == mode);
        CHECK(parts[2] == "4");
        CHECK(std::stod(parts[3]) >= 0.0);
        CHECK(std::stod(parts[5]) >= 0.0);
        CHECK(near(std::stod(parts[7]), 70.0, 1e-9));
        // t_total phai bang tong 3 giai doan (sai so lam tron 6 chu so)
        double sum3 = std::stod(parts[3]) + std::stod(parts[4]) + std::stod(parts[5]);
        CHECK(near(std::stod(parts[6]), sum3, 1e-5));
    }
    std::remove(f.c_str());
    return true;
}

// ---------------------------------------------------------------
// Runner
// ---------------------------------------------------------------
struct TestCase {
    const char* name;
    std::function<bool()> fn;
};

int main() {
    const std::vector<TestCase> tests = {
        {"seq: [1,2,3].[4,5,6] = 32", t01_seq_basic},
        {"seq: N = 1", t02_seq_single_element},
        {"seq: vector rong = 0", t03_seq_empty},
        {"seq: hai vector vuong goc = 0", t04_seq_orthogonal},
        {"seq: so am", t05_seq_negative_numbers},
        {"seq: tinh giao hoan dot(A,B) = dot(B,A)", t06_seq_commutative},
        {"seq: tinh tuyen tinh dot(2A,B) = 2*dot(A,B)", t07_seq_linearity},
        {"omp: [1,2,3].[4,5,6] = 32", t08_omp_basic},
        {"omp: so luong nhieu hon so phan tu", t09_omp_more_threads_than_elements},
        {"omp: vector rong = 0", t10_omp_empty},
        {"omp: 1 trieu so 1 -> dung 1000000", t11_omp_all_ones_exact},
        {"omp: khop seq tren du lieu ngau nhien 1 trieu", t12_omp_matches_seq_random},
        {"omp: P = 1,2,3,4,8 deu khop seq", t13_omp_various_thread_counts},
        {"omp: N = 1001 khong chia het cho 7 luong", t14_omp_n_not_divisible_by_threads},
        {"gen: kich thuoc file = 8 + 16N byte", t15_gen_file_size},
        {"gen: header ghi dung N", t16_gen_header_equals_N},
        {"gen: seed co dinh -> file giong het nhau", t17_gen_reproducible_seed},
        {"gen: gia tri trong [-1,1], A khac B", t18_gen_values_in_range_and_vectors_differ},
        {"loi: duong dan sai / file khong ton tai", t19_error_handling_bad_paths},
        {"benchmark: file nho, seq + omp, CSV = 70", t20_benchmark_end_to_end_csv},
    };

    int passed = 0;
    std::cout << "===== CHAY " << tests.size() << " TEST CASE =====\n";
    for (size_t i = 0; i < tests.size(); ++i) {
        bool ok = false;
        std::printf("  ... dang chay Test %02zu\n", i + 1);
        std::fflush(stdout);
        try {
            ok = tests[i].fn();
        } catch (const std::exception& e) {
            std::cout << "      [ngoai le] " << e.what() << "\n";
        }
        std::printf("[%s] Test %02zu: %s\n", ok ? "PASS" : "FAIL", i + 1, tests[i].name);
        if (ok) ++passed;
    }
    std::cout << "=============================\n"
              << "Ket qua: " << passed << "/" << tests.size() << " test dat\n";
    return passed == static_cast<int>(tests.size()) ? 0 : 1;
}
