import subprocess
import sys
import os
import re
import signal
from pathlib import Path
import numpy as np
import matplotlib
import matplotlib.pyplot as plt
from matplotlib.ticker import LogLocator, LogFormatter

# Настройка GUI-бэкенда
try:
    import PyQt5
    matplotlib.use('Qt5Agg')
except ImportError:
    try:
        import tkinter
        matplotlib.use('TkAgg')
    except ImportError:
        print("Установите PyQt5:  python -m pip install PyQt5")
        sys.exit(1)


# ─── Поиск PolarCode.exe ─────────────────────────────────────────────────────

def find_polar_exe():
    base = Path(__file__).resolve().parent
    candidates = [
        base / "PolarCode.exe",
        base / "out/build/x64-Release/PolarCode.exe",
        base / "build/Release/PolarCode.exe",
        base / "out/build/x64-Debug/PolarCode.exe",
        base / "build/Debug/PolarCode.exe",
    ]
    for path in candidates:
        if path.is_file():
            print(f"[*] Найден: {path}")
            return str(path)
    print("[!] PolarCode.exe не найден автоматически.")
    manual = input("    Введите полный путь к PolarCode.exe: ").strip()
    if Path(manual).is_file():
        return manual
    print("[-] Файл не существует.", file=sys.stderr)
    sys.exit(1)


# ─── Параметры ───────────────────────────────────────────────────────────────

def get_user_params():
    print("\n--- Параметры симуляции (Enter = значение по умолчанию) ---")
    params = []

    def ask(prompt, flag, default):
        val = input(f"  {prompt} [{default}]: ").strip()
        if val:
            params.extend([flag, val])

    ask("log2(N),  N = 2^n",          "--n",         "11")
    ask("K — информационных битов",   "--k",         "N/2")
    ask("CRC size",                   "--crc",        "0")
    ask("Eb/N0 min (dB)",             "--ebno-min",  "1.0")
    ask("Eb/N0 max (dB)",             "--ebno-max",  "2.0")
    ask("Eb/N0 step (dB)",            "--ebno-step", "0.25")
    ask("Размеры списка L (1,2,4,8)", "--list",      "1,2,4,8")
    return params


# ─── Запуск симуляции ────────────────────────────────────────────────────────

def run_simulation(exe_path, args):
    cmd = [exe_path] + args
    print(f"\n[>] Запуск: {' '.join(cmd)}")
    print("    Симуляция идёт, подождите...\n")

    process = subprocess.Popen(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1,
        universal_newlines=True
    )

    signal.signal(signal.SIGINT, lambda s, f: (process.terminate(), sys.exit(0)))

    all_output = []
    for line in process.stdout:
        all_output.append(line)
        # Строки прогресса — перезаписываем одну строку
        if "Running" in line or "iteration" in line.lower():
            print(f"    {line.strip()}", end='\r', flush=True)
        elif line.startswith('#') or (line.strip() and line.strip()[0].isdigit()):
            pass  # метаданные и данные — не выводим в консоль
        else:
            stripped = line.strip()
            if stripped:
                print(f"    {stripped}", end='\r', flush=True)

    process.wait()
    print()  # новая строка после прогресса

    if process.returncode != 0:
        print(f"\n[-] Ошибка: код возврата {process.returncode}", file=sys.stderr)
        sys.exit(1)

    return "".join(all_output)


# ─── Парсинг ─────────────────────────────────────────────────────────────────

def parse_output(output):
    n_val, k_val = 2048, 1024
    list_sizes = []
    ebno, bler_rows = [], []

    for line in output.splitlines():
        line = line.strip()
        if line.startswith('# N='):
            m_n = re.search(r'N=(\d+)', line)
            m_k = re.search(r'K=(\d+)', line)
            if m_n: n_val = int(m_n.group(1))
            if m_k: k_val = int(m_k.group(1))
        elif 'List sizes:' in line:
            list_sizes = [int(x) for x in re.findall(r'\d+', line.split('List sizes:')[1])]
        elif line and (line[0].isdigit() or line[0] == '-'):
            parts = line.split()
            if len(parts) >= 2:
                ebno.append(float(parts[0]))
                bler_rows.append([float(x) for x in parts[1:]])

    ebno = np.array(ebno)
    bler = np.array(bler_rows).T  # shape: (n_curves, n_points)

    # Если list_sizes не распарсились — генерируем
    if not list_sizes or len(list_sizes) != bler.shape[0]:
        list_sizes = list(range(1, bler.shape[0] + 1))

    return n_val, k_val, ebno, bler, list_sizes


# ─── Таблица результатов ─────────────────────────────────────────────────────

