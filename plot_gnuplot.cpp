// =========================================================================
//  plot_gnuplot.cpp — Запуск PolarCode + построение графика через GNUPlot
//
//  Компиляция:
//    cl /std:c++14 plot_gnuplot.cpp /Fe:PlotGNUPlot.exe   (MSVC)
//    g++ -std=c++14 plot_gnuplot.cpp -o PlotGNUPlot        (GCC/Clang)
//
//  Требования:
//    - PolarCode.exe в той же папке (или в PATH)
//    - gnuplot: https://www.gnuplot.info  (Windows: поставить галочку "Add to PATH")
//
//  Использование:
//    PlotGNUPlot.exe                     — интерактивный ввод
//    PlotGNUPlot.exe --n 8 --list 1,4,8  — параметры напрямую
// =========================================================================

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <stdexcept>
#include <algorithm>
#include <iomanip>

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  define NOMINMAX
#  include <windows.h>
#endif

// ── Кроссплатформенные макросы ───────────────────────────────────────────────
#ifdef _WIN32
// "rb" — бинарный режим: _popen не транслирует \r\n→\n,
// поэтому одиночный \r от строк прогресса виден как есть.
#define POPEN(cmd, mode) _popen((cmd), "rb")
#define PCLOSE   _pclose
#define PATH_SEP "\\"
#define EXE_EXT  ".exe"
#define NULL_DEV "NUL"
#define CLEAR_LINE "\r                                                            \r"
#else
#define POPEN(cmd, mode) popen((cmd), (mode))
#define PCLOSE   pclose
#define PATH_SEP "/"
#define EXE_EXT  ""
#define NULL_DEV "/dev/null"
#define CLEAR_LINE "\r\033[K"
#endif

// ── Поиск файлов без filesystem ──────────────────────────────────────────────
static bool file_exists(const std::string& path) {
    std::ifstream f(path);
    return f.good();
}

// ─── Структура результатов ───────────────────────────────────────────────────

struct SimResult {
    std::vector<double>              ebno;
    std::vector<std::vector<double>> bler;   // bler[l_idx][snr_idx]
    std::vector<int>                 list_sizes;
    int N = 0, K = 0, crc = 0;
};

// ─── Поиск PolarCode.exe ─────────────────────────────────────────────────────

std::string find_polar_exe(const std::string& argv0) {
    std::string dir = argv0;
    auto slash = dir.find_last_of("/\\");
    dir = (slash != std::string::npos) ? dir.substr(0, slash + 1)
        : "." PATH_SEP;

    std::vector<std::string> candidates = {
        dir + "PolarCode" EXE_EXT,
        "."  PATH_SEP "PolarCode" EXE_EXT,
        "."  PATH_SEP "out" PATH_SEP "build" PATH_SEP "x64-Release" PATH_SEP "PolarCode" EXE_EXT,
        "."  PATH_SEP "out" PATH_SEP "build" PATH_SEP "x64-Debug"   PATH_SEP "PolarCode" EXE_EXT,
        "."  PATH_SEP "build" PATH_SEP "Release" PATH_SEP "PolarCode" EXE_EXT,
        "."  PATH_SEP "build" PATH_SEP "Debug"   PATH_SEP "PolarCode" EXE_EXT,
    };
    for (auto& c : candidates)
        if (file_exists(c)) return c;
    return "";
}

// ─── Запуск PolarCode.exe и перехват вывода ──────────────────────────────────

