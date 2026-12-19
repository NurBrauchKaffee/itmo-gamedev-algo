#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "QuickSort.hpp"

namespace {

template <typename T>
void SortVector(std::vector<T>& values) {
  if (values.empty()) {
    return;
  }
  quicksort::sort(values.data(), values.data() + values.size(),
                  [](const T& a, const T& b) { return a < b; });
}

struct Greater {
  bool operator()(int a, int b) const { return a > b; }
};

struct Record {
  int key;
  std::string name;
};

struct CountingComparator {
  int* calls;

  bool operator()(int a, int b) const {
    ++(*calls);
    return a < b;
  }
};

class MoveOnly {
 public:
  explicit MoveOnly(int value)
      : value_(value), payload_("payload_" + std::to_string(value)) {}

  MoveOnly(const MoveOnly&) = delete;
  MoveOnly& operator=(const MoveOnly&) = delete;

  MoveOnly(MoveOnly&& other) noexcept
      : value_(other.value_), payload_(std::move(other.payload_)) {
    other.value_ = -1;
  }

  MoveOnly& operator=(MoveOnly&& other) noexcept {
    value_ = other.value_;
    payload_ = std::move(other.payload_);
    other.value_ = -1;
    return *this;
  }

  int value() const { return value_; }
  const std::string& payload() const { return payload_; }

