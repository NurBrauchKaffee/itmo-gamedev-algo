#ifndef QUICKSORT_QUICKSORT_HPP_
#define QUICKSORT_QUICKSORT_HPP_

#include <cstddef>
#include <utility>

namespace quicksort {

namespace detail {

inline constexpr std::ptrdiff_t kInsertionSortThreshold = 32;

template <typename T>
void Swap(T& a, T& b) {
  if (&a == &b) {
    return;
  }
  T temp = std::move(a);
  a = std::move(b);
  b = std::move(temp);
}

template <typename T, typename Compare>
void InsertionSort(T* first, T* last, Compare comp) {
  if (first == last) {
    return;
  }

  for (T* current = first + 1; current < last; ++current) {
    T value = std::move(*current);
    T* position = current;
    while (position > first && comp(value, *(position - 1))) {
      *position = std::move(*(position - 1));
      --position;
    }
    *position = std::move(value);
  }
}

template <typename T, typename Compare>
void MoveMedianOfThreeToFirst(T* first, T* last, Compare comp) {
  T* middle = first + (last - first) / 2;
  T* final_element = last - 1;

  if (comp(*middle, *first)) {
    Swap(*middle, *first);
  }
  if (comp(*final_element, *first)) {
    Swap(*final_element, *first);
  }
  if (comp(*final_element, *middle)) {
    Swap(*final_element, *middle);
  }

  Swap(*first, *middle);
}

template <typename T, typename Compare>
T* Partition(T* first, T* last, Compare comp) {
  MoveMedianOfThreeToFirst(first, last, comp);

  T* left = first + 1;
  T* right = last - 1;

  while (true) {
    while (left <= right && comp(*left, *first)) {
      ++left;
    }
    while (left <= right && comp(*first, *right)) {
      --right;
    }
    if (left > right) {
      break;
    }

    Swap(*left, *right);
    ++left;
    --right;
  }

  Swap(*first, *right);
  return right;
}

}  // namespace detail

template <typename T, typename Compare>
void sort(T* first, T* last, Compare comp) {
  if (first == last) {
    return;
  }

  while (last - first > detail::kInsertionSortThreshold) {
    T* pivot = detail::Partition(first, last, comp);
    const std::ptrdiff_t left_size = pivot - first;
    const std::ptrdiff_t right_size = last - (pivot + 1);

    if (left_size < right_size) {
      sort(first, pivot, comp);
      first = pivot + 1;
    } else {
      sort(pivot + 1, last, comp);
      last = pivot;
    }
  }

  detail::InsertionSort(first, last, comp);
}

}  // namespace quicksort

#endif  // QUICKSORT_QUICKSORT_HPP_
