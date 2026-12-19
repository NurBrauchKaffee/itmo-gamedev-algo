# QuickSort (P21_3)

Учебная лабораторная работа: шаблонная функция быстрой сортировки
`quicksort::sort(first, last, comp)` на C++20.

## Что реализовано

- полуоткрытый диапазон `[first, last)` и пользовательский компаратор;
- выбор опорного элемента как медианы первого, среднего и последнего элементов;
- исключение хвостовой рекурсии: рекурсивно сортируется меньшая часть, большая
  обрабатывается циклом;
- Insertion Sort для диапазонов длиной не более `14` элементов;
- собственная перестановка элементов через `std::move` без `std::swap`;
- модульные тесты Google Test, включая строки, пользовательский тип,
  move-only тип с `std::string`, повторяющиеся элементы, границу порога,
  убывающий компаратор, большой массив и серию сравнений с `std::sort`;
- анализ возможности интеграции с `dynamic_array` с описанием ограничений;
  дополнительное задание со звёздочкой в строгом смысле не выполнено, потому
  что менять `dynamic_array/` запрещено, а его публичный интерфейс не даёт
  формального `T*`-диапазона;
- воспроизводимый benchmark QuickSort и Insertion Sort для `int` и
  `std::string` на массивах до `100` элементов и два SVG-графика.

## Требования

- Linux;
- компилятор с поддержкой C++20 (`clang++`);
- CMake >= 3.20;
- Ninja;
- Google Test;
- Python 3 (только стандартная библиотека) для построения графиков.

## Сборка и тесты

Из корня репозитория `cpp/`:

```bash
cmake -S quicksort -B quicksort/build -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Release

cmake --build quicksort/build

ctest --test-dir quicksort/build --output-on-failure
```

## Benchmark и графики

Цель `threshold_benchmark` собирается с `-O3 -DNDEBUG -Wall -Wextra
-Wpedantic`, даже если общая сборка проекта имеет другой тип. Измеряется только
время сортировки: подготовка копий, проверка `std::is_sorted` и контрольная
сумма находятся вне таймера. Для каждого размера и типа используется
адаптивный батч (целевая длительность около `200` мкс), чтобы короткие
операции не измерялись на границе разрешения таймера.

```bash
./quicksort/build/threshold_benchmark \
  quicksort/benchmarks/results/measurements.csv \
  quicksort/benchmarks/results/threshold_scan.csv

python3 quicksort/benchmarks/plot_results.py
```

Результаты в `benchmarks/results/`:

- `measurements.csv` — все исходные замеры QuickSort и Insertion Sort для
  `int` и `std::string`, четырёх сценариев, пяти наборов и 11 повторов;
- `threshold_scan.csv` — все исходные замеры гибридной сортировки для разных
  порогов, четырёх сценариев, пяти наборов и 9 повторов;
- `summary.csv` — медианы QuickSort и Insertion Sort по каждому типу, сценарию
  и размеру;
- `threshold_summary.csv` — медианы сканирования порогов;
- `threshold_totals.csv` — суммы медиан по размерам `16..100` для каждого
  порога, типа и сценария;
- `comparison_int.svg` — график для случайных `int`;
- `comparison_string.svg` — график для случайных `std::string`;
- `environment.txt` — компилятор, флаги, процессор и единицы измерения.

Графики строятся по фактическим медианам из CSV: без сглаживания, с
вертикальной линией выбранного порога и закрашенной зоной пересечения (если она
есть в измеренном диапазоне). Для строк на графике честно отражена шумная зона
пересечения `12–20`, а не одна искусственно выбранная точка.

## Структура

```text
quicksort/
├── CMakeLists.txt
├── README.md
├── include/
│   └── QuickSort.hpp
├── tests/
│   └── QuickSortTests.cpp
├── benchmarks/
│   ├── ThresholdBenchmark.cpp
│   ├── plot_results.py
│   └── results/
│       ├── comparison_int.svg
│       ├── comparison_string.svg
│       ├── environment.txt
│       ├── measurements.csv
│       ├── summary.csv
│       ├── threshold_scan.csv
│       ├── threshold_summary.csv
│       └── threshold_totals.csv
└── build/                  # создаётся при сборке
```
