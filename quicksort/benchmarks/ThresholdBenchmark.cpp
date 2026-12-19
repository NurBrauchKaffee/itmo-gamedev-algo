#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "QuickSort.hpp"

namespace {

using Clock = std::chrono::steady_clock;

volatile std::int64_t checksum = 0;

enum class DataKind { kRandom, kSorted, kReverse, kDuplicates };

struct Scenario {
  const char* name;
  DataKind kind;
  std::uint32_t seed;
};

constexpr std::array<Scenario, 4> kScenarios{{
    {"random", DataKind::kRandom, 20261219u},
    {"sorted", DataKind::kSorted, 20261220u},
    {"reverse", DataKind::kReverse, 20261221u},
    {"duplicates", DataKind::kDuplicates, 20261222u},
}};

constexpr std::array<int, 14> kSizes{
    4, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192, 256, 384, 512};

constexpr std::array<int, 10> kThresholds{
    8, 12, 16, 20, 24, 28, 32, 40, 48, 64};

constexpr int kDatasets = 5;
constexpr int kMainRepeats = 11;
constexpr int kThresholdRepeats = 9;
constexpr int kMeasureBatch = 32;

template <typename T, typename Compare>
void PureQuickSort(T* first, T* last, Compare comp) {
  if (first == last) {
    return;
  }

  while (last - first > 1) {
    T* pivot = quicksort::detail::Partition(first, last, comp);
    const std::ptrdiff_t left_size = pivot - first;
    const std::ptrdiff_t right_size = last - (pivot + 1);

    if (left_size < right_size) {
      PureQuickSort(first, pivot, comp);
      first = pivot + 1;
    } else {
      PureQuickSort(pivot + 1, last, comp);
      last = pivot;
    }
  }
}

template <typename T, typename Compare>
void HybridSort(T* first, T* last, Compare comp, int threshold) {
  if (first == last) {
    return;
  }

  const std::ptrdiff_t limit = threshold;
  while (last - first > limit) {
    T* pivot = quicksort::detail::Partition(first, last, comp);
    const std::ptrdiff_t left_size = pivot - first;
    const std::ptrdiff_t right_size = last - (pivot + 1);

    if (left_size < right_size) {
      HybridSort(first, pivot, comp, threshold);
      first = pivot + 1;
    } else {
      HybridSort(pivot + 1, last, comp, threshold);
      last = pivot;
    }
  }

  quicksort::detail::InsertionSort(first, last, comp);
}

std::vector<int> MakeData(DataKind kind, int size, std::mt19937& generator) {
  std::vector<int> values(static_cast<std::size_t>(size));

  if (kind == DataKind::kDuplicates) {
    std::uniform_int_distribution<int> distribution(-4, 4);
    for (int& value : values) {
      value = distribution(generator);
    }
    return values;
  }

  std::uniform_int_distribution<int> distribution(-1000000, 1000000);
  for (int& value : values) {
    value = distribution(generator);
  }

  if (kind == DataKind::kSorted) {
    std::sort(values.begin(), values.end());
  } else if (kind == DataKind::kReverse) {
    std::sort(values.begin(), values.end(), std::greater<int>{});
  }
  return values;
}

std::vector<std::vector<int>> MakeBases(DataKind kind, int size,
                                        std::mt19937& generator) {
  std::vector<std::vector<int>> bases;
  bases.reserve(kDatasets);
  for (int dataset = 0; dataset < kDatasets; ++dataset) {
    bases.push_back(MakeData(kind, size, generator));
  }
  return bases;
}

template <typename SortFunction>
std::int64_t MeasureNanoseconds(const std::vector<int>& base,
                                SortFunction sort_function,
                                int batch = 1) {
  std::vector<std::vector<int>> copies;
  copies.reserve(static_cast<std::size_t>(batch));
  for (int i = 0; i < batch; ++i) {
    copies.push_back(base);
  }

  const auto start = Clock::now();
  for (std::vector<int>& data : copies) {
    sort_function(data.data(), data.data() + data.size(), std::less<int>{});
  }
  const auto finish = Clock::now();

  std::int64_t sum = 0;
  for (const std::vector<int>& data : copies) {
    if (!std::is_sorted(data.begin(), data.end())) {
      std::cerr << "Benchmark sorting result is not sorted\n";
      std::exit(1);
    }
    for (int value : data) {
      sum += value;
    }
  }
  checksum += sum;

  const std::int64_t elapsed =
      std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start)
          .count();
  return elapsed / batch;
}

