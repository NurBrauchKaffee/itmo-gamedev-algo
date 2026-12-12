#ifndef DYNAMIC_ARRAY_ARRAY_HPP_
#define DYNAMIC_ARRAY_ARRAY_HPP_

#include <cassert>
#include <cstdlib>
#include <new>
#include <utility>

template <typename T>
class Array final {
 public:
  class Iterator {
   public:
    Iterator(Array* array, int index, int step)
        : array_(array), index_(index), step_(step) {}

    const T& get() const { return (*array_)[index_]; }

    void set(const T& value) { (*array_)[index_] = value; }

    void next() { index_ += step_; }

    bool hasNext() const {
      if (step_ > 0) {
        return index_ < array_->size_;
      }
      return index_ >= 0;
    }

   private:
    Array* array_;
    int index_;
    int step_;
  };

  class ConstIterator {
   public:
    ConstIterator(const Array* array, int index, int step)
        : array_(array), index_(index), step_(step) {}

    const T& get() const { return (*array_)[index_]; }

    void next() { index_ += step_; }

    bool hasNext() const {
      if (step_ > 0) {
        return index_ < array_->size_;
      }
      return index_ >= 0;
    }

   private:
    const Array* array_;
    int index_;
    int step_;
  };

  Array() : Array(8) {}

  Array(int capacity) : data_(nullptr), size_(0), capacity_(capacity) {
    if (capacity_ > 0) {
      data_ = static_cast<T*>(std::malloc(sizeof(T) * capacity_));
      if (data_ == nullptr) {
        throw std::bad_alloc();
      }
    } else {
      capacity_ = 0;
    }
  }

  Array(const Array& other)
      : data_(nullptr), size_(0), capacity_(other.capacity_) {
    if (capacity_ > 0) {
      data_ = static_cast<T*>(std::malloc(sizeof(T) * capacity_));
      if (data_ == nullptr) {
        throw std::bad_alloc();
      }
    }

    int constructed = 0;
    try {
      for (int i = 0; i < other.size_; ++i) {
        new (data_ + i) T(other.data_[i]);
        ++constructed;
      }
    } catch (...) {
      for (int i = 0; i < constructed; ++i) {
        data_[i].~T();
      }
      std::free(data_);
      throw;
    }
    size_ = other.size_;
  }

  Array(Array&& other) noexcept
      : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.capacity_ = 0;
  }

  ~Array() { DestroyAndFree(); }

  Array& operator=(const Array& other) {
    if (this != &other) {
      Array copy(other);
      Swap(copy);
    }
    return *this;
  }

  Array& operator=(Array&& other) noexcept {
    if (this != &other) {
      DestroyAndFree();
      data_ = other.data_;
      size_ = other.size_;
      capacity_ = other.capacity_;
      other.data_ = nullptr;
      other.size_ = 0;
      other.capacity_ = 0;
    }
    return *this;
  }

  int insert(const T& value) { return insert(size_, value); }

  int insert(int index, const T& value) {
    assert(index >= 0);
    assert(index <= size_);

    T saved(value);
    if (size_ == capacity_) {
      Grow();
    }

    for (int i = size_; i > index; --i) {
      new (data_ + i) T(std::move_if_noexcept(data_[i - 1]));
      data_[i - 1].~T();
    }

    new (data_ + index) T(std::move(saved));
    ++size_;
    return index;
  }

  void remove(int index) {
    assert(index >= 0);
    assert(index < size_);

    for (int i = index; i < size_ - 1; ++i) {
      data_[i] = std::move(data_[i + 1]);
    }
    data_[size_ - 1].~T();
    --size_;
  }

  const T& operator[](int index) const {
    assert(index >= 0);
    assert(index < size_);
    return data_[index];
  }

  T& operator[](int index) {
    assert(index >= 0);
    assert(index < size_);
    return data_[index];
  }

  int size() const { return size_; }

  Iterator iterator() { return Iterator(this, 0, 1); }

  ConstIterator iterator() const { return ConstIterator(this, 0, 1); }

  Iterator reverseIterator() { return Iterator(this, size_ - 1, -1); }

  ConstIterator reverseIterator() const {
    return ConstIterator(this, size_ - 1, -1);
  }

 private:
  void Grow() {
    int new_capacity = capacity_ == 0 ? 1 : capacity_ * 2;
    T* new_data =
        static_cast<T*>(std::malloc(sizeof(T) * new_capacity));
    if (new_data == nullptr) {
      throw std::bad_alloc();
    }

    int constructed = 0;
    try {
      for (int i = 0; i < size_; ++i) {
        new (new_data + i) T(std::move_if_noexcept(data_[i]));
        ++constructed;
      }
    } catch (...) {
      for (int i = 0; i < constructed; ++i) {
        new_data[i].~T();
      }
      std::free(new_data);
      throw;
    }

    for (int i = 0; i < size_; ++i) {
      data_[i].~T();
    }
    std::free(data_);

    data_ = new_data;
    capacity_ = new_capacity;
  }

  void DestroyAndFree() {
    for (int i = 0; i < size_; ++i) {
      data_[i].~T();
    }
    std::free(data_);
    data_ = nullptr;
    size_ = 0;
    capacity_ = 0;
  }

  void Swap(Array& other) noexcept {
    std::swap(data_, other.data_);
    std::swap(size_, other.size_);
    std::swap(capacity_, other.capacity_);
  }

  T* data_;
  int size_;
  int capacity_;
};

#endif
