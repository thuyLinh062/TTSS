#include "dot_product.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    
    if (argc == 1) {    // Nếu người dùng không truyền thêm tham số nào
        run_interactive_menu(); // Mở giao diện menu tương tác 
        return 0;
    }

    Config cfg = parse_args(argc, argv);

    //Kiểm tra nếu người dùng yêu cầu tạo file mới
    if (cfg.gen_size > 0) {
        if (cfg.gen_file.empty()) {
            print_usage(argv[0]);
            return 1;
        }
        
        return generate_binary_data(cfg.gen_file, cfg.gen_size, cfg.seed) ? 0 : 1;  // Gọi hàm sinh dữ liệu
    }

    //Kiểm tra điều kiện để chạy tính toán
    if (cfg.input_file.empty() || (cfg.mode != "seq" && cfg.mode != "omp" && cfg.mode != "compare")) {
        print_usage(argv[0]);
        return 1;
    }

    //Chạy tính toán tích vô hướng và đo hiệu năng
    return run_benchmark(cfg) ? 0 : 1;
}