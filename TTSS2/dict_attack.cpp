#include "dict_attack.hpp"
#include <iostream>
#include <windows.h>
int main(int argc, char* argv[]) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    // Nếu người dùng chỉ chạy file .exe
    if (argc == 1) {
        run_interactive_menu();
        return 0;
    }

    Config cfg = parse_args(argc, argv);

    //nếu người dùng truyền từ khóa cần băm lẻ (tham số --hash không rỗng)
    if (!cfg.hash_word.empty()) {
        std::cout << hash_single_word(cfg.hash_word) << "\n";
        return 0;
    }

    //Kiểm tra tính hợp lệ của tham số
    if (cfg.wordlist_path.empty() || cfg.target_hex.empty() || (cfg.mode != "seq" && cfg.mode != "omp")) {
        print_usage(argv[0]);
        return 1;
    }

    return run_benchmark(cfg) ? 0 : 1;
}