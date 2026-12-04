#include "dict_attack.hpp"
#include "sha256.hpp"

#include <array>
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
#include <string_view>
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

// Ghi file wordlist dang van ban, moi tu mot dong (dung line_ending tuy chon:
// "\n" hoac "\r\n" de kiem tra ca hai kieu xuong dong).
static void write_wordlist(const std::string& path, const std::vector<std::string>& words,
                            const char* line_ending = "\n") {
    std::ofstream out(path, std::ios::binary);
    for (const auto& w : words) {
        out << w << line_ending;
    }
}

// Sinh chuoi hash hex SHA-256 cua mot tu, doc lap voi hash_single_word
// (dung truc tiep SHA256::hash_bytes + bytes_to_hex, khong goi qua ham can test).
static std::string reference_hash(const std::string& word) {
    std::array<uint8_t, 32> digest;
    SHA256::hash_bytes(reinterpret_cast<const uint8_t*>(word.data()), word.size(), digest);
    return SHA256::bytes_to_hex(digest);
}

static std::array<uint8_t, 32> digest_of(const std::string& word) {
    std::array<uint8_t, 32> digest;
    SHA256::hash_bytes(reinterpret_cast<const uint8_t*>(word.data()), word.size(), digest);
    return digest;
}

static std::vector<std::string_view> to_views(const std::vector<std::string>& words) {
    std::vector<std::string_view> v;
    v.reserve(words.size());
    for (const auto& w : words) v.emplace_back(w);
    return v;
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
// NHOM 1: SHA-256 / hash_single_word (test 1-7)
// Cac vector tham chieu lay doc lap tu chuan NIST / hashlib Python,
// khong phu thuoc vao chinh ham dang kiem thu.
// ---------------------------------------------------------------
static bool t01_sha256_empty_string() {
    CHECK(hash_single_word("") ==
          "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    return true;
}
static bool t02_sha256_known_vector_abc() {
    // Vector chuan NIST cho chuoi "abc"
    CHECK(hash_single_word("abc") ==
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    return true;
}
static bool t03_sha256_known_vectors_wordlist() {
    // Doi chieu doc lap (hashlib.sha256) cho vai tu trong wordlist mau
    CHECK(hash_single_word("haha") == "090b235e9eb8f197f2dd927937222c570396d971222d9009a9189e2b6cc0a2c1");
    CHECK(hash_single_word("123456") == "8d969eef6ecad3c29a3a629280e686cf0c3f5d5a86aff3ca12020c923adc6c92");
    CHECK(hash_single_word("pnkhuong") == "7ccc442bed28568d14329da20fe27bfd35c2666cb67a0a0889aae7f5be29ba65");
    CHECK(hash_single_word("toigay") == "41a6c1fafb004faf1b4cc81c4f3f3971f4b553a7414bffb965a7900d855eb93e");
    return true;
}
static bool t04_sha256_long_input_heap_path() {
    // Chuoi dai 300 ky tu buoc phai dung nhanh cap phat heap (padded_len > 256 byte stack buffer)
    std::string s(300, 'a');
    CHECK(hash_single_word(s) == "9835fa6bf4e20a9b9ea812506302e98982721a6cf8d2cae67af57129bf21ae90");
    return true;
}
static bool t05_sha256_deterministic_and_distinct() {
    // Cung dau vao -> cung hash; dau vao khac -> hash khac
    CHECK(hash_single_word("matkhau123") == hash_single_word("matkhau123"));
    CHECK(hash_single_word("matkhau123") != hash_single_word("matkhau124"));
    return true;
}
static bool t06_sha256_output_format() {
    // Luon la chuoi hex thuong, dai dung 64 ky tu
    std::string h = hash_single_word("FormatCheck");
    CHECK(h.size() == 64);
    for (char c : h) {
        CHECK((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
    }
    return true;
}
static bool t07_sha256_hex_roundtrip() {
    // hex_to_bytes(bytes_to_hex(x)) == x, va chap nhan hex viet hoa
    auto digest = digest_of("RoundTrip");
    std::string hex_lower = SHA256::bytes_to_hex(digest);
    std::string hex_upper = hex_lower;
    for (char& c : hex_upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    CHECK(SHA256::hex_to_bytes(hex_lower) == digest);
    CHECK(SHA256::hex_to_bytes(hex_upper) == digest);
    return true;
}

// ---------------------------------------------------------------
// NHOM 2: attack_sequential (test 8-14)
// ---------------------------------------------------------------
static bool t08_seq_finds_existing_word() {
    std::vector<std::string> words = {"haha", "12345", "pnkhuong", "toigay"};
    auto target = digest_of("pnkhuong");
    CHECK(attack_sequential(to_views(words), target) == 2);
    return true;
}
static bool t09_seq_not_found_returns_minus_one() {
    std::vector<std::string> words = {"haha", "12345", "pnkhuong", "toigay"};
    auto target = digest_of("khongtontai_xyz");
    CHECK(attack_sequential(to_views(words), target) == -1);
    return true;
}
static bool t10_seq_empty_wordlist() {
    std::vector<std::string_view> words;
    auto target = digest_of("abc");
    CHECK(attack_sequential(words, target) == -1);
    return true;
}
static bool t11_seq_single_element_match() {
    std::vector<std::string> words = {"onlyword"};
    auto target = digest_of("onlyword");
    CHECK(attack_sequential(to_views(words), target) == 0);
    return true;
}
static bool t12_seq_match_at_last_position() {
    std::vector<std::string> words = {"a1", "a2", "a3", "a4", "target_pw"};
    auto target = digest_of("target_pw");
    CHECK(attack_sequential(to_views(words), target) == 4);
    return true;
}
static bool t13_seq_case_sensitive() {
    // "ABC" va "abc" phai cho hash khac nhau -> khong duoc khop nham
    std::vector<std::string> words = {"ABC"};
    auto target = digest_of("abc");
    CHECK(attack_sequential(to_views(words), target) == -1);
    return true;
}
static bool t14_seq_large_wordlist_known_position() {
    // Danh sach lon (50,000 tu sinh tu chuoi so), muc tieu nam o vi tri xac dinh truoc
    std::vector<std::string> words;
    words.reserve(50000);
    for (int i = 0; i < 50000; ++i) words.push_back("user_" + std::to_string(i));
    const int64_t target_pos = 37123;
    auto target = digest_of(words[static_cast<size_t>(target_pos)]);
    CHECK(attack_sequential(to_views(words), target) == target_pos);
    return true;
}

// ---------------------------------------------------------------
// NHOM 3: attack_openmp (test 15-21)
// ---------------------------------------------------------------
static bool t15_omp_matches_seq_basic() {
    std::vector<std::string> words = {"haha", "12345", "pnkhuong", "toigay"};
    auto target = digest_of("pnkhuong");
    omp_set_num_threads(4);
    CHECK(attack_openmp(to_views(words), target) == 2);
    return true;
}
static bool t16_omp_not_found() {
    std::vector<std::string> words = {"haha", "12345", "pnkhuong", "toigay"};
    auto target = digest_of("khongtontai_xyz");
    omp_set_num_threads(4);
    CHECK(attack_openmp(to_views(words), target) == -1);
    return true;
}
static bool t17_omp_empty_wordlist() {
    std::vector<std::string_view> words;
    auto target = digest_of("abc");
    omp_set_num_threads(4);
    CHECK(attack_openmp(words, target) == -1);
    return true;
}
static bool t18_omp_more_threads_than_words() {
    std::vector<std::string> words = {"only_one"};
    auto target = digest_of("only_one");
    omp_set_num_threads(16);
    CHECK(attack_openmp(to_views(words), target) == 0);
    return true;
}
static bool t19_omp_various_thread_counts() {
    std::vector<std::string> words;
    words.reserve(20000);
    for (int i = 0; i < 20000; ++i) words.push_back("acc_" + std::to_string(i) + "_x");
    const int64_t target_pos = 12345;
    auto target = digest_of(words[static_cast<size_t>(target_pos)]);
    auto views = to_views(words);
    for (int p : {1, 2, 3, 4, 8}) {
        omp_set_num_threads(p);
        CHECK(attack_openmp(views, target) == target_pos);
    }
    return true;
}
static bool t20_omp_n_not_divisible_by_threads() {
    // N = 1001, 7 luong: khong chia het so phan tu cho so luong, van phai dung
    std::vector<std::string> words;
    words.reserve(1001);
    for (int i = 0; i < 1001; ++i) words.push_back("w" + std::to_string(i));
    const int64_t target_pos = 777;
    auto target = digest_of(words[static_cast<size_t>(target_pos)]);
    omp_set_num_threads(7);
    CHECK(attack_openmp(to_views(words), target) == target_pos);
    return true;
}
static bool t21_omp_matches_seq_on_miss_various_threads() {
    std::vector<std::string> words;
    words.reserve(5000);
    for (int i = 0; i < 5000; ++i) words.push_back("nope_" + std::to_string(i));
    auto target = digest_of("hash_khong_ton_tai_trong_danh_sach");
    auto views = to_views(words);
    for (int p : {1, 2, 4, 8}) {
        omp_set_num_threads(p);
        CHECK(attack_openmp(views, target) == -1);
    }
    return true;
}

// ---------------------------------------------------------------
// NHOM 4: Xu ly loi cua run_benchmark (test 22-27)
// ---------------------------------------------------------------
static bool t22_error_hash_wrong_length() {
    TempFile f("tmp_wl_err1.txt");
    write_wordlist(f.path, {"a", "b", "c"});
    Config cfg;
    cfg.mode = "seq";
    cfg.wordlist_path = f.path;
    cfg.target_hex = "abcd"; // qua ngan, phai dung 64 ky tu
    std::string text;
    CHECK(run_capture(cfg, text) == false);
    CHECK(has_error_prefix(text));
    return true;
}
static bool t23_error_wordlist_not_found() {
    Config cfg;
    cfg.mode = "seq";
    cfg.wordlist_path = "file_khong_ton_tai_xyz.txt";
    cfg.target_hex = reference_hash("abc");
    std::string text;
    CHECK(run_capture(cfg, text) == false);
    CHECK(has_error_prefix(text));
    CHECK(text.find(cfg.wordlist_path) != std::string::npos);
    return true;
}
static bool t24_error_hash_invalid_hex_chars_throws() {
    // Luu y: day la hanh vi THUC TE cua run_benchmark - khi chuoi hash du 64 ky tu
    // nhung chua ky tu khong phai hex, SHA256::hex_to_bytes/std::stoul nem
    // std::invalid_argument va run_benchmark KHONG bat ngoai le nay (khong co try/catch).
    // Chuong trinh dong lap se bi std::terminate/abort; o day ta xac nhan dung
    // loai ngoai le duoc nem ra de ghi nhan hanh vi nay ro rang trong bo test.
    TempFile f("tmp_wl_err2.txt");
    write_wordlist(f.path, {"a", "b", "c"});
    Config cfg;
    cfg.mode = "seq";
    cfg.wordlist_path = f.path;
    cfg.target_hex = std::string("zz") + std::string(62, 'a'); // du 64 ky tu nhung co 'z' khong hop le
    bool thrown = false;
    try {
        (void)run_benchmark(cfg); // gia tri tra ve khong can dung, chi quan tam ngoai le nem ra
    } catch (const std::invalid_argument&) {
        thrown = true;
    }
    CHECK(thrown);
    return true;
}
static bool t25_empty_wordlist_not_an_error() {
    // Wordlist rong (0 byte) khong bi coi la loi: tra ve true, mat khau = NOT_FOUND
    TempFile f("tmp_wl_empty.txt");
    { std::ofstream o(f.path, std::ios::binary); }
    Config cfg;
    cfg.mode = "seq";
    cfg.wordlist_path = f.path;
    cfg.target_hex = reference_hash("bat_ky_mat_khau_nao");
    std::string text;
    CHECK(run_capture(cfg, text) == true);
    CHECK(text.find("NOT_FOUND") != std::string::npos);
    return true;
}
static bool t26_not_found_reported_as_NOT_FOUND_csv() {
    TempFile f("tmp_wl_nf.txt");
    write_wordlist(f.path, {"x1", "x2", "x3"});
    Config cfg;
    cfg.mode = "seq";
    cfg.wordlist_path = f.path;
    cfg.target_hex = reference_hash("mat_khau_khong_co_trong_list");
    cfg.csv_output = true;
    std::string text;
    CHECK(run_capture(cfg, text) == true);
    auto parts = split_csv(text);
    CHECK(parts.size() == 10);
    CHECK(parts[9] == "NOT_FOUND");
    return true;
}
static bool t27_crlf_line_endings_handled() {
    // File wordlist dang \r\n (giong wordlist.txt goc) phai duoc tach dong dung,
    // khong de lai ky tu '\r' trong tu (neu khong hash se sai).
    TempFile f("tmp_wl_crlf.txt");
    write_wordlist(f.path, {"haha", "12345", "pnkhuong", "toigay"}, "\r\n");
    Config cfg;
    cfg.mode = "seq";
    cfg.wordlist_path = f.path;
    cfg.target_hex = reference_hash("pnkhuong");
    cfg.csv_output = true;
    std::string text;
    CHECK(run_capture(cfg, text) == true);
    auto parts = split_csv(text);
    CHECK(parts.size() == 10);
    CHECK(parts[2] == "4");          // tong so tu = 4
    CHECK(parts[9] == "pnkhuong");   // khop dung, khong dinh '\r'
    return true;
}

// ---------------------------------------------------------------
// NHOM 5: run_benchmark end-to-end (test 28-32)
// ---------------------------------------------------------------
static bool t28_benchmark_end_to_end_csv_10_cols() {
    // CSV gom 10 cot:
    // mode,threads,total_words,t_init,t_io,t_comp,t_total,speedup,efficiency,cracked_pw
    TempFile f("tmp_bench_small.txt");
    write_wordlist(f.path, {"haha", "12345", "pnkhuong", "toigay"});
    const std::string target = reference_hash("pnkhuong");

    for (const char* mode : {"seq", "omp"}) {
        Config cfg;
        cfg.mode = mode;
        cfg.threads = 2;
        cfg.wordlist_path = f.path;
        cfg.target_hex = target;
        cfg.csv_output = true;

        std::string text;
        CHECK(run_capture(cfg, text));
        auto parts = split_csv(text);

        CHECK(parts.size() == 10);
        CHECK(parts[0] == mode);
        CHECK(parts[1] == (std::string(mode) == "seq" ? "1" : "2"));
        CHECK(parts[2] == "4");

        CHECK(std::stod(parts[3]) >= 0.0); // t_init
        CHECK(std::stod(parts[4]) >= 0.0); // t_io
        CHECK(std::stod(parts[5]) >= 0.0); // t_comp

        double sum3 = std::stod(parts[3]) + std::stod(parts[4]) + std::stod(parts[5]);
        CHECK(near(std::stod(parts[6]), sum3, 1e-5)); // t_total

        // Khac voi TTSS1: TTSS2 LUON ghi so vao speedup/efficiency (ke ca mode seq,
        // voi gia tri mac dinh 1.0 / 100.0), khong de trong cot nhu TTSS1.
        CHECK(std::stod(parts[7]) > 0.0); // speedup
        CHECK(std::stod(parts[8]) > 0.0); // efficiency
        if (std::string(mode) == "seq") {
            CHECK(near(std::stod(parts[7]), 1.0, 1e-9));
            CHECK(near(std::stod(parts[8]), 100.0, 1e-6));
        }

        CHECK(parts[9] == "pnkhuong"); // mat khau tim duoc
    }
    return true;
}
static bool t29_benchmark_text_output_fields() {
    TempFile f("tmp_bench_text.txt");
    write_wordlist(f.path, {"haha", "12345", "pnkhuong", "toigay"});
    Config cfg;
    cfg.wordlist_path = f.path;
    cfg.target_hex = reference_hash("pnkhuong");
    cfg.threads = 2;
    cfg.csv_output = false;
    std::string text;

    cfg.mode = "seq";
    CHECK(run_capture(cfg, text));
    CHECK(text.find("T_init") != std::string::npos);
    CHECK(text.find("T_IO") != std::string::npos);
    CHECK(text.find("T_compute") != std::string::npos);
    CHECK(text.find("T_total") != std::string::npos);
    CHECK(text.find("Mật khẩu tìm") != std::string::npos);
    CHECK(text.find("pnkhuong") != std::string::npos);
    CHECK(text.find("Speedup") == std::string::npos); // seq khong in Speedup/Kiem tra khop

    cfg.mode = "omp";
    CHECK(run_capture(cfg, text));
    CHECK(text.find("T_seq_ref") != std::string::npos);
    CHECK(text.find("Speedup") != std::string::npos);
    CHECK(text.find("Efficiency") != std::string::npos);
    CHECK(text.find("Kiểm tra khớp") != std::string::npos);
    CHECK(text.find("SAI L") == std::string::npos); // khong bao "SAI LECH"
    return true;
}
static bool t30_benchmark_omp_thread_counts_consistent() {
    TempFile f("tmp_bench_threads.txt");
    write_wordlist(f.path, {"haha", "12345", "pnkhuong", "toigay"});
    const std::string target = reference_hash("toigay");
    for (int p : {1, 2, 4, 8}) {
        Config cfg;
        cfg.mode = "omp";
        cfg.threads = p;
        cfg.wordlist_path = f.path;
        cfg.target_hex = target;
        cfg.csv_output = true;
        std::string text;
        CHECK(run_capture(cfg, text));
        auto parts = split_csv(text);
        CHECK(parts.size() == 10);
        CHECK(parts[1] == std::to_string(p));
        CHECK(parts[9] == "toigay");
    }
    return true;
}
static bool t31_benchmark_wordlist_total_count_matches() {
    // total_words (cot thu 3) phai phan anh dung so dong thuc te trong wordlist
    TempFile f("tmp_bench_count.txt");
    std::vector<std::string> words;
    for (int i = 0; i < 237; ++i) words.push_back("acc" + std::to_string(i));
    write_wordlist(f.path, words);

    Config cfg;
    cfg.mode = "seq";
    cfg.wordlist_path = f.path;
    cfg.target_hex = reference_hash("khong_co_trong_list");
    cfg.csv_output = true;
    std::string text;
    CHECK(run_capture(cfg, text));
    auto parts = split_csv(text);
    CHECK(parts.size() == 10);
    CHECK(parts[2] == "237");
    return true;
}
static bool t32_benchmark_generated_wordlist_consistent_e2e() {
    // End-to-end: tao wordlist lon, chon 1 tu lam "mat khau dung", chay omp va
    // doi chieu voi ket qua tinh doc lap tu attack_sequential.
    TempFile f("tmp_e2e_wl.txt");
    std::vector<std::string> words;
    words.reserve(100000);
    for (int i = 0; i < 100000; ++i) words.push_back("pw" + std::to_string(i));
    const size_t secret_pos = 54321;
    write_wordlist(f.path, words);

    auto views = to_views(words);
    auto target = digest_of(words[secret_pos]);
    int64_t ref_idx = attack_sequential(views, target);
    CHECK(ref_idx == static_cast<int64_t>(secret_pos));

    Config cfg;
    cfg.mode = "omp";
    cfg.threads = 4;
    cfg.wordlist_path = f.path;
    cfg.target_hex = SHA256::bytes_to_hex(target);
    cfg.csv_output = true;
    std::string text;
    CHECK(run_capture(cfg, text));
    auto parts = split_csv(text);
    CHECK(parts.size() == 10);
    CHECK(parts[2] == std::to_string(words.size()));
    CHECK(parts[9] == words[secret_pos]);
    return true;
}

// ---------------------------------------------------------------
// NHOM 6: parse_args (test 33)
// ---------------------------------------------------------------
static bool t33_parse_args_valid() {
    // Nhanh chay thu nghiem: --mode/--threads/--wordlist/--hash/--csv
    {
        std::vector<std::string> s = {"prog", "--mode", "seq", "--threads", "8",
                                      "--wordlist", "wl.txt", "--hash", "deadbeef", "--csv"};
        std::vector<char*> argv;
        for (auto& x : s) argv.push_back(&x[0]);
        Config cfg = parse_args(static_cast<int>(argv.size()), argv.data());
        CHECK(cfg.mode == "seq");
        CHECK(cfg.threads == 8);
        CHECK(cfg.wordlist_path == "wl.txt");
        CHECK(cfg.target_hex == "deadbeef");
        CHECK(cfg.csv_output == true);
        CHECK(cfg.hash_word.empty());
    }
    // Nhanh tien ich sinh hash mau: --hash-word
    {
        std::vector<std::string> s = {"prog", "--hash-word", "mat_khau_mau"};
        std::vector<char*> argv;
        for (auto& x : s) argv.push_back(&x[0]);
        Config cfg = parse_args(static_cast<int>(argv.size()), argv.data());
        CHECK(cfg.hash_word == "mat_khau_mau");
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
        {"sha256: chuỗi rỗng", t01_sha256_empty_string},
        {"sha256: vector NIST 'abc'", t02_sha256_known_vector_abc},
        {"sha256: các từ trong wordlist mẫu", t03_sha256_known_vectors_wordlist},
        {"sha256: chuỗi dài 300 ký tự (nhánh cấp phát heap)", t04_sha256_long_input_heap_path},
        {"sha256: tất định và phân biệt đầu vào khác nhau", t05_sha256_deterministic_and_distinct},
        {"sha256: định dạng hex thường, 64 ký tự", t06_sha256_output_format},
        {"sha256: hex_to_bytes/bytes_to_hex roundtrip + hoa/thường", t07_sha256_hex_roundtrip},
        {"seq: tìm đúng vị trí từ có trong danh sách", t08_seq_finds_existing_word},
        {"seq: không tìm thấy trả về -1", t09_seq_not_found_returns_minus_one},
        {"seq: danh sách rỗng trả về -1", t10_seq_empty_wordlist},
        {"seq: danh sách 1 phần tử, khớp", t11_seq_single_element_match},
        {"seq: khớp ở vị trí cuối cùng", t12_seq_match_at_last_position},
        {"seq: phân biệt hoa/thường (ABC != abc)", t13_seq_case_sensitive},
        {"seq: danh sách lớn 50000 từ, vị trí xác định trước", t14_seq_large_wordlist_known_position},
        {"omp: khớp seq trên ví dụ cơ bản", t15_omp_matches_seq_basic},
        {"omp: không tìm thấy trả về -1", t16_omp_not_found},
        {"omp: danh sách rỗng trả về -1", t17_omp_empty_wordlist},
        {"omp: số luồng nhiều hơn số từ", t18_omp_more_threads_than_words},
        {"omp: P = 1,2,3,4,8 đều tìm đúng vị trí", t19_omp_various_thread_counts},
        {"omp: N = 1001 không chia hết cho 7 luồng", t20_omp_n_not_divisible_by_threads},
        {"omp: khớp seq khi KHÔNG tìm thấy, nhiều mức threads", t21_omp_matches_seq_on_miss_various_threads},
        {"lỗi: --hash sai độ dài (khác 64 ký tự)", t22_error_hash_wrong_length},
        {"lỗi: đường dẫn wordlist không tồn tại", t23_error_wordlist_not_found},
        {"lỗi: --hash đủ 64 ký tự nhưng chứa ký tự không-hex -> ném ngoại lệ", t24_error_hash_invalid_hex_chars_throws},
        {"wordlist rỗng: không phải lỗi, kết quả NOT_FOUND", t25_empty_wordlist_not_an_error},
        {"không tìm thấy: cột cuối CSV = NOT_FOUND", t26_not_found_reported_as_NOT_FOUND_csv},
        {"wordlist dạng CRLF được tách dòng đúng", t27_crlf_line_endings_handled},
        {"benchmark: seq + omp, CSV đủ 10 cột", t28_benchmark_end_to_end_csv_10_cols},
        {"benchmark: in văn bản seq / omp (Speedup, Efficiency)", t29_benchmark_text_output_fields},
        {"benchmark: omp P = 1,2,4,8, cột threads và mật khẩu đúng", t30_benchmark_omp_thread_counts_consistent},
        {"benchmark: cột total_words khớp số dòng wordlist", t31_benchmark_wordlist_total_count_matches},
        {"benchmark: sinh wordlist lớn, omp khớp kết quả tính độc lập", t32_benchmark_generated_wordlist_consistent_e2e},
        {"parse_args: tham số hợp lệ", t33_parse_args_valid},
    };

    int passed = 0;
    std::cout << "===== CHẠY " << tests.size() << " TEST CASE =====\n";
    for (size_t i = 0; i < tests.size(); ++i) {
        bool ok = false;
        std::printf("  ... đang chạy Test %02zu\n", i + 1);
        std::fflush(stdout);
        try {
            ok = tests[i].fn();
        } catch (const std::exception& e) {
            std::cout << "      [ngoại lệ] " << e.what() << "\n";
        }
        std::printf("[%s] Test %02zu: %s\n", ok ? "PASS" : "FAIL", i + 1, tests[i].name);
        if (ok) ++passed;
    }
    std::cout << "=============================\n"
              << "Kết quả: " << passed << "/" << tests.size() << " test đạt\n";
    return passed == static_cast<int>(tests.size()) ? 0 : 1;
}