SimResult run_simulation(const std::string& polar_exe,
    const std::vector<std::string>& extra_args)
{
    std::string cmd = "\"" + polar_exe + "\"";
    for (auto& a : extra_args) cmd += " " + a;

    std::cout << "\n[>] Запуск: " << cmd
        << "\n    Симуляция идёт, подождите...\n\n";

    FILE* pipe = POPEN(cmd.c_str(), "r");  // на Windows откроется в "rb" (см. макрос)
    if (!pipe)
        throw std::runtime_error("Не удалось запустить PolarCode.exe");

    SimResult res;
    std::string all_output;

    // Читаем побайтово и разбиваем по \r и \n сами.
    // Это необходимо: PolarCode.exe выводит строки прогресса вида
    //   "percent complete = 99.\r"
    // без завершающего \n. fgets() при следующем вызове возвращает
    // хвост до \n — "t complete = 99." — что и давало мусор в терминале.
    // При разбивке по \r мы получаем полную строку и правильно её фильтруем.
    auto process_line = [&](std::string& line) {
        // Убрать завершающие \r\n если остались
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
            line.pop_back();

        all_output += line + "\n";
        if (line.empty()) return;

        // ── Метаданные (#-строки) ─────────────────────────────────────────
        if (line[0] == '#') {
            if (line.find("N=") != std::string::npos) {
                std::istringstream iss(line.substr(1));
                std::string tok;
                while (iss >> tok) {
                    if (tok.find("N=") == 0) res.N = std::stoi(tok.substr(2));
                    if (tok.find("K=") == 0) res.K = std::stoi(tok.substr(2));
                    if (tok.find("CRC=") == 0) res.crc = std::stoi(tok.substr(4));
                }
            }
            if (line.find("List sizes:") != std::string::npos) {
                auto pos = line.find("List sizes:");
                std::istringstream iss(line.substr(pos + 11));
                int v;
                while (iss >> v) res.list_sizes.push_back(v);
                res.bler.resize(res.list_sizes.size());
            }
        }
        // ── Числовые данные ───────────────────────────────────────────────
        else if (std::isdigit((unsigned char)line[0]) || line[0] == '-') {
            std::istringstream iss(line);
            double eb;
            if (!(iss >> eb)) return;
            res.ebno.push_back(eb);
            for (size_t i = 0; i < res.list_sizes.size(); ++i) {
                double bl;
                res.bler[i].push_back((iss >> bl) ? bl : 1.0);
            }
        }
        // ── Строка прогресса ("Running iteration N; ... percent complete = NN.") ──
        // Точный аналог Python: print(f"    {line.strip()}", end='\r', flush=True)
        // \r в начале перекрывает предыдущую строку с самого начала,
        // пробелы добивают остаток если новая строка короче предыдущей.
        else if (line.find("Running") != std::string::npos ||
            line.find("iteration") != std::string::npos ||
            line.find("complete") != std::string::npos ||
            line.find("percent") != std::string::npos) {
            std::string display = "    " + line;
            if (display.size() < 100)
                display += std::string(100 - display.size(), ' ');
            std::cout << "\r" << display << std::flush;
        }
        else {
            // Любой другой вывод — просто печатаем
            std::cout << "    " << line << "\n";
        }
        };

    // Побайтовое чтение с разбивкой по \r и \n
    {
        int ch;
        std::string cur_line;
        while ((ch = fgetc(pipe)) != EOF) {
            if (ch == '\n') {
                process_line(cur_line);
                cur_line.clear();
            }
            else if (ch == '\r') {
                // \r без \n — строка прогресса; обрабатываем и сбрасываем
                process_line(cur_line);
                cur_line.clear();
            }
            else {
                cur_line += (char)ch;
            }
        }
        // Последняя строка без терминатора
        if (!cur_line.empty())
            process_line(cur_line);
    }
    PCLOSE(pipe);
    // \r + пробелы перекрывают последнюю строку прогресса, \n переходит на новую
    std::cout << "\r" << std::string(105, ' ') << "\r"
        << "\n[+] Симуляция завершена.\n";

    if (res.ebno.empty())
        throw std::runtime_error("Нет данных от PolarCode.exe.\nВывод:\n" + all_output);

    return res;
}

// ─── Таблица результатов ─────────────────────────────────────────────────────

std::string center_str(const std::string& s, int w) {
    int pad = w - (int)s.size();
    if (pad <= 0) return s;
    int l = pad / 2, r = pad - l;
    return std::string(l, ' ') + s + std::string(r, ' ');
}

void show_table(const SimResult& res) {
    if (res.ebno.empty()) { std::cout << "[!] Нет данных.\n"; return; }

    const int W = 14;
    int n_cols = (int)res.list_sizes.size() + 1;
    int total = W * n_cols + n_cols + 1;

    auto sep = [&]() {
        std::string s = "+";
        for (int i = 0; i < n_cols; ++i) s += std::string(W, '-') + "+";
        std::cout << s << "\n";
        };

    std::cout << "\n" << std::string(total, '=') << "\n"
        << center_str("РЕЗУЛЬТАТЫ СИМУЛЯЦИИ (BLER)", total) << "\n"
        << std::string(total, '=') << "\n";
    sep();
    std::cout << "|" << center_str("Eb/N0 (dB)", W);
    for (int L : res.list_sizes)
        std::cout << "|" << center_str("L=" + std::to_string(L), W);
    std::cout << "|\n";
    sep();

    for (size_t i = 0; i < res.ebno.size(); ++i) {
        std::ostringstream eb_s;
        eb_s << std::fixed << std::setprecision(3) << res.ebno[i];
        std::cout << "|" << center_str(eb_s.str(), W);
        for (size_t l = 0; l < res.list_sizes.size(); ++l) {
            std::ostringstream bl_s;
            bl_s << std::scientific << std::setprecision(4) << res.bler[l][i];
            std::cout << "|" << center_str(bl_s.str(), W);
        }
        std::cout << "|\n";
    }
    sep();
}

