#include "dot_product.hpp"

#include <cctype>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {

    // Hàm kiểm tra chuỗi số nguyên dương an toàn (chặn dấu '-', khoảng trắng và ký tự thừa)
    bool parse_positive_uint64(const std::string& s, uint64_t& out) {
        if (s.empty() || s[0] == '-' || s[0] == '+') return false;
        for (unsigned char c : s) {
            if (!std::isdigit(c)) return false;
        }
        try {
            size_t pos = 0;
            uint64_t val = std::stoull(s, &pos);
            if (pos != s.size() || val == 0) return false;
            out = val;
            return true;
        }
        catch (...) {
            return false;
        }
    }

    // Hàm kiểm tra chuỗi số nguyên không âm (cho phép seed = 0)
    bool parse_non_negative_uint64(const std::string& s, uint64_t& out) {
        if (s.empty() || s[0] == '-' || s[0] == '+') return false;
        for (unsigned char c : s) {
            if (!std::isdigit(c)) return false;
        }
        try {
            size_t pos = 0;
            uint64_t val = std::stoull(s, &pos);
            if (pos != s.size()) return false;
            out = val;
            return true;
        }
        catch (...) {
            return false;
        }
    }

    bool parse_positive_int(const std::string& s, int& out) {
        uint64_t val = 0;
        if (!parse_positive_uint64(s, val) || val > static_cast<uint64_t>((std::numeric_limits<int>::max)())) {
            return false;
        }
        out = static_cast<int>(val);
        return true;
    }

    void clear_bad_input() {
        std::cin.clear();
        std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
    }

} // namespace

void print_usage(const char* prog) {
    std::cerr << "Cách dùng:\n"
        << "  1. Sinh dữ liệu mẫu: " << prog << " --gen <N> --output <file.bin> [--seed <S>]\n"
        << "  2. Chạy thử nghiệm:  " << prog << " --mode <seq|omp|compare> --threads <P> --input <file.bin> [--csv]\n"
        << "  3. Chế độ tương tác: Chạy trực tiếp không kèm tham số\n";
}

Config parse_args(int argc, char* argv[]) {
    Config cfg;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--mode" && i + 1 < argc) {
            cfg.mode = argv[++i];
            if (cfg.mode != "seq" && cfg.mode != "omp" && cfg.mode != "compare") {
                std::cerr << "Lỗi: --mode chỉ chấp nhận 'seq', 'omp' hoặc 'compare'!\n";
                std::exit(1);
            }
        }
        else if (arg == "--threads" && i + 1 < argc) {
            if (!parse_positive_int(argv[++i], cfg.threads)) {
                std::cerr << "Lỗi: --threads phải là số nguyên dương >= 1!\n";
                std::exit(1);
            }
        }
        else if (arg == "--input" && i + 1 < argc) {
            cfg.input_file = argv[++i];
        }
        else if (arg == "--output" && i + 1 < argc) {
            cfg.gen_file = argv[++i];
        }
        else if (arg == "--gen" && i + 1 < argc) {
            if (!parse_positive_uint64(argv[++i], cfg.gen_size)) {
                std::cerr << "Lỗi: --gen phải là số nguyên dương N > 0!\n";
                std::exit(1);
            }
        }
        else if (arg == "--seed" && i + 1 < argc) {
            if (!parse_non_negative_uint64(argv[++i], cfg.seed)) {
                std::cerr << "Lỗi: --seed phải là số nguyên không âm >= 0!\n";
                std::exit(1);
            }
        }
        else if (arg == "--csv") {
            cfg.csv_output = true;
        }
        else {
            print_usage(argv[0]);
            std::exit(1);
        }
    }
    return cfg;
}

void run_interactive_menu() {
    while (true) {
        std::cout << "\n==========================================\n"
            << "   MENU CHƯƠNG TRÌNH TÍCH VÔ HƯỚNG\n"
            << "==========================================\n"
            << "  1. Sinh dữ liệu mẫu (.bin)\n"
            << "  2. Chạy thử nghiệm (Sequential / OpenMP / Compare)\n"
            << "  0. Thoát\n"
            << "------------------------------------------\n"
            << "Nhập lựa chọn (0-2): ";

        int choice = -1;
        if (!(std::cin >> choice)) {
            if (std::cin.eof()) {
                std::cout << "\nKết thúc luồng nhập (EOF). Thoát chương trình.\n";
                break;
            }
            clear_bad_input();
            std::cout << "Vui lòng chỉ nhập số (0, 1 hoặc 2)!\n";
            continue;
        }

        if (choice == 0) {
            std::cout << "Đã thoát chương trình.\n";
            break;
        }
        else if (choice == 1) {
            std::string n_str, filepath;
            uint64_t N = 0;

            std::cout << "Nhập số lượng phần tử N (vd: 10000000): ";
            if (!(std::cin >> n_str)) {
                if (std::cin.eof()) break;
                clear_bad_input();
                continue;
            }
            if (!parse_positive_uint64(n_str, N)) {
                std::cout << "Lỗi: N phải là số nguyên dương > 0!\n";
                clear_bad_input();
                continue;
            }

            std::cout << "Nhập tên file xuất ra (vd: data.bin): ";
            if (!std::getline(std::cin >> std::ws, filepath) || filepath.empty()) {
                if (std::cin.eof()) break;
                std::cout << "Lỗi: Tên file không hợp lệ!\n";
                continue;
            }

            generate_binary_data(filepath, N);
        }
        else if (choice == 2) {
            Config cfg;
            int mode_choice = 0;

            std::cout << "Chọn chế độ chạy (1: seq - Tuần tự | 2: omp - Đa luồng | 3: compare - So sánh & tính Speedup): ";
            if (!(std::cin >> mode_choice) || (mode_choice < 1 || mode_choice > 3)) {
                if (std::cin.eof()) break;
                clear_bad_input();
                std::cout << "Lỗi: Vui lòng chọn 1, 2 hoặc 3!\n";
                continue;
            }

            if (mode_choice == 1) {
                cfg.mode = "seq";
                cfg.threads = 1;
            }
            else {
                cfg.mode = (mode_choice == 2) ? "omp" : "compare";
                std::string t_str;
                std::cout << "Nhập số lượng threads OpenMP (vd: 4): ";
                if (!(std::cin >> t_str)) {
                    if (std::cin.eof()) break;
                    clear_bad_input();
                    continue;
                }
                if (!parse_positive_int(t_str, cfg.threads)) {
                    std::cout << "Lỗi: Số lượng threads phải là số nguyên dương >= 1!\n";
                    clear_bad_input();
                    continue;
                }
            }

            std::cout << "Nhập tên file dữ liệu đầu vào (vd: data.bin): ";
            if (!std::getline(std::cin >> std::ws, cfg.input_file) || cfg.input_file.empty()) {
                if (std::cin.eof()) break;
                std::cout << "Lỗi: Tên file không hợp lệ!\n";
                continue;
            }

            run_benchmark(cfg);
        }
        else {
            std::cout << "Lựa chọn không hợp lệ, vui lòng chọn lại!\n";
        }
    }
}