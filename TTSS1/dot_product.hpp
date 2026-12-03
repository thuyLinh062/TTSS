#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct Config {
    std::string mode = "omp";      
    int threads = 4;               
    std::string input_file = "";   
    std::string gen_file = "";     
    uint64_t gen_size = 0;         
    uint64_t seed = 42;            
    bool csv_output = false;       
};

struct Metrics {
    double speedup = 1.0;
    double efficiency = 100.0;
};

//Xử lý tham số & giao diện
void print_usage(const char* prog);
Config parse_args(int argc, char* argv[]);
void run_interactive_menu();

//Tính toán & xử lý dữ liệu
Metrics calc_metrics(double t_seq, double t_omp, int threads);
bool generate_binary_data(const std::string& filepath, uint64_t N, uint64_t seed = 42);
double dot_sequential(const std::vector<double>& A, const std::vector<double>& B);
double dot_openmp(const std::vector<double>& A, const std::vector<double>& B);
bool run_benchmark(Config cfg);