void WriteMeasurement(std::ofstream& output, const char* scenario,
                      const char* algorithm, int size, int dataset, int repeat,
                      std::int64_t time_ns) {
  output << scenario << ',' << algorithm << ',' << size << ',' << dataset << ','
         << repeat << ',' << time_ns << '\n';
}

}  // namespace

int main(int argc, char** argv) {
  const std::string measurements_path =
      argc > 1 ? argv[1] : "benchmarks/results/measurements.csv";
  const std::string threshold_path =
      argc > 2 ? argv[2] : "benchmarks/results/threshold_scan.csv";

  std::ofstream measurements(measurements_path);
  if (!measurements) {
    std::cerr << "Cannot open " << measurements_path << '\n';
    return 1;
  }
  measurements << "scenario,algorithm,size,dataset,repeat,time_ns\n";

  std::ofstream threshold_scan(threshold_path);
  if (!threshold_scan) {
    std::cerr << "Cannot open " << threshold_path << '\n';
    return 1;
  }
  threshold_scan << "scenario,threshold,size,dataset,repeat,time_ns\n";

  for (const Scenario& scenario : kScenarios) {
    std::mt19937 generator(scenario.seed);

    for (int size : kSizes) {
      const std::vector<std::vector<int>> bases =
          MakeBases(scenario.kind, size, generator);

      for (int i = 0; i < 20; ++i) {
        MeasureNanoseconds(bases[0], PureQuickSort<int, std::less<int>>);
        MeasureNanoseconds(
            bases[0],
            quicksort::detail::InsertionSort<int, std::less<int>>);
      }

      for (int repeat = 1; repeat <= kMainRepeats; ++repeat) {
        for (int dataset = 0; dataset < kDatasets; ++dataset) {
          const std::vector<int>& base = bases[dataset];
          const bool quick_sort_first = (repeat + dataset) % 2 == 0;

          if (quick_sort_first) {
            const std::int64_t quick_time = MeasureNanoseconds(
                base, PureQuickSort<int, std::less<int>>, kMeasureBatch);
            WriteMeasurement(measurements, scenario.name, "quicksort", size,
                             dataset, repeat, quick_time);

            const std::int64_t insertion_time = MeasureNanoseconds(
                base,
                quicksort::detail::InsertionSort<int, std::less<int>>,
                kMeasureBatch);
            WriteMeasurement(measurements, scenario.name, "insertion", size,
                             dataset, repeat, insertion_time);
          } else {
            const std::int64_t insertion_time = MeasureNanoseconds(
                base,
                quicksort::detail::InsertionSort<int, std::less<int>>,
                kMeasureBatch);
            WriteMeasurement(measurements, scenario.name, "insertion", size,
                             dataset, repeat, insertion_time);

            const std::int64_t quick_time = MeasureNanoseconds(
                base, PureQuickSort<int, std::less<int>>, kMeasureBatch);
            WriteMeasurement(measurements, scenario.name, "quicksort", size,
                             dataset, repeat, quick_time);
          }
        }
      }
    }
  }

  for (const Scenario& scenario : kScenarios) {
    std::mt19937 generator(scenario.seed);

    for (int size : kSizes) {
      const std::vector<std::vector<int>> bases =
          MakeBases(scenario.kind, size, generator);
      if (size < 16) {
        continue;
      }

      for (int i = 0; i < 5; ++i) {
        for (int threshold : kThresholds) {
          MeasureNanoseconds(
              bases[0],
              [threshold](int* first, int* last, std::less<int> comp) {
                HybridSort(first, last, comp, threshold);
              });
        }
      }

      for (int repeat = 1; repeat <= kThresholdRepeats; ++repeat) {
        for (int dataset = 0; dataset < kDatasets; ++dataset) {
          const std::vector<int>& base = bases[dataset];

          for (std::size_t offset = 0; offset < kThresholds.size(); ++offset) {
            const std::size_t index =
                (offset + static_cast<std::size_t>(repeat + dataset)) %
                kThresholds.size();
            const int threshold = kThresholds[index];
            const std::int64_t elapsed = MeasureNanoseconds(
                base,
                [threshold](int* first, int* last, std::less<int> comp) {
                  HybridSort(first, last, comp, threshold);
                },
                kMeasureBatch);
            threshold_scan << scenario.name << ',' << threshold << ',' << size
                           << ',' << dataset << ',' << repeat << ',' << elapsed
                           << '\n';
          }
        }
      }
    }
  }

  std::cout << "Wrote " << measurements_path << " and " << threshold_path
            << '\n';
  std::cout << "Checksum: " << checksum << '\n';
  return 0;
}
