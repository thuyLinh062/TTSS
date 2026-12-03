#include "dict_attack.hpp" 

#include <cstdlib>
#include <iostream>
#include <limits>

void print_usage(const char* prog) {
    std::cerr << "Cách dùng:\n"
        << "  1. Tạo mã hash mẫu:  " << prog << " --hash-word <mat_khau>\n"
        << "  2. Chạy thử nghiệm:  " << prog << " --mode <seq|omp> --threads <P> --wordlist <file.txt> --hash <sha256_hex> [--csv]\n"
        << "  3. Chế độ tương tác: Chạy trực tiếp không kèm tham số\n";
}

Config parse_args(int argc, char* argv[]) {
    Config cfg;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--mode" && i + 1 < argc) cfg.mode = argv[++i];
        else if (arg == "--threads" && i + 1 < argc) cfg.threads = std::stoi(argv[++i]);
        else if (arg == "--wordlist" && i + 1 < argc) cfg.wordlist_path = argv[++i];
        else if (arg == "--hash" && i + 1 < argc) cfg.target_hex = argv[++i];
        else if (arg == "--hash-word" && i + 1 < argc) cfg.hash_word = argv[++i];
        else if (arg == "--csv") cfg.csv_output = true;
        else {
            print_usage(argv[0]);
            std::exit(1);
        }
    }
    return cfg;
}

void run_interactive_menu() {
    while (true) {
        std::cout << "\n=============================================\n"
            << "   MENU CHƯƠNG TRÌNH TRA CỨU SHA-256\n"
            << "=============================================\n"
            << "  1. Tạo mã hash SHA-256 mẫu từ chuỗi\n"
            << "  2. Chạy thử nghiệm (Sequential / OpenMP)\n"
            << "  0. Thoát\n"
            << "---------------------------------------------\n"
            << "Nhập lựa chọn (0-2): ";

        int choice = -1;
        if (!(std::cin >> choice)) {
            std::cin.clear();
            std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
            std::cout << "Vui lòng chỉ nhập số (0, 1 hoặc 2)!\n";
            continue;
        }

        if (choice == 0) {
            std::cout << "Đã thoát chương trình.\n";
            break;
        }
        else if (choice == 1) {
            std::string word;
            std::cout << "Nhập chuỗi cần băm SHA-256 (vd: 123456): ";
            std::getline(std::cin >> std::ws, word);

            std::cout << "Mã SHA-256: " << hash_single_word(word) << "\n";
        }
        else if (choice == 2) {
            Config cfg;
            int mode_choice = 2;
            std::cout << "Chọn chế độ chạy (1: seq - Tuần tự | 2: omp - Đa luồng): ";
            std::cin >> mode_choice;

            if (mode_choice == 1) {
                cfg.mode = "seq";
                cfg.threads = 1;
            }
            else {
                cfg.mode = "omp";
                std::cout << "Nhập số lượng threads OpenMP (vd: 4): ";
                std::cin >> cfg.threads;
            }

            std::cout << "Nhập tên file từ điển đầu vào (vd: wordlist.txt): ";
            std::getline(std::cin >> std::ws, cfg.wordlist_path);

            std::cout << "Nhập chuỗi hash SHA-256 mục tiêu (64 ký tự hex): ";
            std::getline(std::cin >> std::ws, cfg.target_hex);

            run_benchmark(cfg);
        }
        else {
            std::cout << "Lựa chọn không hợp lệ, vui lòng chọn lại!\n";
        }
    }
}
