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
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
// windows.h dinh nghia san macro near/far (tan du 16-bit) lam xung dot voi
// ham near(double,double,double) tu viet ben duoi, nen phai undef ngay.
#undef near
#undef far
#endif

// ---------------------------------------------------------------
// Tien ich
// ---------------------------------------------------------------
static int g_failed_checks = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        if (!(cond)) {                                                      \
            std::cout << "      [lỗi] dòng " << __LINE__ << ": " #cond "\n"; \
            ++g_failed_checks;                                              \
            return false;                                                   \
        }                                                                   \
    } while (0)

static bool near(double a, double b, double eps = 1e-8) {
    return std::fabs(a - b) <= eps;
}

// File tam: tu xoa khi ra khoi pham vi (ke ca khi CHECK that bai va return som)
struct TempFile {
    std::string path;
    explicit TempFile(std::string p) : path(std::move(p)) { std::remove(path.c_str()); }
    ~TempFile() { std::remove(path.c_str()); }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
};

static bool file_exists(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return static_cast<bool>(in);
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

// Ghi file .bin "xau": header N tuy y + so luong double tuy y + so byte thua tuy y
static void write_raw(const std::string& path, uint64_t header_N, size_t n_doubles,
    size_t extra_bytes = 0) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(&header_N), sizeof(header_N));
    std::vector<double> d(n_doubles, 1.0);
    if (n_doubles) out.write(reinterpret_cast<const char*>(d.data()), n_doubles * sizeof(double));
    std::string junk(extra_bytes, 'x');
    if (extra_bytes) out.write(junk.data(), static_cast<std::streamsize>(junk.size()));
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
static bool gen_capture(const std::string& path, uint64_t N, std::string& out_text, uint64_t seed = 42)
{
    std::ostringstream cap_out, cap_err;
    std::streambuf* old_out = std::cout.rdbuf(cap_out.rdbuf());
    std::streambuf* old_err = std::cerr.rdbuf(cap_err.rdbuf());
    bool ok = generate_binary_data(path, N, seed);
    std::cout.rdbuf(old_out);
    std::cerr.rdbuf(old_err);
    out_text = cap_out.str() + cap_err.str();
    return ok;
}

static bool gen_quiet(const std::string& path, uint64_t N, uint64_t seed = 42)
{
    std::string ignored;
    return gen_capture(path, N, ignored, seed);
}

static bool has_error_prefix(const std::string& text) {
    return text.find("L\xE1\xBB\x97" "i:") != std::string::npos ||
        text.find("Loi:") != std::string::npos;
}

// Tach dong CSV theo dau phay (bo ky tu xuong dong o cuoi)
static std::vector<std::string> split_csv(std::string line) {
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string tok;
    while (std::getline(ss, tok, ',')) parts.push_back(tok);
    return parts;
}

