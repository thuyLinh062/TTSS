#include "dict_attack.hpp"
#include "sha256.hpp"

#include <atomic>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <omp.h>

using Clock = std::chrono::steady_clock;

struct Metrics {
    double speedup = 1.0;       
    double efficiency = 100.0;  
};

//Hàm tính toán Speedup và Efficiency 
Metrics calc_metrics(double t_seq, double t_omp, int threads) {
    Metrics m; 
    if (t_omp > 0.0 && threads > 0) {
        m.speedup = t_seq / t_omp;                      
        m.efficiency = (m.speedup / threads) * 100.0;   
    }
    return m; 
}

//băm một chuỗi mật khẩu đơn lẻ và trả về chuỗi mã băm dạng hex (64 ký tự)
std::string hash_single_word(const std::string& word) {
    std::array<uint8_t, 32> digest; // Mảng 32 byte chứa kết quả băm thô
    SHA256::hash_bytes(reinterpret_cast<const uint8_t*>(word.data()),
        word.size(), digest);
    // Chuyển mảng 32 byte thô thành chuỗi ký tự hex 
    return SHA256::bytes_to_hex(digest);
}

// Hàm tấn công từ điển tuần tự
int64_t attack_sequential(const std::vector<std::string_view>& words, const std::array<uint8_t, 32>& target_digest) {
    std::array<uint8_t, 32> digest;     // Bộ đệm 32 byte lưu kết quả băm của từng từ đang xét
    const int64_t n = static_cast<int64_t>(words.size());   // Tổng số từ trong từ điển
    for (int64_t i = 0; i < n; ++i) {
        SHA256::hash_bytes(reinterpret_cast<const uint8_t*>(words[i].data()), words[i].size(), digest); // Băm từ thứ i và ghi kết quả vào mảng digest
        if (digest == target_digest) {
            return i;
        }
    }
    return -1;
}

// Hàm tấn công từ điển song song sử dụng OpenMP
int64_t attack_openmp(const std::vector<std::string_view>& words, const std::array<uint8_t, 32>& target_digest) {
    std::atomic<bool> found{ false };
    std::atomic<int64_t> found_idx{ -1 };
    const int64_t n = static_cast<int64_t>(words.size()); // Tổng số từ cần kiểm tra

#pragma omp parallel
    {
        
        std::array<uint8_t, 32> local_digest;   // Mỗi luồng tự tạo một mảng local_digest riêng trên stack của luồng đó

#pragma omp for schedule(static)
        for (int64_t i = 0; i < n; ++i) {
            
            if (found.load(std::memory_order_relaxed)) {
                continue;       //nếu luồng khác đã tìm ra mật khẩu rồi thì bỏ qua các vòng lặp còn lại
            }
            SHA256::hash_bytes(reinterpret_cast<const uint8_t*>(words[i].data()), words[i].size(), local_digest);
            
            if (local_digest == target_digest) {    // nếu kết quả băm khớp với mã mục tiêu
                found.store(true, std::memory_order_relaxed);
                int64_t expected = -1; 
                found_idx.compare_exchange_strong(expected, i, std::memory_order_relaxed);
            }
        }
    }
    return found_idx.load(std::memory_order_relaxed);
}

//in kết quả chạy và các thông số đo thời gian ra màn hình
void print_benchmark_result(const Config& cfg, size_t total_words, const std::string& cracked_pw, bool is_match, double t_init, double t_io, double t_comp_seq, double t_comp_omp) {
    double t_comp = (cfg.mode == "seq") ? t_comp_seq : t_comp_omp;
    double t_tot = t_init + t_io + t_comp;
    Metrics m = (cfg.mode == "seq") ? Metrics{ 1.0, 100.0 } : calc_metrics(t_comp_seq, t_comp_omp, cfg.threads);

    // Nếu người dùng bật cờ xuất định dạng CSV
    if (cfg.csv_output) {
        std::cout << cfg.mode << "," << cfg.threads << "," << total_words << ","
            << std::fixed << std::setprecision(6) 
            << t_init << "," << t_io << "," << t_comp << "," << t_tot << ","
            << std::setprecision(4) << m.speedup << "," << m.efficiency << ","
            << cracked_pw << "\n";
    }
    else {
        std::cout << "\n=== KẾT QUẢ BÀI 2: TẤN CÔNG TỪ ĐIỂN (SHA-256) ===\n"
            << "Chế độ        : " << cfg.mode << " (Threads: " << cfg.threads << ")\n"
            << "Số từ kiểm tra: " << total_words << "\n"
            << "Mật khẩu tìm  : " << cracked_pw << "\n"
            << std::fixed << std::setprecision(6)
            << "T_init (s)    : " << t_init << "\n"
            << "T_IO (s)      : " << t_io << "\n"
            << "T_compute (s) : " << t_comp << "\n"
            << "T_total (s)   : " << t_tot << "\n";

        //Nếu đang ở chế độ song song OpenMP thì in thêm phần đối chiếu với bản tuần tự
        if (cfg.mode == "omp") {
            std::cout << "-------------------------------------------------\n"
                << "T_seq_ref (s) : " << t_comp_seq << "\n"
                << std::setprecision(4)
                << "Speedup       : " << m.speedup << "x\n"
                << "Efficiency    : " << m.efficiency << "%\n"
                << "Kiểm tra khớp : " << (is_match ? "CHÍNH XÁC" : "SAI LỆCH!") << "\n";
        }
    }
}

