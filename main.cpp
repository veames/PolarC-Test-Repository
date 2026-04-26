#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <cstring>
#include <cstdlib>
#include "PolarCode.h"

void print_usage() {
    std::cout << "Usage: PolarCode.exe [options]\n"
        << "Options:\n"
        << "  --n <value>            log2(N), default 11 (N=2048)\n"
        << "  --k <value>            info length (if not set, K = N/2)\n"
        << "  --crc <value>          CRC size, default 0\n"
        << "  --design-eps <value>   design epsilon, default 0.32\n"
        << "  --ebno-min <value>     min Eb/N0 (dB), default 1.0\n"
        << "  --ebno-max <value>     max Eb/N0 (dB), default 2.0\n"
        << "  --ebno-step <value>    step (dB), default 0.25\n"
        << "  --list <L1,L2,...>     list sizes, e.g. 1,2,4,8\n"
        << "  --help                 show this help\n";
}

int main(int argc, char* argv[])
{
    // Значения по умолчанию
    uint8_t n = 11;
    uint16_t info_length = 0; // 0 = авто (N/2)
    uint16_t crc_size = 0;
    double design_epsilon = 0.32;

    double ebno_log_min = 1.00;
    double ebno_log_max = 2.01;
    double ebno_log_increment = 0.25;

    std::vector<uint8_t> list_size_vec;

    // Парсинг аргументов
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--n" && i + 1 < argc) {
            n = (uint8_t)std::atoi(argv[++i]);
        }
        else if (arg == "--k" && i + 1 < argc) {
            info_length = (uint16_t)std::atoi(argv[++i]);
        }
        else if (arg == "--crc" && i + 1 < argc) {
            crc_size = (uint16_t)std::atoi(argv[++i]);
        }
        else if (arg == "--design-eps" && i + 1 < argc) {
            design_epsilon = std::atof(argv[++i]);
        }
        else if (arg == "--ebno-min" && i + 1 < argc) {
            ebno_log_min = std::atof(argv[++i]);
        }
        else if (arg == "--ebno-max" && i + 1 < argc) {
            ebno_log_max = std::atof(argv[++i]);
        }
        else if (arg == "--ebno-step" && i + 1 < argc) {
            ebno_log_increment = std::atof(argv[++i]);
        }
        else if (arg == "--list" && i + 1 < argc) {
            std::string list_str = argv[++i];
            size_t pos = 0;
            while ((pos = list_str.find(',')) != std::string::npos) {
                list_size_vec.push_back((uint8_t)std::atoi(list_str.substr(0, pos).c_str()));
                list_str.erase(0, pos + 1);
            }
            if (!list_str.empty())
                list_size_vec.push_back((uint8_t)std::atoi(list_str.c_str()));
        }
        else if (arg == "--help") {
            print_usage();
            return 0;
        }
        else {
            std::cerr << "Unknown option: " << arg << "\n";
            print_usage();
            return 1;
        }
    }

    // Список размеров по умолчанию
    if (list_size_vec.empty()) {
        list_size_vec = { 1, 2, 4, 8, 32 };
    }

    // Автоопределение K
    if (info_length == 0)
        info_length = (uint16_t)(1 << (n - 1));

    // Вывод информации о параметрах (важно для Python‑скрипта!)
    std::cout << "# N=" << (1 << n) << " K=" << info_length << " CRC=" << crc_size << "\n";
    std::cout << "# EbNo range: " << ebno_log_min << ":" << ebno_log_increment << ":" << ebno_log_max << "\n";
    std::cout << "# List sizes: ";
    for (auto L : list_size_vec) std::cout << (int)L << " ";
    std::cout << "\n";

    PolarCode polar_code(n, info_length, design_epsilon, crc_size);

    std::vector<double> ebno_vec;
    for (double e = ebno_log_min; e <= ebno_log_max; e += ebno_log_increment)
        ebno_vec.push_back(e);

    std::vector<std::vector<double>> bler = polar_code.get_bler_quick(ebno_vec, list_size_vec);

    // Таблица результатов
    for (size_t i = 0; i < ebno_vec.size(); ++i) {
        std::cout << std::fixed << std::setprecision(3) << ebno_vec[i] << "\t\t";
        for (size_t j = 0; j < list_size_vec.size(); ++j) {
            std::cout << std::fixed << std::setprecision(6) << bler[j][i] << "\t";
        }
        std::cout << "\n";
    }

    return 0;
}