def print_results_table(ebno, bler, list_sizes):
    headers = ["Eb/N0 (dB)"] + [f"L={L}" for L in list_sizes]
    rows = []
    for i, e in enumerate(ebno):
        row = [f"{e:.3f}"] + [f"{bler[j][i]:.4e}" for j in range(len(list_sizes))]
        rows.append(row)

    col_widths = []
    for col_idx in range(len(headers)):
        max_len = len(headers[col_idx])
        for row in rows:
            max_len = max(max_len, len(row[col_idx]))
        col_widths.append(max_len + 2)

    def sep():
        print("+" + "+".join("-" * w for w in col_widths) + "+")

    total_w = sum(col_widths) + len(col_widths) + 1
    print("\n" + "=" * total_w)
    print("РЕЗУЛЬТАТЫ СИМУЛЯЦИИ (BLER)".center(total_w))
    print("=" * total_w)
    sep()
    print("|" + "|".join(h.center(w) for h, w in zip(headers, col_widths)) + "|")
    sep()
    for row in rows:
        print("|" + "|".join(v.center(w) for v, w in zip(row, col_widths)) + "|")
    sep()


# ─── График ──────────────────────────────────────────────────────────────────

COLORS = ['#1565C0', '#C62828', '#2E7D32', '#E65100',
          '#6A1B9A', '#00838F', '#AD1457', '#558B2F']
MARKERS = ['o', 's', '^', 'D', 'v', 'p', '*', 'h']


def plot_results(n, k, ebno, bler, list_sizes):
    fig, ax = plt.subplots(figsize=(9, 6.5))
    fig.patch.set_facecolor('#FFFFFF')
    ax.set_facecolor('#F8FAFF')

    for i, L in enumerate(list_sizes):
        color  = COLORS[i % len(COLORS)]
        marker = MARKERS[i % len(MARKERS)]
        label  = f'L={L} (SC)' if L == 1 else f'L={L} (SCL)'
        ax.semilogy(
            ebno, bler[i],
            marker=marker, linestyle='-', linewidth=2,
            markersize=7, markerfacecolor=color,
            markeredgecolor='white', markeredgewidth=1.2,
            color=color, label=label
        )

    ax.grid(True, which='major', linestyle='-',  linewidth=0.8, color='#CCCCCC', alpha=0.9)
    ax.grid(True, which='minor', linestyle='--', linewidth=0.4, color='#DDDDDD', alpha=0.6)
    ax.set_axisbelow(True)

    ax.set_xlabel('$E_b/N_0$ (дБ)', fontsize=13, labelpad=8)
    ax.set_ylabel('BLER (Block Error Rate)', fontsize=13, labelpad=8)
    ax.set_ylim(1e-5, 1.5)
    ax.tick_params(axis='both', labelsize=11)

    title_str = f'Polar Code BLER  —  N={n}, K={k}'
    ax.set_title(title_str, fontsize=14, fontweight='bold',
                 color='#1A3A6B', pad=12)

    legend = ax.legend(
        title='Декодер / размер списка',
        title_fontsize=10,
        fontsize=10,
        loc='upper right',
        framealpha=0.92,
        edgecolor='#BBBBBB',
        fancybox=True
    )
    legend.get_frame().set_linewidth(1.0)

    fig.text(
        0.5, 0.01,
        'Канал: AWGN + BPSK  |  SC/SCL-декодирование  |  tavildar/Polar',
        ha='center', fontsize=9, color='#888888', style='italic'
    )

    plt.tight_layout(rect=[0, 0.03, 1, 1])
    plt.show(block=True)


# ─── Меню ────────────────────────────────────────────────────────────────────

def show_help(exe_path):
    try:
        result = subprocess.run([exe_path, '--help'], capture_output=True, text=True, timeout=10)
        print("\n" + "=" * 60)
        print(result.stdout)
        if result.stderr:
            print("Ошибки:", result.stderr)
        print("=" * 60 + "\n")
    except Exception as e:
        print(f"Не удалось запустить справку: {e}")


def show_menu():
    print("\n" + "=" * 42)
    print("         POLAR CODE SIMULATION")
    print("=" * 42)
    print("  1. Запустить симуляцию")
    print("  2. Показать справку (--help)")
    print("  0. Выход")
    print("=" * 42)
    return input("  Ваш выбор: ").strip()


# ─── Точка входа ─────────────────────────────────────────────────────────────

if __name__ == "__main__":
    exe = find_polar_exe()

    # Главный цикл — возвращаемся в меню после каждой симуляции
    while True:
        choice = show_menu()

        if choice == '1':
            user_args = get_user_params()
            try:
                raw_output = run_simulation(exe, user_args)
                n, k, ebno, bler, list_sizes = parse_output(raw_output)
                print_results_table(ebno, bler, list_sizes)
                plot_results(n, k, ebno, bler, list_sizes)
                # После закрытия окна графика — возврат в меню
            except Exception as e:
                print(f"\n[-] Ошибка: {e}", file=sys.stderr)

        elif choice == '2':
            show_help(exe)
            input("  Нажмите Enter для возврата в меню...")

        elif choice == '0':
            print("Выход.")
            sys.exit(0)

        else:
            print("[!] Неверный ввод.")