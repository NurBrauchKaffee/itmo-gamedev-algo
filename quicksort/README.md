# QuickSort (P21_3)

Учебная лабораторная работа: шаблонная функция быстрой сортировки
`quicksort::sort(first, last, comp)` на C++20.

## Что реализовано

- полуоткрытый диапазон `[first, last)` и пользовательский компаратор;
- выбор опорного элемента как медианы первого, среднего и последнего элементов;
- исключение хвостовой рекурсии: рекурсивно сортируется меньшая часть, большая
  обрабатывается циклом;
- Insertion Sort для диапазонов длиной не более `32` элементов;
- собственная перестановка элементов через `std::move` без `std::swap`;
- модульные тесты Google Test, включая строки, пользовательский тип,
  move-only тип с `std::string`, повторяющиеся элементы, границу порога и
  большие массивы;
- анализ возможности интеграции с `dynamic_array` с описанием ограничений;
  дополнительное задание со звёздочкой в строгом смысле не выполнено, потому
  что менять `dynamic_array/` запрещено, а его публичный интерфейс не даёт
  формального `T*`-диапазона;
- эксперимент по подбору порога на случайных, отсортированных, обратных и
  содержащих дубликаты массивах, а также график в `benchmarks/results/`.

## Требования

- Linux;
- компилятор с поддержкой C++20 (`clang++`);
- CMake >= 3.20;
- Ninja;
- Google Test.

## Сборка и тесты

Из корня репозитория `cpp/`:

```bash
cmake -S quicksort -B quicksort/build -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug

cmake --build quicksort/build

ctest --test-dir quicksort/build --output-on-failure
```

## Эксперимент

Сборка benchmark-цели уже происходит вместе с проектом. Компилятор для
`threshold_benchmark` использует `-O2 -DNDEBUG`, чтобы измерять
оптимизированный код.

```bash
./quicksort/build/threshold_benchmark \
  quicksort/benchmarks/results/measurements.csv \
  quicksort/benchmarks/results/threshold_scan.csv

python3 quicksort/benchmarks/plot_results.py
```

`plot_results.py` использует только стандартную библиотеку Python, SVG-график строится напрямую. Результаты:

- `benchmarks/results/measurements.csv` — все замеры QuickSort и Insertion Sort
  для четырёх сценариев данных;
- `benchmarks/results/summary.csv` — медианы по каждому сценарию и размеру;
- `benchmarks/results/threshold_scan.csv` — все замеры гибридной сортировки с
  разными порогами;
- `benchmarks/results/threshold_summary.csv` — медианы для скана порогов;
- `benchmarks/results/comparison.svg` — итоговый график для случайных данных.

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
│       ├── comparison.svg
│       ├── measurements.csv
│       ├── summary.csv
│       ├── threshold_scan.csv
│       └── threshold_summary.csv
└── build/                  # создаётся при сборке, игнорируется в гите
```