// ─── .dat файл для gnuplot ───────────────────────────────────────────────────

void write_dat(const SimResult& r, const std::string& fname) {
    std::ofstream f(fname);
    if (!f) throw std::runtime_error("Не удалось создать " + fname);

    f << "EbNo";
    for (int L : r.list_sizes) f << " L" << L;
    f << "\n";

    for (size_t i = 0; i < r.ebno.size(); ++i) {
        f << std::fixed << std::setprecision(4) << r.ebno[i];
        for (size_t l = 0; l < r.list_sizes.size(); ++l) {
            double bl = (r.bler[l][i] > 0) ? r.bler[l][i] : 1e-9;
            f << "  " << std::scientific << std::setprecision(6) << bl;
        }
        f << "\n";
    }
}

// ─── Скрипт gnuplot ──────────────────────────────────────────────────────────
//
//  Ключевые исправления по сравнению с предыдущей версией:
//
//  1. Подпись снизу (fix 1):
//     Раньше подпись "Канал: AWGN + BPSK..." ставилась через
//     "set label 1 ... at screen 0.5, screen 0.02",
//     что приводило к наложению на подпись оси X.
//     Теперь используется "set xlabel" с двойной строкой через "\n":
//     первая строка — "E_b/N_0 (dB)", вторая — подпись-аннотация.
//     Это точно повторяет поведение plot_polar.py (fig.text под xlabel).
//
//  2. Окно терминала gnuplot (fix 2):
//     На Windows "start ... gnuplot" открывает новое окно консоли.
//     Теперь используется "start /B gnuplot" — запуск в фоне без
//     отдельного окна консоли, только само графическое окно wxt.
//
//  3. Строчка "t complete = 99." (fix 3):
//     Фильтруется в run_simulation() — добавлены "complete" и "percent"
//     в проверку строк прогресса.

