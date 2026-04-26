# PolarC Test Repository

Тестовый репозиторий для экспериментов с реализацией полярных кодов на C++. Код создан
на основе оригинального репозитория **[tavildar/Polar](https://github.com/tavildar/Polar)**
(автор: **Saurabh Tavildar**) и расширен дополнительными инструментами для анализа и
визуализации.

## Обзор

Репозиторий содержит:

- **Кодирование и декодирование полярных кодов** на C++  
  `PolarCode.cpp` / `PolarCode.h` – основная библиотека.
- **Главный исполняемый файл** `PolarCode` (`main.cpp`) – программа для запуска симуляций
  с различными параметрами.
- **Графическая утилита** `PlotGNUPlot` (`plot_gnuplot.cpp`) – построение графиков
  на основе результатов симуляции (требует установленного Gnuplot).
- **Python‑скрипт** `plot_polar.py` – альтернативный инструмент для запуска симуляций
  и визуализации.

## Зависимость от оригинального репозитория

Исходный код полярных кодов (ядро `PolarCode.cpp`/`PolarCode.h`) основан на работе
**[tavildar/Polar](https://github.com/tavildar/Polar)** (автор: **Saurabh Tavildar**).  
Оригинальный репозиторий включает реализации на C и MATLAB, а также поддерживает
различные методы декодирования (SC, SCL, LLR‑based SCL) и алгоритмы построения кодов.

Данный репозиторий (`PolarC-Test-Repository`) является форком/ответвлением,
ориентированным на тестирование и дополнение оригинального кода.

## Структура проекта

- `CMakeLists.txt` – система сборки CMake.
- `PolarCode.h` – заголовочный файл класса `PolarCode`.
- `PolarCode.cpp` – реализация методов `PolarCode`.
- `main.cpp` – точка входа для исполняемого файла `PolarCode`.
- `plot_gnuplot.cpp` – исходный код утилиты `PlotGNUPlot`.
- `plot_polar.py` – Python‑скрипт для автоматизации симуляций и построения графиков.

## Сборка

### Требования

- Компилятор C++ с поддержкой C++11 (например, g++ или clang).
- [CMake](https://cmake.org/) версии ≥ 3.5.
- **Gnuplot** – для работы графической утилиты `PlotGNUPlot`.  
  Скачать можно с официального сайта: [http://www.gnuplot.info/download.html](http://www.gnuplot.info/download.html)  
  Убедитесь, что исполняемый файл `gnuplot` добавлен в системную переменную `PATH`.
- Для Python‑скриптов: [Python 3](https://www.python.org/downloads/), пакеты `numpy`, `matplotlib`, `PyQt5`.
  Убедитесь, что Python добавлен в системную переменную `PATH`.

  Установить зависимости можно командой:
  ```bash
  pip install numpy matplotlib PyQt5

### Инструкция

```bash
# Клонирование репозитория
git clone https://github.com/veames/PolarC-Test-Repository.git
cd PolarC-Test-Repository

# Создание директории для сборки
mkdir build && cd build

# Конфигурирование и сборка
cmake ..
make
