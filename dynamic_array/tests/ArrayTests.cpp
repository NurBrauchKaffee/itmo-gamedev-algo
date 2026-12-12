#include <gtest/gtest.h>

#include <initializer_list>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "Array.hpp"

namespace {

template <typename T>
void ExpectArray(const Array<T>& array, std::initializer_list<T> expected) {
  ASSERT_EQ(array.size(), static_cast<int>(expected.size()));
  int index = 0;
  for (const T& value : expected) {
    EXPECT_EQ(array[index], value);
    ++index;
  }
}

class Tracked {
 public:
  explicit Tracked(int value = 0) : value_(value) { ++alive_; }

  Tracked(const Tracked& other) : value_(other.value_) { ++alive_; }

  Tracked(Tracked&& other) noexcept : value_(other.value_) {
    other.value_ = -1;
    ++alive_;
  }

  Tracked& operator=(const Tracked& other) {
    value_ = other.value_;
    return *this;
  }

  Tracked& operator=(Tracked&& other) noexcept {
    value_ = other.value_;
    other.value_ = -1;
    return *this;
  }

  ~Tracked() { --alive_; }

  int value() const { return value_; }

  static int alive_;

 private:
  int value_;
};

int Tracked::alive_ = 0;

TEST(ArrayTest, DefaultConstructorCreatesEmptyArray) {
  Array<int> array;

  EXPECT_EQ(array.size(), 0);

  auto it = array.iterator();
  EXPECT_FALSE(it.hasNext());

  auto reverse_it = array.reverseIterator();
  EXPECT_FALSE(reverse_it.hasNext());
}

TEST(ArrayTest, ConstructorWithCapacityCreatesEmptyArray) {
  Array<int> array(4);
  EXPECT_EQ(array.size(), 0);

  array.insert(10);
  array.insert(20);
  array.insert(30);
  array.insert(40);
  ExpectArray(array, {10, 20, 30, 40});

  Array<int> zero_capacity(0);
  EXPECT_EQ(zero_capacity.size(), 0);
  zero_capacity.insert(7);
  ExpectArray(zero_capacity, {7});
}

TEST(ArrayTest, InsertAtEndAddsElements) {
  Array<int> array;

  EXPECT_EQ(array.insert(10), 0);
  EXPECT_EQ(array.insert(20), 1);
  EXPECT_EQ(array.insert(30), 2);

  EXPECT_EQ(array.size(), 3);
  ExpectArray(array, {10, 20, 30});
}

TEST(ArrayTest, InsertAtFrontAndMiddleShiftsElements) {
  Array<int> array;
  array.insert(10);
  array.insert(20);
  array.insert(30);

  EXPECT_EQ(array.insert(0, 5), 0);
  ExpectArray(array, {5, 10, 20, 30});

  EXPECT_EQ(array.insert(2, 15), 2);
  ExpectArray(array, {5, 10, 15, 20, 30});

  EXPECT_EQ(array.insert(5, 40), 5);
  ExpectArray(array, {5, 10, 15, 20, 30, 40});
}

TEST(ArrayTest, InsertReturnsPositionOfNewElement) {
  Array<int> array(1);

  EXPECT_EQ(array.insert(1), 0);
  EXPECT_EQ(array.insert(3), 1);
  EXPECT_EQ(array.insert(1, 2), 1);
  EXPECT_EQ(array.insert(0, 0), 0);

  ExpectArray(array, {0, 1, 2, 3});
}

TEST(ArrayTest, InsertUsesValueFromSameArrayBeforeShifting) {
  Array<int> array;
  for (int i = 1; i <= 5; ++i) {
    array.insert(i);
  }

  array.insert(0, array[2]);

  ExpectArray(array, {3, 1, 2, 3, 4, 5});
}

TEST(ArrayTest, RemoveFromFrontMiddleAndBack) {
  Array<int> array;
  for (int i = 1; i <= 5; ++i) {
    array.insert(i);
  }

  array.remove(0);
  ExpectArray(array, {2, 3, 4, 5});

  array.remove(1);
  ExpectArray(array, {2, 4, 5});

  array.remove(2);
  ExpectArray(array, {2, 4});

  array.remove(0);
  ExpectArray(array, {4});

  array.remove(0);
  EXPECT_EQ(array.size(), 0);
}

TEST(ArrayTest, RemoveKeepsArrayUsableAndDoesNotLoseElements) {
  Array<int> array;
  for (int i = 0; i < 20; ++i) {
    array.insert(i);
  }

  for (int i = 0; i < 10; ++i) {
    array.remove(5);
  }

  EXPECT_EQ(array.size(), 10);
  ExpectArray(array, {0, 1, 2, 3, 4, 15, 16, 17, 18, 19});
}

TEST(ArrayTest, SubscriptOperatorReadsAndWrites) {
  static_assert(
      std::is_same_v<decltype(std::declval<const Array<int>&>()[0]),
                     const int&>);
  static_assert(
      std::is_same_v<decltype(std::declval<Array<int>&>()[0]), int&>);

  Array<int> array;
  array.insert(10);
  array.insert(20);
  array.insert(30);

  EXPECT_EQ(array[0], 10);
  EXPECT_EQ(array[1], 20);

  array[0] = 100;
  array[2] = 300;
  ExpectArray(array, {100, 20, 300});

  const Array<int>& const_array = array;
  EXPECT_EQ(const_array[0], 100);
  EXPECT_EQ(const_array[2], 300);
}

TEST(ArrayTest, SizeChangesAfterInsertAndRemove) {
  Array<int> array;
  EXPECT_EQ(array.size(), 0);

  array.insert(1);
  EXPECT_EQ(array.size(), 1);

  array.insert(2);
  array.insert(3);
  EXPECT_EQ(array.size(), 3);

  array.remove(1);
  EXPECT_EQ(array.size(), 2);

  array.remove(0);
  array.remove(0);
  EXPECT_EQ(array.size(), 0);
}

TEST(ArrayTest, ForwardIteratorVisitsEveryElement) {
  Array<int> array;
  for (int i = 1; i <= 5; ++i) {
    array.insert(i);
  }

  int expected = 1;
  for (auto it = array.iterator(); it.hasNext(); it.next()) {
    EXPECT_EQ(it.get(), expected);
    ++expected;
  }

  EXPECT_EQ(expected, 6);
}

TEST(ArrayTest, IteratorCanChangeElements) {
  Array<int> array;
  for (int i = 1; i <= 4; ++i) {
    array.insert(i);
  }

  for (auto it = array.iterator(); it.hasNext(); it.next()) {
    it.set(it.get() * 10);
  }

  ExpectArray(array, {10, 20, 30, 40});
}

TEST(ArrayTest, ReverseIteratorVisitsEveryElementFromEndToStart) {
  Array<int> array;
  for (int i = 1; i <= 5; ++i) {
    array.insert(i);
  }

  std::vector<int> visited;
  for (auto it = array.reverseIterator(); it.hasNext(); it.next()) {
    visited.push_back(it.get());
  }

  EXPECT_EQ(visited, (std::vector<int>{5, 4, 3, 2, 1}));
}

TEST(ArrayTest, ConstIteratorWorksForForwardAndReverseTraversal) {
  Array<int> array;
  for (int i = 1; i <= 4; ++i) {
    array.insert(i);
  }

  const Array<int>& const_array = array;

  std::vector<int> forward;
  for (auto it = const_array.iterator(); it.hasNext(); it.next()) {
    forward.push_back(it.get());
  }
  EXPECT_EQ(forward, (std::vector<int>{1, 2, 3, 4}));

  std::vector<int> reverse;
  for (auto it = const_array.reverseIterator(); it.hasNext(); it.next()) {
    reverse.push_back(it.get());
  }
  EXPECT_EQ(reverse, (std::vector<int>{4, 3, 2, 1}));
}

TEST(ArrayTest, CopyConstructorMakesIndependentCopy) {
  Array<int> original;
  original.insert(1);
  original.insert(2);
  original.insert(3);

  Array<int> copy(original);
  ExpectArray(copy, {1, 2, 3});

  copy[0] = 100;
  copy.insert(4);

  ExpectArray(original, {1, 2, 3});
  ExpectArray(copy, {100, 2, 3, 4});
}

TEST(ArrayTest, CopyAssignmentReplacesContents) {
  Array<int> original;
  original.insert(1);
  original.insert(2);
  original.insert(3);

  Array<int> copy;
  copy.insert(99);

  copy = original;
  ExpectArray(copy, {1, 2, 3});

  copy[1] = 200;
  ExpectArray(original, {1, 2, 3});

  Array<int>* copy_ptr = &copy;
  copy = *copy_ptr;
  ExpectArray(copy, {1, 200, 3});
}

TEST(ArrayTest, MoveConstructorTransfersContents) {
  Array<int> original;
  original.insert(1);
  original.insert(2);
  original.insert(3);

  Array<int> moved(std::move(original));

  ExpectArray(moved, {1, 2, 3});
  EXPECT_EQ(original.size(), 0);

  original.insert(42);
  ExpectArray(original, {42});
}

TEST(ArrayTest, MoveAssignmentTransfersContents) {
  Array<int> original;
  original.insert(1);
  original.insert(2);
  original.insert(3);

  Array<int> moved;
  moved.insert(99);

  moved = std::move(original);

  ExpectArray(moved, {1, 2, 3});
  EXPECT_EQ(original.size(), 0);

  original.insert(42);
  ExpectArray(original, {42});
}

TEST(ArrayTest, ManyInsertsGrowCapacityRepeatedly) {
  Array<int> array(1);

  for (int i = 0; i < 1000; ++i) {
    EXPECT_EQ(array.insert(i), i);
  }

  EXPECT_EQ(array.size(), 1000);
  for (int i = 0; i < 1000; ++i) {
    EXPECT_EQ(array[i], i);
  }
}

TEST(ArrayTest, StringsSurviveGrowthCopyAndRemoval) {
  Array<std::string> array(1);

  for (int i = 0; i < 50; ++i) {
    array.insert("value_" + std::to_string(i));
  }

  EXPECT_EQ(array.size(), 50);
  for (int i = 0; i < 50; ++i) {
    EXPECT_EQ(array[i], "value_" + std::to_string(i));
  }

  std::string alias = array[25];
  array.insert(0, array[25]);

  EXPECT_EQ(array.size(), 51);
  EXPECT_EQ(array[0], alias);
  EXPECT_EQ(array[1], "value_0");
  EXPECT_EQ(array[26], "value_25");
  EXPECT_EQ(array[50], "value_49");

  array.remove(26);
  EXPECT_EQ(array.size(), 50);
  EXPECT_EQ(array[26], "value_26");

  Array<std::string> copy(array);
  EXPECT_EQ(copy.size(), 50);
  EXPECT_EQ(copy[0], alias);
  EXPECT_EQ(copy[49], "value_49");

  copy[0] = "changed";
  EXPECT_EQ(array[0], alias);
}

TEST(ArrayTest, ElementLifetimesAreManagedCorrectly) {
  ASSERT_EQ(Tracked::alive_, 0);

  {
    Array<Tracked> array;
    for (int i = 0; i < 50; ++i) {
      array.insert(Tracked(i));
    }
    EXPECT_EQ(array.size(), 50);
    EXPECT_EQ(Tracked::alive_, 50);

    array.remove(10);
    EXPECT_EQ(array.size(), 49);
    EXPECT_EQ(Tracked::alive_, 49);

    Array<Tracked> copy(array);
    EXPECT_EQ(Tracked::alive_, 98);

    Array<Tracked> moved(std::move(copy));
    EXPECT_EQ(Tracked::alive_, 98);
    EXPECT_EQ(copy.size(), 0);

    copy.insert(Tracked(1));
    EXPECT_EQ(Tracked::alive_, 99);

    EXPECT_EQ(moved[0].value(), 0);
    EXPECT_EQ(moved[48].value(), 49);
  }

  EXPECT_EQ(Tracked::alive_, 0);
}

}  // namespace