void write_gnuplot_script(const SimResult& r,
    const std::string& dat_file,
    const std::string& script_file,
    const std::string& png_file)
{
    std::ofstream f(script_file);
    if (!f) throw std::runtime_error("Не удалось создать " + script_file);

    const char* colors[] = {
        "#1565C0", "#C62828", "#2E7D32", "#E65100",
        "#6A1B9A", "#00838F", "#AD1457", "#558B2F"
    };
    const int pts[] = { 7, 9, 11, 13, 5, 15, 7, 9 };
    const int n_styles = 8;

    std::string title = "Polar Code BLER  (N=" + std::to_string(r.N)
        + ", K=" + std::to_string(r.K)
        + (r.crc ? ", CRC=" + std::to_string(r.crc) : "")
        + ")";

    // Подпись под осью X — две строки: сама ось и аннотация.
    // Так же, как в plot_polar.py: xlabel + fig.text под ним.
    // В gnuplot это делается через "\n" внутри xlabel.
    // offset 0,-1 дополнительно опускает блок вниз от оси.
    std::string xlabel_two_line =
        "E_b/N_0 (dB)\\n"
        "{/*0.75 Канал: AWGN + BPSK  |  SC/SCL-декодирование  |  tavildar/Polar}";

    auto common = [&](std::ofstream& g) {
        g << "set title '" << title << "' font 'Arial,14'\n";
        // FIX 1: двустрочная подпись оси X вместо отдельного set label
        g << "set xlabel \"" << xlabel_two_line << "\" font 'Arial,12' offset 0,-1\n";
        g << "set ylabel 'BLER' font 'Arial,12'\n";
        g << "set logscale y\n";
        g << "set yrange [1e-5:2]\n";
        g << "set format y '10^{%T}'\n";
        g << "set grid xtics ytics mxtics mytics "
            "lt 1 lc rgb '#CCCCCC' lw 0.8, "
            "lt 0 lc rgb '#E0E0E0' lw 0.4\n";
        g << "set key top right box opaque "
            "title 'Декодер / список' font 'Arial,10'\n";
        g << "set key spacing 1.3\n";
        g << "set object 1 rectangle from graph 0,0 to graph 1,1 "
            "fc rgb '#F8FAFF' fs solid 1 behind\n";
        g << "set border lw 1.2 lc rgb '#666666'\n";
        g << "set tics nomirror\n";

        g << "plot ";
        for (size_t i = 0; i < r.list_sizes.size(); ++i) {
            int col = (int)(i + 2);
            int L = r.list_sizes[i];
            const char* col_str = colors[i % n_styles];
            int pt = pts[i % n_styles];

            std::string lbl = (L == 1)
                ? "L=1 (SC)"
                : "L=" + std::to_string(L) + " (SCL)";

            if (i > 0) g << "     ";
            g << "'" << dat_file << "' using 1:" << col
                << " with linespoints"
                << " lw 2.5 ps 1.3 pt " << pt
                << " lc rgb '" << col_str << "'"
                << " title '" << lbl << "'";
            if (i + 1 < r.list_sizes.size()) g << ", \\\n";
        }
        g << "\n\n";
        };

    // ── PNG ───────────────────────────────────────────────────────────────────
    f << "# === PNG ===\n";
    f << "set terminal pngcairo enhanced font 'Arial,12' "
        "size 900,680 background '#FFFFFF'\n";
    f << "set output '" << png_file << "'\n";
    f << "set bmargin 5\n";   // нижний отступ для двустрочного xlabel
    common(f);

    // ── Интерактивное окно ────────────────────────────────────────────────────
    f << "# === Интерактивное окно ===\n";
#ifdef _WIN32
    f << "set terminal wxt enhanced font 'Arial,11' size 920,690 "
        "title 'Polar Code BLER' background '#FFFFFF' persist\n";
#else
    f << "set terminal qt  enhanced font 'Arial,11' size 920,690 "
        "title 'Polar Code BLER' persist\n";
    f << "set object 1 rectangle from graph 0,0 to graph 1,1 "
        "fc rgb '#FFFFFF' fs solid 1 behind\n";
#endif
    f << "set output\n";
    f << "set bmargin 5\n";   // тот же отступ для интерактивного окна
    common(f);
    f << "pause mouse close\n";
}

// ─── Запуск gnuplot ───────────────────────────────────────────────────────────

