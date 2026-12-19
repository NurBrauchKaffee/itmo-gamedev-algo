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
#include <type_traits>
#include <utility>
#include <vector>

#include "QuickSort.hpp"

namespace {

using Clock = std::chrono::steady_clock;

volatile std::uint64_t checksum = 0;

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

constexpr std::array<int, 26> kSizes{
    4,  6,  8,  10, 12, 14, 16, 18, 20, 22, 24, 28, 32,
    36, 40, 44, 48, 52, 56, 60, 64, 72, 80, 88, 96, 100};

constexpr std::array<int, 14> kThresholds{
    8, 10, 12, 14, 16, 18, 20, 22, 24, 28, 32, 40, 48, 64};

constexpr int kDatasets = 5;
constexpr int kMainRepeats = 11;
constexpr int kThresholdRepeats = 9;
constexpr std::int64_t kTargetMeasurementNanoseconds = 200'000;
constexpr int kMaxBatch = 65'536;

template <typename T>
struct TypeInfo;

template <>
struct TypeInfo<int> {
  static constexpr const char* name = "int";
  static constexpr std::uint32_t seed_salt = 0x00000000u;
};

template <>
struct TypeInfo<std::string> {
  static constexpr const char* name = "string";
  static constexpr std::uint32_t seed_salt = 0x5f3759dfu;
};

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

template <typename T, typename Compare>
__attribute__((noinline)) void BenchmarkQuickSort(T* first, T* last,
                                                  Compare comp) {
  PureQuickSort(first, last, comp);
}

template <typename T, typename Compare>
__attribute__((noinline)) void BenchmarkInsertionSort(T* first, T* last,
                                                      Compare comp) {
  quicksort::detail::InsertionSort(first, last, comp);
}

template <typename T, typename Compare>
__attribute__((noinline)) void BenchmarkHybridSort(T* first, T* last,
                                                   Compare comp,
                                                   int threshold) {
  HybridSort(first, last, comp, threshold);
}

std::uint32_t MakeSeed(std::uint32_t base, std::uint32_t salt, int size,
                       int dataset) {
  std::uint32_t value = base ^ salt;
  value ^= static_cast<std::uint32_t>(size) * 0x9e3779b9u;
  value ^= static_cast<std::uint32_t>(dataset) * 0x85ebca6bu;
  value ^= value >> 16;
  value *= 0x7feb352du;
  value ^= value >> 15;
  return value;
}

template <typename T>
std::vector<T> MakeData(DataKind kind, int size, std::uint32_t seed);

template <>
std::vector<int> MakeData<int>(DataKind kind, int size, std::uint32_t seed) {
  std::mt19937 generator(seed);
  std::uniform_int_distribution<int> distribution =
      kind == DataKind::kDuplicates
          ? std::uniform_int_distribution<int>(-4, 4)
          : std::uniform_int_distribution<int>(-1'000'000, 1'000'000);

  std::vector<int> values(static_cast<std::size_t>(size));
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

std::string MakeRandomString(std::mt19937& generator) {
  static constexpr char kAlphabet[] =
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
  std::uniform_int_distribution<int> length_distribution(8, 24);
  std::uniform_int_distribution<int> character_distribution(
      0, static_cast<int>(sizeof(kAlphabet)) - 2);

  const int length = length_distribution(generator);
  std::string value;
  value.reserve(static_cast<std::size_t>(length));
  for (int i = 0; i < length; ++i) {
    value.push_back(kAlphabet[character_distribution(generator)]);
  }
  return value;
}

template <>
std::vector<std::string> MakeData<std::string>(DataKind kind, int size,
                                               std::uint32_t seed) {
  std::mt19937 generator(seed);
  std::vector<std::string> values(static_cast<std::size_t>(size));

  if (kind == DataKind::kDuplicates) {
    std::array<std::string, 16> dictionary;
    for (std::string& word : dictionary) {
      word = MakeRandomString(generator);
    }
    std::uniform_int_distribution<int> choice(
        0, static_cast<int>(dictionary.size()) - 1);
    for (std::string& value : values) {
      value = dictionary[choice(generator)];
    }
    return values;
  }

  for (std::string& value : values) {
    value = MakeRandomString(generator);
  }
  if (kind == DataKind::kSorted) {
    std::sort(values.begin(), values.end());
  } else if (kind == DataKind::kReverse) {
    std::sort(values.begin(), values.end(), std::greater<std::string>{});
  }
  return values;
}

template <typename T>
std::vector<std::vector<T>> MakeBases(const Scenario& scenario, int size) {
  std::vector<std::vector<T>> bases;
  bases.reserve(kDatasets);
  for (int dataset = 0; dataset < kDatasets; ++dataset) {
    const std::uint32_t seed = MakeSeed(scenario.seed,
                                        TypeInfo<T>::seed_salt, size, dataset);
    bases.push_back(MakeData<T>(scenario.kind, size, seed));
  }
  return bases;
}

void AddChecksum(const std::vector<int>& values) {
  for (int value : values) {
    checksum += static_cast<std::uint64_t>(value);
  }
}

void AddChecksum(const std::vector<std::string>& values) {
  for (const std::string& value : values) {
    checksum += value.size();
    for (char character : value) {
      checksum += static_cast<unsigned char>(character);
    }
  }
}

template <typename T, typename SortFunction>
std::int64_t MeasureAverageNanoseconds(const std::vector<T>& base, int batch,
                                       SortFunction sort_function) {
  const std::size_t size = base.size();
  std::vector<T> storage(size * static_cast<std::size_t>(batch));
  for (int copy = 0; copy < batch; ++copy) {
    std::copy(base.begin(), base.end(),
              storage.begin() + static_cast<std::size_t>(copy) * size);
  }

  const auto start = Clock::now();
  for (int copy = 0; copy < batch; ++copy) {
    T* first = storage.data() + static_cast<std::size_t>(copy) * size;
    sort_function(first, first + size, std::less<T>{});
  }
  const auto finish = Clock::now();

  for (int copy = 0; copy < batch; ++copy) {
    const auto begin = storage.begin() + static_cast<std::size_t>(copy) * size;
    const auto end = begin + static_cast<std::ptrdiff_t>(size);
    if (!std::is_sorted(begin, end, std::less<T>{})) {
      std::cerr << "Benchmark sorting result is not sorted\n";
      std::exit(1);
    }
    AddChecksum(std::vector<T>(begin, end));
  }

  const std::int64_t elapsed =
      std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start)
          .count();
  return elapsed / batch;
}

template <typename T, typename SortFunction>
int ChooseBatch(const std::vector<T>& base, SortFunction sort_function) {
  const int pilot_batch = base.size() <= 16 ? 256 : (base.size() <= 48 ? 64 : 8);
  std::array<std::int64_t, 3> samples{};
  for (std::int64_t& sample : samples) {
    sample = MeasureAverageNanoseconds(base, pilot_batch, sort_function);
  }
  std::sort(samples.begin(), samples.end());
  const std::int64_t estimate = std::max<std::int64_t>(samples[1], 1);
  const std::int64_t wanted =
      (kTargetMeasurementNanoseconds + estimate - 1) / estimate;
  return static_cast<int>(std::clamp<std::int64_t>(wanted, 1, kMaxBatch));
}

void WriteMeasurement(std::ofstream& output, const char* data_type,
                      const Scenario& scenario, const char* algorithm, int size,
                      int dataset, int repeat, int batch,
                      std::int64_t time_ns) {
  output << data_type << ',' << scenario.name << ',' << algorithm << ',' << size
         << ',' << dataset << ',' << repeat << ',' << batch << ',' << time_ns
         << '\n';
}

template <typename T>
void RunMeasurements(std::ofstream& measurements, std::ofstream& threshold_scan) {
  for (const Scenario& scenario : kScenarios) {
    for (int size : kSizes) {
      const std::vector<std::vector<T>> bases = MakeBases<T>(scenario, size);
      const auto quick_sort = [](T* first, T* last, std::less<T> comp) {
        BenchmarkQuickSort(first, last, comp);
      };
      const auto insertion_sort = [](T* first, T* last, std::less<T> comp) {
        BenchmarkInsertionSort(first, last, comp);
      };

      const int quick_batch = ChooseBatch(bases[0], quick_sort);
      const int insertion_batch = ChooseBatch(bases[0], insertion_sort);
      const int batch = std::max(quick_batch, insertion_batch);

      for (int warmup = 0; warmup < 2; ++warmup) {
        MeasureAverageNanoseconds(bases[0], batch, quick_sort);
        MeasureAverageNanoseconds(bases[0], batch, insertion_sort);
      }

      for (int repeat = 1; repeat <= kMainRepeats; ++repeat) {
        for (int dataset = 0; dataset < kDatasets; ++dataset) {
          const std::vector<T>& base = bases[dataset];
          const bool quick_sort_first = (repeat + dataset) % 2 == 0;

          if (quick_sort_first) {
            const std::int64_t quick_time =
                MeasureAverageNanoseconds(base, batch, quick_sort);
            WriteMeasurement(measurements, TypeInfo<T>::name, scenario,
                             "quicksort", size, dataset, repeat, batch,
                             quick_time);

            const std::int64_t insertion_time =
                MeasureAverageNanoseconds(base, batch, insertion_sort);
            WriteMeasurement(measurements, TypeInfo<T>::name, scenario,
                             "insertion", size, dataset, repeat, batch,
                             insertion_time);
          } else {
            const std::int64_t insertion_time =
                MeasureAverageNanoseconds(base, batch, insertion_sort);
            WriteMeasurement(measurements, TypeInfo<T>::name, scenario,
                             "insertion", size, dataset, repeat, batch,
                             insertion_time);

            const std::int64_t quick_time =
                MeasureAverageNanoseconds(base, batch, quick_sort);
            WriteMeasurement(measurements, TypeInfo<T>::name, scenario,
                             "quicksort", size, dataset, repeat, batch,
                             quick_time);
          }
        }
      }

      if (size < 16) {
        continue;
      }

      for (int warmup = 0; warmup < 2; ++warmup) {
        for (int threshold : kThresholds) {
          MeasureAverageNanoseconds(
              bases[0], batch,
              [threshold](T* first, T* last, std::less<T> comp) {
                BenchmarkHybridSort(first, last, comp, threshold);
              });
        }
      }

      for (int repeat = 1; repeat <= kThresholdRepeats; ++repeat) {
        for (int dataset = 0; dataset < kDatasets; ++dataset) {
          const std::vector<T>& base = bases[dataset];

          for (std::size_t offset = 0; offset < kThresholds.size(); ++offset) {
            const std::size_t index =
                (offset + static_cast<std::size_t>(repeat + dataset)) %
                kThresholds.size();
            const int threshold = kThresholds[index];
            const std::int64_t elapsed = MeasureAverageNanoseconds(
                base, batch,
                [threshold](T* first, T* last, std::less<T> comp) {
                  BenchmarkHybridSort(first, last, comp, threshold);
                });
            threshold_scan << TypeInfo<T>::name << ',' << scenario.name << ','
                           << threshold << ',' << size << ',' << dataset << ','
                           << repeat << ',' << batch << ',' << elapsed << '\n';
          }
        }
      }
    }
  }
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
  measurements << "data_type,scenario,algorithm,size,dataset,repeat,batch,"
                  "time_ns\n";

  std::ofstream threshold_scan(threshold_path);
  if (!threshold_scan) {
    std::cerr << "Cannot open " << threshold_path << '\n';
    return 1;
  }
  threshold_scan << "data_type,scenario,threshold,size,dataset,repeat,batch,"
                    "time_ns\n";

  RunMeasurements<int>(measurements, threshold_scan);
  RunMeasurements<std::string>(measurements, threshold_scan);

  std::cout << "Wrote " << measurements_path << " and " << threshold_path
            << '\n';
  std::cout << "Datasets: " << kDatasets
            << ", main repeats: " << kMainRepeats
            << ", threshold repeats: " << kThresholdRepeats << '\n';
  std::cout << "Checksum: " << checksum << '\n';
  return 0;
}