 private:
  int value_;
  std::string payload_;
};

TEST(QuickSortTest, EmptyRangeIsAccepted) {
  int value = 42;
  quicksort::sort(&value, &value, [](int a, int b) { return a < b; });

  EXPECT_EQ(value, 42);
}

TEST(QuickSortTest, SingleElementIsUnchanged) {
  std::vector<int> values{7};
  SortVector(values);

  EXPECT_EQ(values, (std::vector<int>{7}));
}

TEST(QuickSortTest, TwoElementsAreSortedInBothInitialOrders) {
  std::vector<int> ascending{1, 2};
  std::vector<int> descending{2, 1};

  SortVector(ascending);
  SortVector(descending);

  EXPECT_EQ(ascending, (std::vector<int>{1, 2}));
  EXPECT_EQ(descending, (std::vector<int>{1, 2}));
}

TEST(QuickSortTest, UnsortedArrayIsSorted) {
  std::vector<int> values(40);
  for (int i = 0; i < 40; ++i) {
    values[i] = (i * 17) % 40;
  }
  std::vector<int> expected(40);
  std::iota(expected.begin(), expected.end(), 0);

  SortVector(values);

  EXPECT_EQ(values, expected);
}

TEST(QuickSortTest, AlreadySortedArrayStaysSorted) {
  std::vector<int> values(100);
  std::iota(values.begin(), values.end(), 1);
  const std::vector<int> expected = values;

  SortVector(values);

  EXPECT_EQ(values, expected);
}

TEST(QuickSortTest, ReverseSortedArrayIsSorted) {
  std::vector<int> values(100);
  for (int i = 0; i < 100; ++i) {
    values[i] = 100 - i;
  }
  std::vector<int> expected(100);
  std::iota(expected.begin(), expected.end(), 1);

  SortVector(values);

  EXPECT_EQ(values, expected);
}

TEST(QuickSortTest, ArrayWithDuplicatesIsSorted) {
  std::vector<int> values;
  values.reserve(100);
  for (int i = 0; i < 100; ++i) {
    values.push_back((i * 37) % 5 + 1);
  }
  std::vector<int> expected;
  expected.reserve(100);
  for (int value = 1; value <= 5; ++value) {
    expected.insert(expected.end(), 20, value);
  }

  SortVector(values);

  EXPECT_EQ(values, expected);
}

TEST(QuickSortTest, ArrayOfEqualElementsIsSorted) {
  std::vector<int> values(2000, 17);
  SortVector(values);

  ASSERT_EQ(values.size(), 2000);
  for (int value : values) {
    EXPECT_EQ(value, 17);
  }
}

TEST(QuickSortTest, NegativeNumbersAreSorted) {
  std::vector<int> values{-5, 3, -11, 0, 8, -2, 3, -100};
  SortVector(values);

  EXPECT_EQ(values, (std::vector<int>{-100, -11, -5, -2, 0, 3, 3, 8}));
}

TEST(QuickSortTest, LargeRandomArrayIsSorted) {
  std::mt19937 generator(123456u);
  std::uniform_int_distribution<int> distribution(-100000, 100000);

  std::vector<int> values(5000);
  for (int& value : values) {
    value = distribution(generator);
  }
  std::vector<int> expected = values;

  SortVector(values);
  std::sort(expected.begin(), expected.end());

  EXPECT_EQ(values, expected);
}

TEST(QuickSortTest, DescendingComparatorSortsInDescendingOrder) {
  std::vector<int> values(100);
  std::iota(values.begin(), values.end(), 1);

  quicksort::sort(values.data(), values.data() + values.size(), Greater{});

  for (int i = 0; i < 100; ++i) {
    EXPECT_EQ(values[i], 100 - i);
  }
}

TEST(QuickSortTest, StringsAreSorted) {
  std::vector<std::string> values;
  values.reserve(80);
  for (int i = 0; i < 80; ++i) {
    values.push_back("name_" + std::to_string((i * 37) % 80));
  }
  std::vector<std::string> expected = values;
  std::sort(expected.begin(), expected.end());

  SortVector(values);

  EXPECT_EQ(values, expected);
}

TEST(QuickSortTest, CustomTypeIsSortedByComparator) {
  std::vector<Record> records;
  records.reserve(40);
  for (int i = 0; i < 40; ++i) {
    const int key = (i * 17) % 40 + 1;
    records.push_back({key, "record_" + std::to_string(key)});
  }

  quicksort::sort(records.data(), records.data() + records.size(),
                  [](const Record& a, const Record& b) { return a.key < b.key; });

  ASSERT_EQ(records.size(), 40);
  for (std::size_t i = 0; i < records.size(); ++i) {
    EXPECT_EQ(records[i].key, static_cast<int>(i) + 1);
    EXPECT_EQ(records[i].name, "record_" + std::to_string(i + 1));
  }
}

TEST(QuickSortTest, MoveOnlyTypeCanBeSorted) {
  std::vector<MoveOnly> values;
  values.reserve(64);
  for (int i = 0; i < 64; ++i) {
    values.emplace_back((i * 29) % 64);
  }

  quicksort::sort(values.data(), values.data() + values.size(),
                  [](const MoveOnly& a, const MoveOnly& b) {
                    return a.value() < b.value();
                  });

  ASSERT_EQ(values.size(), 64);
  for (int i = 0; i < 64; ++i) {
    EXPECT_EQ(values[i].value(), i);
    EXPECT_EQ(values[i].payload(), "payload_" + std::to_string(i));
  }
}

TEST(QuickSortTest, OnlyRequestedSubrangeIsSorted) {
  std::vector<int> values;
  values.reserve(70);
  values.push_back(999);
  for (int i = 0; i < 68; ++i) {
    values.push_back((i * 29) % 68);
  }
  values.push_back(-999);

  quicksort::sort(values.data() + 1, values.data() + 69,
                  [](int a, int b) { return a < b; });

  EXPECT_EQ(values.front(), 999);
  EXPECT_EQ(values.back(), -999);
  for (int i = 0; i < 68; ++i) {
    EXPECT_EQ(values[static_cast<std::size_t>(i) + 1], i);
  }
}

TEST(QuickSortTest, EmptySubrangeInMiddleChangesNothing) {
  std::vector<int> values{3, 1, 2};
  quicksort::sort(values.data() + 1, values.data() + 1,
                  [](int a, int b) { return a < b; });

  EXPECT_EQ(values, (std::vector<int>{3, 1, 2}));
}

TEST(QuickSortTest, SizesAroundThresholdAreSorted) {
  for (int size : {13, 14, 15, 16, 18, 23, 24, 31, 32, 33}) {
    SCOPED_TRACE(size);
    std::vector<int> values(static_cast<std::size_t>(size));
    for (int i = 0; i < size; ++i) {
      values[static_cast<std::size_t>(i)] = (i * 17 + size * 3) % (size + 5);
    }
    std::vector<int> expected = values;

    SortVector(values);
    std::sort(expected.begin(), expected.end());

    EXPECT_EQ(values, expected);
  }
}

TEST(QuickSortTest, ManySizesAndDistributionsMatchStdSort) {
  std::mt19937 generator(20261219u);
  for (int size = 1; size <= 120; ++size) {
    for (int mode = 0; mode < 3; ++mode) {
      SCOPED_TRACE(testing::Message() << "size=" << size << " mode=" << mode);
      const int limit = mode == 0 ? 4 : 1000;
      std::uniform_int_distribution<int> distribution(-limit, limit);
      std::vector<int> values(static_cast<std::size_t>(size));
      for (int& value : values) {
        value = distribution(generator);
      }
      std::vector<int> expected = values;

      if (mode == 2) {
        quicksort::sort(values.data(), values.data() + values.size(),
                        Greater{});
        std::sort(expected.begin(), expected.end(), Greater{});
      } else {
        SortVector(values);
        std::sort(expected.begin(), expected.end());
      }

      EXPECT_EQ(values, expected);
    }
  }
}

TEST(QuickSortTest, DescendingStringsWithDuplicatesAreSorted) {
  std::vector<std::string> values;
  values.reserve(60);
  for (int i = 0; i < 60; ++i) {
    values.push_back("key_" + std::to_string((i * 17) % 12));
  }
  std::vector<std::string> expected = values;
  const auto greater = [](const std::string& a, const std::string& b) {
    return a > b;
  };

  quicksort::sort(values.data(), values.data() + values.size(), greater);
  std::sort(expected.begin(), expected.end(), greater);

  EXPECT_EQ(values, expected);
}

TEST(QuickSortTest, ComparatorIsInvoked) {
  int calls = 0;
  std::vector<int> values(50);
  for (int i = 0; i < 50; ++i) {
    values[static_cast<std::size_t>(i)] = (i * 17) % 50;
  }

  quicksort::sort(values.data(), values.data() + values.size(),
                  CountingComparator{&calls});

  EXPECT_GT(calls, 0);
  EXPECT_TRUE(std::is_sorted(values.begin(), values.end()));
}

}  // namespace