// Hàm điều phối chính
bool run_benchmark(Config cfg) {
    
    if (cfg.target_hex.size() != 64) {  // Kiểm tra SHA-256 luôn dài đúng 64 ký tự hex = 32 byte
        std::cerr << "Lỗi: Chuỗi hash SHA-256 phải gồm đúng 64 ký tự hex!\n";
        return false;
    }

    //giai đoạn 1: T_init
    auto t0_init = Clock::now(); // Bấm giờ bắt đầu giai đoạn khởi tạo
    if (cfg.mode == "omp") {
        omp_set_num_threads(cfg.threads); 
    }
    else {
        cfg.threads = 1; 
    }
    // Chuyển chuỗi hex mục tiêu 64 ký tự thành mảng 32 byte thô để so sánh nhanh trong vòng lặp
    std::array<uint8_t, 32> target_digest = SHA256::hex_to_bytes(cfg.target_hex);
    std::string raw_buffer;                 
    std::vector<std::string_view> words;    
    auto t1_init = Clock::now(); 

    //giai đoạn 2: T_IO
    auto t0_io = Clock::now();

    std::ifstream in(cfg.wordlist_path, std::ios::binary | std::ios::ate);
    if (!in) { 
        std::cerr << "Lỗi: Không thể mở file wordlist: " << cfg.wordlist_path << "\n";
        return false;
    }
    std::streamsize file_size = in.tellg();
    in.seekg(0, std::ios::beg);             

    raw_buffer.resize(static_cast<size_t>(file_size));
    if (file_size > 0) {
        in.read(&raw_buffer[0], file_size); 
    }
    in.close(); 

    // giả sử trung bình mỗi mật khẩu dài ~8 byte
    words.reserve(static_cast<size_t>(file_size / 8) + 1);
    size_t start = 0; 
    for (size_t i = 0; i < raw_buffer.size(); ++i) {
        if (raw_buffer[i] == '\n') { // Khi gặp ký tự xuống dòng
            size_t end = (i > start && raw_buffer[i - 1] == '\r') ? (i - 1) : i;    // Nếu trước '\n' là '\r' thì lùi lại 1 ký tự để bỏ '\r'
            if (end > start) {
                words.emplace_back(raw_buffer.data() + start, end - start);     // Tạo string_view
            }
            start = i + 1;
        }
    }
    //nếu dòng cuối cùng của file không có ký tự '\n' ở cuối
    if (start < raw_buffer.size()) {
        words.emplace_back(raw_buffer.data() + start, raw_buffer.size() - start);
    }
    auto t1_io = Clock::now();

    //giai đoạn 3: T_compute
    double t_comp_seq = 0.0;   
    double t_comp_omp = 0.0; 
    int64_t matched_idx = -1; 
    bool is_match = true;

    // nếu người dùng chỉ yêu cầu chạy tuần tự
    if (cfg.mode == "seq") {
        auto t0 = Clock::now();
        matched_idx = attack_sequential(words, target_digest);
        auto t1 = Clock::now();
        t_comp_seq = std::chrono::duration<double>(t1 - t0).count();
    }
    //nếu người dùng chọn chế độ song song OpenMP
    else {
        // Chạy bản tuần tự trước để lấy mốc thời gian chuẩn T_seq và đối chiếu kết quả
        auto t0_s = Clock::now();
        int64_t idx_seq = attack_sequential(words, target_digest);
        auto t1_s = Clock::now();
        t_comp_seq = std::chrono::duration<double>(t1_s - t0_s).count();

        // Chạy bản song song OpenMP để đo thời gian tăng tốc T_omp
        auto t0_o = Clock::now();
        matched_idx = attack_openmp(words, target_digest);
        auto t1_o = Clock::now();
        t_comp_omp = std::chrono::duration<double>(t1_o - t0_o).count();

        // Kiểm tra xem bản song song có tìm ra đúng vị trí như bản tuần tự hay không
        is_match = (idx_seq == matched_idx);
    }

    // Quy đổi sang đơn vị giây
    double t_init = std::chrono::duration<double>(t1_init - t0_init).count();
    double t_io = std::chrono::duration<double>(t1_io - t0_io).count();
    std::string cracked_pw = (matched_idx >= 0) ? std::string(words[matched_idx]) : "NOT_FOUND";

    print_benchmark_result(cfg, words.size(), cracked_pw, is_match, t_init, t_io, t_comp_seq, t_comp_omp);
    return true; 
}