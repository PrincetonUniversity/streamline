#ifndef STREAM_ARRAY_HPP
#define STREAM_ARRAY_HPP

#include <array>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "stream_macros.hpp"

template <typename T, std::size_t Rank>
class ArrayView {
 public:
  using extent_type = std::array<int, Rank>;
  using stride_type = std::array<std::size_t, Rank>;

  ArrayView() = default;
  ArrayView(T* data, const extent_type& extents, const stride_type& strides)
      : data_(data), extents_(extents), strides_(strides) {}

  T* data() const { return data_; }
  const extent_type& extents() const { return extents_; }
  const stride_type& strides() const { return strides_; }

  template <typename... Indices>
  STREAM_HOST_DEVICE T& operator()(Indices... indices) const {
    static_assert(sizeof...(Indices) == Rank, "Rank mismatch in ArrayView::operator()");
    const std::array<int, Rank> idx{static_cast<int>(indices)...};
    std::size_t offset = 0;
    for (std::size_t dim = 0; dim < Rank; ++dim) {
      offset += static_cast<std::size_t>(idx[dim]) * strides_[dim];
    }
    return data_[offset];
  }

 private:
  T* data_ = nullptr;
  extent_type extents_{};
  stride_type strides_{};
};

template <typename T, std::size_t Rank>
class StreamArray {
 public:
  using extent_type = std::array<int, Rank>;
  using stride_type = std::array<std::size_t, Rank>;

  StreamArray() = default;

  explicit StreamArray(const extent_type& extents) { Resize(extents); }

  StreamArray(const StreamArray& other) { CopyFrom(other); }
  StreamArray& operator=(const StreamArray& other) {
    if (this != &other) {
      CopyFrom(other);
    }
    return *this;
  }

  StreamArray(StreamArray&& other) noexcept { MoveFrom(std::move(other)); }
  StreamArray& operator=(StreamArray&& other) noexcept {
    if (this != &other) {
      delete[] data_;
      MoveFrom(std::move(other));
    }
    return *this;
  }

  ~StreamArray() { delete[] data_; }

  void Resize(const extent_type& extents) {
    std::size_t new_size = 1;
    for (const int extent : extents) {
      if (extent <= 0) {
        throw std::invalid_argument("StreamArray extents must be positive");
      }
      new_size *= static_cast<std::size_t>(extent);
    }

    if (new_size != size_) {
      delete[] data_;
      data_ = new T[new_size]();
      size_ = new_size;
    }
    extents_ = extents;
    strides_[Rank - 1] = 1;
    for (std::size_t dim = Rank - 1; dim > 0; --dim) {
      strides_[dim - 1] =
          strides_[dim] * static_cast<std::size_t>(extents_[dim]);
    }
  }

  template <typename... Indices>
  STREAM_HOST_DEVICE T& operator()(Indices... indices) {
    return View()(indices...);
  }

  template <typename... Indices>
  STREAM_HOST_DEVICE const T& operator()(Indices... indices) const {
    return ConstView()(indices...);
  }

  void Fill(const T& value) {
    for (std::size_t i = 0; i < size_; ++i) {
      data_[i] = value;
    }
  }

  ArrayView<T, Rank> View() { return ArrayView<T, Rank>(data_, extents_, strides_); }
  ArrayView<const T, Rank> ConstView() const {
    return ArrayView<const T, Rank>(data_, extents_, strides_);
  }

  const extent_type& extents() const { return extents_; }
  std::size_t size() const { return size_; }
  T* data() { return data_; }
  const T* data() const { return data_; }

 private:
  void CopyFrom(const StreamArray& other) {
    Resize(other.extents_);
    for (std::size_t i = 0; i < size_; ++i) {
      data_[i] = other.data_[i];
    }
  }

  void MoveFrom(StreamArray&& other) noexcept {
    data_ = other.data_;
    size_ = other.size_;
    extents_ = other.extents_;
    strides_ = other.strides_;
    other.data_ = nullptr;
    other.size_ = 0;
  }

  T* data_ = nullptr;
  std::size_t size_ = 0;
  extent_type extents_{};
  stride_type strides_{};
};

#endif  // STREAM_ARRAY_HPP