// ---------------------------------------------------------------
// NHOM 1: dot_sequential (test 1-8)
// ---------------------------------------------------------------
static bool t01_seq_basic() {
    CHECK(near(dot_sequential({ 1, 2, 3 }, { 4, 5, 6 }), 32.0, 1e-12));
    return true;
}
static bool t02_seq_single_element() {
    CHECK(near(dot_sequential({ 3.5 }, { 2.0 }), 7.0, 1e-12));
    return true;
}
static bool t03_seq_empty() {
    CHECK(dot_sequential({}, {}) == 0.0);
    return true;
}
static bool t04_seq_orthogonal() {
    CHECK(dot_sequential({ 1, 0, 0 }, { 0, 1, 0 }) == 0.0);
    CHECK(dot_sequential({ 1, 2 }, { -2, 1 }) == 0.0);
    return true;
}
static bool t05_seq_negative_numbers() {
    // (-1)*4 + 2*(-5) + (-3)*(-6) = -4 - 10 + 18 = 4
    CHECK(near(dot_sequential({ -1, 2, -3 }, { 4, -5, -6 }), 4.0, 1e-12));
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
static bool t08_seq_size_mismatch_throws() {
    // Moi: hai vector khac kich thuoc -> nem std::invalid_argument
    bool thrown = false;
    try {
        dot_sequential({ 1, 2, 3 }, { 1, 2 });
    }
    catch (const std::invalid_argument&) {
        thrown = true;
    }
    CHECK(thrown);
    return true;
}

// ---------------------------------------------------------------
// NHOM 2: dot_openmp (test 9-16)
// ---------------------------------------------------------------
static bool t09_omp_basic() {
    omp_set_num_threads(8);
    CHECK(near(dot_openmp({ 1, 2, 3 }, { 4, 5, 6 }), 32.0, 1e-12));
    return true;
}
static bool t10_omp_more_threads_than_elements() {
    omp_set_num_threads(8);
    CHECK(near(dot_openmp({ 3.5 }, { 2.0 }), 7.0, 1e-12));
    CHECK(near(dot_openmp({ 1, 2, 3 }, { 4, 5, 6 }), 32.0, 1e-12));
    return true;
}
static bool t11_omp_empty() {
    omp_set_num_threads(4);
    CHECK(dot_openmp({}, {}) == 0.0);
    return true;
}
static bool t12_omp_all_ones_exact() {
    // Tong cua 1,000,000 so 1.0 la so nguyen nen chinh xac tuyet doi
    std::vector<double> A(1000000, 1.0), B(1000000, 1.0);
    omp_set_num_threads(4);
    CHECK(dot_openmp(A, B) == 1000000.0);
    return true;
}
static bool t13_omp_matches_seq_random() {
    auto A = make_vec(1000000, 11), B = make_vec(1000000, 12);
    omp_set_num_threads(4);
    CHECK(near(dot_openmp(A, B), dot_sequential(A, B), 1e-8));
    return true;
}
static bool t14_omp_various_thread_counts() {
    auto A = make_vec(500000, 21), B = make_vec(500000, 22);
    double ref = dot_sequential(A, B);
    for (int p : {1, 2, 3, 4, 8}) {
        omp_set_num_threads(p);
        CHECK(near(dot_openmp(A, B), ref, 1e-8));
    }
    return true;
}
static bool t15_omp_n_not_divisible_by_threads() {
    // N = 1001, 7 luong: khong chia het, van phai dung
    auto A = make_vec(1001, 31), B = make_vec(1001, 32);
    omp_set_num_threads(7);
    CHECK(near(dot_openmp(A, B), dot_sequential(A, B), 1e-10));
    return true;
}
static bool t16_omp_size_mismatch_throws() {
    // Moi: hai vector khac kich thuoc -> nem std::invalid_argument (nem truoc vung parallel)
    omp_set_num_threads(4);
    bool thrown = false;
    try {
        dot_openmp({ 1, 2, 3 }, { 1, 2 });
    }
    catch (const std::invalid_argument&) {
        thrown = true;
    }
    CHECK(thrown);
    return true;
}

// ---------------------------------------------------------------
// NHOM 3: generate_binary_data (test 17-21)
// ---------------------------------------------------------------
static bool t17_gen_file_size() {
    TempFile f("tmp_gen_size.bin");
    uint64_t N = 5000;
    CHECK(gen_quiet(f.path, N));
    std::string data = read_all(f.path);
    CHECK(data.size() == 8 + 2 * N * sizeof(double)); // 8 byte header + A + B
    return true;
}
static bool t18_gen_header_equals_N() {
    TempFile f("tmp_gen_header.bin");
    CHECK(gen_quiet(f.path, 1234));
    std::ifstream in(f.path, std::ios::binary);
    uint64_t n = 0;
    in.read(reinterpret_cast<char*>(&n), sizeof(n));
    CHECK(n == 1234);
    return true;
}
static bool t19_gen_reproducible_seed() {
    TempFile f1("tmp_gen_r1.bin");
    TempFile f2("tmp_gen_r2.bin");
    TempFile f3("tmp_gen_r3.bin");

    // Cung seed phai sinh cung du lieu
    CHECK(gen_quiet(f1.path, 3000, 12345));
    CHECK(gen_quiet(f2.path, 3000, 12345));

    // Seed khac phai sinh bo du lieu khac
    CHECK(gen_quiet(f3.path, 3000, 54321));

    const std::string a = read_all(f1.path);
    const std::string b = read_all(f2.path);
    const std::string c = read_all(f3.path);

    CHECK(!a.empty());
    CHECK(a.size() == b.size());
    CHECK(b.size() == c.size());

    CHECK(a == b);
    CHECK(a != c);

    return true;
}
static bool t20_gen_values_in_range_and_vectors_differ() {
    TempFile f("tmp_gen_range.bin");
    uint64_t N = 4000;
    CHECK(gen_quiet(f.path, N));
    std::ifstream in(f.path, std::ios::binary);
    uint64_t n = 0;
    in.read(reinterpret_cast<char*>(&n), sizeof(n));
    std::vector<double> A(N), B(N);
    in.read(reinterpret_cast<char*>(A.data()), N * sizeof(double));
    in.read(reinterpret_cast<char*>(B.data()), N * sizeof(double));
    CHECK(static_cast<bool>(in));
    bool differ = false;
    for (uint64_t i = 0; i < N; ++i) {
        CHECK(A[i] >= -1.0 && A[i] <= 1.0);
        CHECK(B[i] >= -1.0 && B[i] <= 1.0);
        if (A[i] != B[i]) differ = true;
    }
    CHECK(differ); // A va B khong duoc trung nhau
    return true;
}
static bool t21_gen_zero_N_rejected() {
    // Moi: N = 0 bi tu choi, khong tao file
    TempFile f("tmp_gen_zero.bin");
    std::string text;
    CHECK(gen_capture(f.path, 0, text) == false);
    CHECK(has_error_prefix(text));
    CHECK(!file_exists(f.path));
    return true;
}

// ---------------------------------------------------------------
// NHOM 4: Xu ly loi cua run_benchmark / generate_binary_data (test 22-27)
// ---------------------------------------------------------------
static bool t22_error_handling_bad_paths() {
    // Ghi vao thu muc khong ton tai -> phai tra ve false
    std::string gtext;
    CHECK(gen_capture("thu_muc_khong_ton_tai_xyz/out.bin", 10, gtext) == false);
    CHECK(has_error_prefix(gtext));
    // Doc file khong ton tai -> phai tra ve false, thong bao co ten file
    Config cfg;
    cfg.mode = "seq";
    cfg.input_file = "file_khong_ton_tai_xyz.bin";
    std::string text;
    CHECK(run_capture(cfg, text) == false);
    CHECK(has_error_prefix(text));
    CHECK(text.find(cfg.input_file) != std::string::npos);
    return true;
}
static bool t23_benchmark_truncated_file() {
    // Moi: header N = 10 nhung chi co 10 double (thieu 1 vector) -> kich thuoc khong khop
    TempFile f("tmp_trunc.bin");
    write_raw(f.path, 10, 10);
    for (const char* mode : { "seq", "omp" }) {
        Config cfg;
        cfg.mode = mode;
        cfg.threads = 2;
        cfg.input_file = f.path;
        std::string text;
        CHECK(run_capture(cfg, text) == false);
        CHECK(has_error_prefix(text));
    }
    return true;
}
static bool t24_benchmark_header_N_zero() {
    // Moi: header N = 0 (du file dung 8 byte) -> bi tu choi
    TempFile f("tmp_n0.bin");
    write_raw(f.path, 0, 0);
    Config cfg;
    cfg.mode = "seq";
    cfg.input_file = f.path;
    std::string text;
    CHECK(run_capture(cfg, text) == false);
    CHECK(has_error_prefix(text));
    return true;
}
static bool t25_benchmark_missing_header() {
    // Moi: file ngan hon 8 byte (khong du header) -> bi tu choi
    TempFile empty("tmp_empty.bin"), shorty("tmp_short.bin");
    { std::ofstream o(empty.path, std::ios::binary); }
    { std::ofstream o(shorty.path, std::ios::binary); o.write("abc", 3); }
    for (const std::string* p : { &empty.path, &shorty.path }) {
        Config cfg;
        cfg.mode = "seq";
        cfg.input_file = *p;
        std::string text;
        CHECK(run_capture(cfg, text) == false);
        CHECK(has_error_prefix(text));
    }
    return true;
}
static bool t26_benchmark_size_mismatch() {
    // Moi: kiem tra dung luong file so voi header
    //  - thua 5 byte le (payload khong chia het 16)
    //  - du lieu cua N = 3 nhung header ghi N = 2 (payload / 16 != N)
    TempFile f1("tmp_extra1.bin"), f2("tmp_extra2.bin");
    write_raw(f1.path, 2, 4, 5);
    write_raw(f2.path, 2, 6);
    for (const std::string* p : { &f1.path, &f2.path }) {
        Config cfg;
        cfg.mode = "omp";
        cfg.threads = 2;
        cfg.input_file = *p;
        std::string text;
        CHECK(run_capture(cfg, text) == false);
        CHECK(has_error_prefix(text));
    }
    return true;
}
static bool t27_benchmark_huge_N_header_no_alloc() {
    // Moi: header N = 2^40 nhung file chi vai chuc byte. Phai bi tu choi TRUOC khi
    // cap phat RAM (neu khong se bad_alloc / ngoai le).
    TempFile f("tmp_huge.bin");
    write_raw(f.path, 1ULL << 40, 2);
    Config cfg;
    cfg.mode = "seq";
    cfg.input_file = f.path;
    std::string text;
    CHECK(run_capture(cfg, text) == false);
    CHECK(has_error_prefix(text));
    return true;
}

// ---------------------------------------------------------------
// NHOM 5: run_benchmark end-to-end (test 28-31)
// ---------------------------------------------------------------

static bool t28_benchmark_end_to_end_csv() {
    // CSV gom 10 cot:
    // mode,threads,N,t_init,t_io,t_comp,t_total,speedup,efficiency,result

    TempFile f("tmp_small.bin");
    write_bin(f.path, { 1, 2, 3, 4 }, { 5, 6, 7, 8 });

    for (const char* mode : { "seq", "omp" }) {
        Config cfg;
        cfg.mode = mode;
        cfg.threads = 2;
        cfg.input_file = f.path;
        cfg.csv_output = true;

        std::string text;
        bool ok = run_capture(cfg, text);
        CHECK(ok);

        std::vector<std::string> parts = split_csv(text);

        CHECK(parts.size() == 10);
        CHECK(parts[0] == mode);

        CHECK(parts[1] ==
            (std::string(mode) == "seq" ? "1" : "2"));

        CHECK(parts[2] == "4");

        CHECK(std::stod(parts[3]) >= 0.0);
        CHECK(std::stod(parts[4]) >= 0.0);
        CHECK(std::stod(parts[5]) >= 0.0);

        CHECK(near(std::stod(parts[9]), 70.0, 1e-9));

        // t_total = t_init + t_io + t_comp
        double sum3 =
            std::stod(parts[3]) +
            std::stod(parts[4]) +
            std::stod(parts[5]);

        CHECK(near(std::stod(parts[6]), sum3, 1e-5));

        if (std::string(mode) == "seq") {
            // Seq khong co phep so sanh nen de trong
            CHECK(parts[7].empty());
            CHECK(parts[8].empty());
        }
        else {
            // Chi doc speedup va efficiency khi chay OMP
            double speedup = std::stod(parts[7]);
            double eff = std::stod(parts[8]);

            CHECK(speedup > 0.0);
            CHECK(near(eff, speedup / 2.0 * 100.0, 1e-2));
        }
    }

    return true;
}

static bool t29_benchmark_text_output() {
    // Che do in van ban (khong CSV): seq khong in Speedup, omp in Speedup/Efficiency + khop ket qua
    TempFile f("tmp_text.bin");
    write_bin(f.path, { 1, 2, 3, 4 }, { 5, 6, 7, 8 });

    Config cfg;
    cfg.input_file = f.path;
    cfg.threads = 2;
    cfg.csv_output = false;
    std::string text;

    cfg.mode = "seq";
    CHECK(run_capture(cfg, text));
    CHECK(text.find("T_init") != std::string::npos);
    CHECK(text.find("T_IO") != std::string::npos);
    CHECK(text.find("T_compute") != std::string::npos);
    CHECK(text.find("T_total") != std::string::npos);
    CHECK(text.find("70") != std::string::npos);
    CHECK(text.find("Speedup") == std::string::npos);

    cfg.mode = "omp";
    CHECK(run_capture(cfg, text));
    CHECK(text.find("T_seq_ref") != std::string::npos);
    CHECK(text.find("Speedup") != std::string::npos);
    CHECK(text.find("Efficiency") != std::string::npos);
    CHECK(text.find("SAI L") == std::string::npos); // khong bao "SAI LECH"
    return true;
}
static bool t30_benchmark_generated_file_consistent() {
    // End-to-end: sinh file bang generate_binary_data, doc lai bang run_benchmark (omp),
    // ket qua phai khop voi tinh doc lap tu chinh file do.
    TempFile f("tmp_e2e.bin");
    const uint64_t N = 100000;
    CHECK(gen_quiet(f.path, N));

    std::ifstream in(f.path, std::ios::binary);
    uint64_t n = 0;
    in.read(reinterpret_cast<char*>(&n), sizeof(n));
    CHECK(n == N);
    std::vector<double> A(N), B(N);
    in.read(reinterpret_cast<char*>(A.data()), N * sizeof(double));
    in.read(reinterpret_cast<char*>(B.data()), N * sizeof(double));
    CHECK(static_cast<bool>(in));
    double ref = dot_sequential(A, B);

    Config cfg;
    cfg.mode = "omp";
    cfg.threads = 4;
    cfg.input_file = f.path;
    cfg.csv_output = true;
    std::string text;
    CHECK(run_capture(cfg, text));
    std::vector<std::string> parts = split_csv(text);
    CHECK(parts.size() == 10);
    CHECK(parts[2] == std::to_string(N));
    CHECK(near(std::stod(parts[9]), ref, 1e-6));
    return true;
}
static bool t31_benchmark_omp_thread_counts() {
    // omp voi nhieu so luong khac nhau: cot threads phai phan anh dung cau hinh, ket qua van = 70
    TempFile f("tmp_threads.bin");
    write_bin(f.path, { 1, 2, 3, 4 }, { 5, 6, 7, 8 });
    for (int p : {1, 2, 4, 8}) {
        Config cfg;
        cfg.mode = "omp";
        cfg.threads = p;
        cfg.input_file = f.path;
        cfg.csv_output = true;
        std::string text;
        CHECK(run_capture(cfg, text));
        std::vector<std::string> parts = split_csv(text);
        CHECK(parts.size() == 10);
        CHECK(parts[1] == std::to_string(p));
        CHECK(near(std::stod(parts[9]), 70.0, 1e-9));
    }
    return true;
}

// ---------------------------------------------------------------
// NHOM 6: calc_metrics va parse_args (test 32-34)
// ---------------------------------------------------------------
static bool t32_metrics_speedup_efficiency() {
    Metrics m = calc_metrics(8.0, 2.0, 4); // speedup = 4, efficiency = 4/4*100 = 100%
    CHECK(near(m.speedup, 4.0, 1e-12));
    CHECK(near(m.efficiency, 100.0, 1e-9));

    m = calc_metrics(6.0, 3.0, 4); // speedup = 2, efficiency = 2/4*100 = 50%
    CHECK(near(m.speedup, 2.0, 1e-12));
    CHECK(near(m.efficiency, 50.0, 1e-9));

    m = calc_metrics(1.0, 2.0, 2); // song song cham hon tuan tu: speedup = 0.5, eff = 25%
    CHECK(near(m.speedup, 0.5, 1e-12));
    CHECK(near(m.efficiency, 25.0, 1e-9));
    return true;
}
static bool t33_metrics_degenerate_inputs() {
    // t_omp = 0 hoac threads <= 0 -> tranh chia cho 0, giu gia tri mac dinh (1.0x, 100%)
    Metrics a = calc_metrics(5.0, 0.0, 4);
    CHECK(near(a.speedup, 1.0, 1e-12));
    CHECK(near(a.efficiency, 100.0, 1e-12));
    Metrics b = calc_metrics(5.0, 2.0, 0);
    CHECK(near(b.speedup, 1.0, 1e-12));
    CHECK(near(b.efficiency, 100.0, 1e-12));
    return true;
}
static bool t34_parse_args_valid() {
    // Nhanh chay: --mode/--threads/--input/--csv
    {
        std::vector<std::string> s = { "prog", "--mode", "seq", "--threads", "8",
                                      "--input", "data.bin", "--csv" };
        std::vector<char*> argv;
        for (auto& x : s) argv.push_back(&x[0]);
        Config cfg = parse_args(static_cast<int>(argv.size()), argv.data());
        CHECK(cfg.mode == "seq");
        CHECK(cfg.threads == 8);
        CHECK(cfg.input_file == "data.bin");
        CHECK(cfg.csv_output == true);
        CHECK(cfg.gen_size == 0);
    }
    // Nhanh sinh du lieu: --gen/--output
    {
        std::vector<std::string> s = { "prog", "--gen", "1000000", "--output", "out.bin" };
        std::vector<char*> argv;
        for (auto& x : s) argv.push_back(&x[0]);
        Config cfg = parse_args(static_cast<int>(argv.size()), argv.data());
        CHECK(cfg.gen_size == 1000000ULL);
        CHECK(cfg.gen_file == "out.bin");
        CHECK(cfg.csv_output == false);
        CHECK(cfg.mode == "omp"); // mac dinh
    }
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
#ifdef _WIN32
    // Chuyen console Windows sang UTF-8 de in tieng Viet co dau khong bi loi font
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    const std::vector<TestCase> tests = {
        { "seq: [1,2,3].[4,5,6] = 32", t01_seq_basic },
        { "seq: N = 1", t02_seq_single_element },
        { "seq: vector rỗng = 0", t03_seq_empty },
        { "seq: hai vector vuông góc = 0", t04_seq_orthogonal },
        { "seq: số âm", t05_seq_negative_numbers },
        { "seq: tính giao hoán dot(A,B) = dot(B,A)", t06_seq_commutative },
        { "seq: tính tuyến tính dot(2A,B) = 2*dot(A,B)", t07_seq_linearity },
        { "seq: khác kích thước -> ném invalid_argument", t08_seq_size_mismatch_throws },
        { "omp: [1,2,3].[4,5,6] = 32", t09_omp_basic },
        { "omp: số luồng nhiều hơn số phần tử", t10_omp_more_threads_than_elements },
        { "omp: vector rỗng = 0", t11_omp_empty },
        { "omp: 1 triệu số 1 -> đúng 1000000", t12_omp_all_ones_exact },
        { "omp: khớp seq trên dữ liệu ngẫu nhiên 1 triệu", t13_omp_matches_seq_random },
        { "omp: P = 1,2,3,4,8 đều khớp seq", t14_omp_various_thread_counts },
        { "omp: N = 1001 không chia hết cho 7 luồng", t15_omp_n_not_divisible_by_threads },
        { "omp: khác kích thước -> ném invalid_argument", t16_omp_size_mismatch_throws },
        { "gen: kích thước file = 8 + 16N byte", t17_gen_file_size },
        { "gen: header ghi đúng N", t18_gen_header_equals_N },
        { "gen: cùng seed tái lập, seed khác tạo dữ liệu khác", t19_gen_reproducible_seed },
        { "gen: giá trị trong [-1,1], A khác B", t20_gen_values_in_range_and_vectors_differ },
        { "gen: N = 0 bị từ chối, không tạo file", t21_gen_zero_N_rejected },
        { "lỗi: đường dẫn sai / file không tồn tại", t22_error_handling_bad_paths },
        { "lỗi: file bị cắt ngắn (thiếu vector B)", t23_benchmark_truncated_file },
        { "lỗi: header N = 0", t24_benchmark_header_N_zero },
        { "lỗi: file thiếu header (< 8 byte)", t25_benchmark_missing_header },
        { "lỗi: kích thước file không khớp header", t26_benchmark_size_mismatch },
        { "lỗi: header N khổng lồ, bị chặn trước khi cấp phát", t27_benchmark_huge_N_header_no_alloc },
        { "benchmark: file nhỏ, seq + omp, CSV 10 cột = 70", t28_benchmark_end_to_end_csv },
        { "benchmark: in văn bản seq / omp (Speedup, Efficiency)", t29_benchmark_text_output },
        { "benchmark: sinh file rồi đọc lại, omp khớp seq", t30_benchmark_generated_file_consistent },
        { "benchmark: omp P = 1,2,4,8, cột threads đúng", t31_benchmark_omp_thread_counts },
        { "metrics: speedup / efficiency", t32_metrics_speedup_efficiency },
        { "metrics: t_omp = 0 hoặc threads = 0", t33_metrics_degenerate_inputs },
        { "parse_args: tham số hợp lệ", t34_parse_args_valid },
    };

    int passed = 0;
    std::cout << "===== CHẠY " << tests.size() << " TEST CASE =====\n";
    for (size_t i = 0; i < tests.size(); ++i) {
        bool ok = false;
        std::printf("  ... đang chạy Test %02zu\n", i + 1);
        std::fflush(stdout);
        try {
            ok = tests[i].fn();
        }
        catch (const std::exception& e) {
            std::cout << "      [ngoại lệ] " << e.what() << "\n";
        }
        std::printf("[%s] Test %02zu: %s\n", ok ? "PASS" : "FAIL", i + 1, tests[i].name);
        if (ok) ++passed;
    }
    std::cout << "=============================\n"
        << "Kết quả: " << passed << "/" << tests.size() << " test đạt\n";
    return passed == static_cast<int>(tests.size()) ? 0 : 1;
}