# Dynamic Array (P21_2)

Учебная реализация шаблонного динамического массива `Array<T>` на C++20.

Проект сделан по заданию `P21_2_Dynamic_Array.pdf`. Память под элементы
выделяется через `malloc()` и освобождается через `free()`, а время жизни
объектов управляется вручную: элементы создаются placement new и
уничтожаются явным вызовом деструктора.

## Возможности

- конструктор по умолчанию (начальная ёмкость 8) и конструктор с ёмкостью;
- вставка в конец и по индексу;
- удаление по индексу;
- доступ по индексу для чтения и записи;
- прямой и обратный обход через `Iterator` и `ConstIterator`;
- глубокое копирование и перемещение (Rule of Five);
- увеличение ёмкости удвоением.

Дополнительные возможности из PDF (`begin/end`, range-for, перегрузка
`operator*` и `operator++` у итератора) сознательно не реализованы.

## Зависимости

- Linux;
- Clang с поддержкой C++20;
- CMake >= 3.20;
- Ninja;
- Google Test (GTest).

## Сборка

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

## Запуск тестов

```bash
ctest --test-dir build --output-on-failure
```

## Запуск тестов с санитайзерами

```bash
cmake -S . -B build-asan -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug \
  -DENABLE_SANITIZERS=ON
cmake --build build-asan
ctest --test-dir build-asan --output-on-failure
```

## Структура

```text
dynamic_array/
├── CMakeLists.txt
├── README.md
├── EXPLANATION.md
├── include/
│   └── Array.hpp
└── tests/
    └── ArrayTests.cpp
```

Подробный разбор реализации и подготовка к защите находятся в
`EXPLANATION.md`.