bool run_gnuplot(const std::string& script_file, const std::string& png_file) {
    // Проверяем наличие gnuplot
    int rc = std::system(
        ("gnuplot --version > " + std::string(NULL_DEV) + " 2>&1").c_str());
    if (rc != 0) {
        std::cerr << "\n[!] gnuplot не найден!\n"
            << "    Скачайте: https://www.gnuplot.info\n"
            << "    Windows: установите с галочкой 'Add application directory to PATH'\n\n"
            << "    После установки запустите вручную:\n"
            << "      gnuplot " << script_file << "\n";
        return false;
    }

    std::cout << "[>] Запуск gnuplot...\n";

#ifdef _WIN32
    // На Windows std::system / cmd /c start ненадёжны: gnuplot наследует
    // stdin нашего процесса и после завершения скрипта выводит "gnuplot>"
    // прямо в наш терминал, блокируя меню.
    //
    // Решение: CreateProcess с флагами:
    //   CREATE_NO_WINDOW  — не создавать новое окно консоли
    //   STARTF_USESTDHANDLES + hStdInput = INVALID_HANDLE_VALUE
    //     — gnuplot получает закрытый stdin и не может ничего читать
    //   bInheritHandles = FALSE — stdout/stderr тоже не наследуются
    //
    // Графическое окно wxt gnuplot создаёт через свой GUI-поток —
    // оно появляется нормально независимо от консольных хэндлов.
    {
        std::string cmd_line = "gnuplot \"" + script_file + "\"";

        STARTUPINFOA si;
        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = INVALID_HANDLE_VALUE;  // закрытый stdin — gnuplot не читает его
        si.hStdOutput = INVALID_HANDLE_VALUE;
        si.hStdError = INVALID_HANDLE_VALUE;

        PROCESS_INFORMATION pi;
        ZeroMemory(&pi, sizeof(pi));

        BOOL ok = CreateProcessA(
            NULL,                        // lpApplicationName
            &cmd_line[0],               // lpCommandLine (изменяемая строка)
            NULL, NULL,                 // process/thread security
            FALSE,                      // bInheritHandles — НЕ наследовать хэндлы
            CREATE_NO_WINDOW,           // флаги создания — без консольного окна
            NULL, NULL,                 // environment, currentDirectory
            &si, &pi
        );

        if (!ok) {
            std::cerr << "[-] CreateProcess не удался (код " << GetLastError() << ")\n"
                << "    Запустите вручную: gnuplot " << script_file << "\n";
            return false;
        }
        // Закрываем хэндлы — нам они не нужны, gnuplot живёт сам по себе
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
#else
    // Linux/macOS: перенаправляем stdin из /dev/null чтобы gnuplot
    // не мог читать из нашего терминала
    std::string cmd = "gnuplot \"" + script_file + "\" < /dev/null &";
    std::system(cmd.c_str());
#endif

    std::cout << "[+] График сохранён: " << png_file << "\n";
    return true;
}

// ─── Интерактивный ввод ───────────────────────────────────────────────────────

std::vector<std::string> get_params_interactive() {
    std::vector<std::string> args;
    std::string input;

    std::cout << "\n--- Параметры симуляции (Enter = значение по умолчанию) ---\n";

    auto ask = [&](const std::string& prompt, const std::string& def,
        const std::string& flag) {
            std::cout << "  " << prompt << " [" << def << "]: ";
            std::getline(std::cin, input);
            if (!input.empty() && input != def) {
                args.push_back(flag);
                args.push_back(input);
            }
        };

    ask("log2(N), N = 2^n", "11", "--n");
    ask("K — информационных битов", "N/2", "--k");
    ask("CRC size", "0", "--crc");
    ask("Eb/N0 min (dB)", "1.0", "--ebno-min");
    ask("Eb/N0 max (dB)", "2.0", "--ebno-max");
    ask("Eb/N0 step (dB)", "0.25", "--ebno-step");
    ask("Размеры списка L (1,2,4,8)", "1,2,4,8", "--list");
    return args;
}

// ─── main ────────────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {
    std::cout << "==========================================\n"
        << "   Polar Code — симуляция + GNUPlot\n"
        << "==========================================\n";

    std::string polar_exe = find_polar_exe(argv[0]);
    if (polar_exe.empty()) {
        std::cerr << "[-] PolarCode.exe не найден!\n"
            << "    Поместите PlotGNUPlot.exe рядом с PolarCode.exe\n";
        return 1;
    }
    std::cout << "[*] Найден: " << polar_exe << "\n";

    while (true) {
        std::cout << "\n========== МЕНЮ ==========\n"
            << "  1. Запустить симуляцию\n"
            << "  2. Справка (--help)\n"
            << "  0. Выход\n"
            << "> ";

        std::string choice;
        std::getline(std::cin, choice);

        if (choice == "1") {
            std::vector<std::string> sim_args;
            if (argc > 1) {
                for (int i = 1; i < argc; ++i) sim_args.push_back(argv[i]);
            }
            else {
                sim_args = get_params_interactive();
            }

            try {
                SimResult result = run_simulation(polar_exe, sim_args);

                std::cout << "\n[i] Получено точек: " << result.ebno.size()
                    << "  |  Кривых L: " << result.list_sizes.size() << "\n";

                show_table(result);

                std::string dat_file = "polar_bler.dat";
                std::string script_file = "polar_plot.gp";
                std::string png_file = "polar_bler.png";

                write_dat(result, dat_file);
                std::cout << "[+] Данные: " << dat_file << "\n";

                write_gnuplot_script(result, dat_file, script_file, png_file);
                std::cout << "[+] Скрипт: " << script_file << "\n";

                run_gnuplot(script_file, png_file);
            }
            catch (const std::exception& ex) {
                std::cerr << "[-] Ошибка: " << ex.what() << "\n";
            }

        }
        else if (choice == "2") {
            std::system(("\"" + polar_exe + "\" --help").c_str());

        }
        else if (choice == "0") {
            std::cout << "Выход.\n";
            break;

        }
        else {
            std::cout << "[!] Неверный ввод.\n";
        }
    }

    return 0;
}