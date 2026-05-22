/**
 * @file stream_array.hpp
 * @brief Owning arrays and non-owning views for block-local state storage.
 */

#ifndef STREAM_ARRAY_HPP
#define STREAM_ARRAY_HPP

#include <array>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "stream_macros.hpp"

/**
 * @brief Non-owning strided multidimensional view with row-major storage.
 * @tparam T Element type.
 * @tparam Rank Number of logical dimensions.
 */
template <typename T, std::size_t Rank>
class ArrayView {
 public:
  /** @brief Type used to store logical extents. */
  using extent_type = std::array<int, Rank>;
  /** @brief Type used to store row-major strides in elements. */
  using stride_type = std::array<std::size_t, Rank>;

  /** @brief Construct an empty view. */
  ArrayView() = default;

  /**
   * @brief Construct a view from raw storage metadata.
   * @param data Pointer to the first element of the underlying storage.
   * @param extents Logical extents for each dimension.
   * @param strides Row-major strides expressed in elements.
   */
  ArrayView(T* data, const extent_type& extents, const stride_type& strides)
      : data_(data), extents_(extents), strides_(strides) {}

  /**
   * @brief Return the underlying data pointer.
   * @return Pointer to the first element in the viewed storage.
   */
  [[nodiscard]] T* data() const { return data_; }
  /**
   * @brief Return the logical extents for each dimension.
   * @return Immutable rank-sized extent array.
   */
  [[nodiscard]] const extent_type& extents() const { return extents_; }
  /**
   * @brief Return the row-major strides for each dimension.
   * @return Immutable rank-sized stride array in elements.
   */
  [[nodiscard]] const stride_type& strides() const { return strides_; }

  /**
   * @brief Access one element by logical indices.
   * @param indices One index per dimension.
   * @return Reference to the selected element.
   */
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
  /** @brief Pointer to the underlying contiguous storage. */
  T* data_ = nullptr;
  /** @brief Logical extent of each dimension. */
  extent_type extents_{};
  /** @brief Row-major stride of each dimension in elements. */
  stride_type strides_{};
};

/**
 * @brief Owning contiguous multidimensional array with row-major layout.
 * @tparam T Element type.
 * @tparam Rank Number of logical dimensions.
 */
template <typename T, std::size_t Rank>
class StreamArray {
 public:
  /** @brief Type used to store logical extents. */
  using extent_type = std::array<int, Rank>;
  /** @brief Type used to store row-major strides in elements. */
  using stride_type = std::array<std::size_t, Rank>;

  /** @brief Construct an empty array. */
  StreamArray() = default;

  /**
   * @brief Construct an array and allocate storage for the requested extents.
   * @param extents Logical extents for each dimension.
   */
  explicit StreamArray(const extent_type& extents) { Resize(extents); }

  /**
   * @brief Deep-copy constructor.
   * @param other Source array whose contents and metadata are copied.
   */
  StreamArray(const StreamArray& other) { CopyFrom(other); }

  /**
   * @brief Deep-copy assignment operator.
   * @param other Source array whose contents and metadata are copied.
   * @return Reference to this array after assignment.
   */
  StreamArray& operator=(const StreamArray& other) {
    if (this != &other) {
      CopyFrom(other);
    }
    return *this;
  }

  /**
   * @brief Move constructor.
   * @param other Source array whose storage ownership is transferred.
   */
  StreamArray(StreamArray&& other) noexcept { MoveFrom(std::move(other)); }

  /**
   * @brief Move assignment operator.
   * @param other Source array whose storage ownership is transferred.
   * @return Reference to this array after assignment.
   */
  StreamArray& operator=(StreamArray&& other) noexcept {
    if (this != &other) {
      delete[] data_;
      MoveFrom(std::move(other));
    }
    return *this;
  }

  /** @brief Release the owned storage. */
  ~StreamArray() { delete[] data_; }

  /**
   * @brief Resize the array and recompute strides.
   * @param extents New logical extents for each dimension.
   *
   * Existing contents are discarded when the total element count changes.
   */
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
      strides_[dim - 1] = strides_[dim] * static_cast<std::size_t>(extents_[dim]);
    }
  }

  /**
   * @brief Access one mutable element by logical indices.
   * @param indices One index per dimension.
   * @return Reference to the selected element.
   */
  template <typename... Indices>
  STREAM_HOST_DEVICE T& operator()(Indices... indices) {
    return View()(indices...);
  }

  /**
   * @brief Access one read-only element by logical indices.
   * @param indices One index per dimension.
   * @return Reference to the selected element.
   */
  template <typename... Indices>
  STREAM_HOST_DEVICE const T& operator()(Indices... indices) const {
    return ConstView()(indices...);
  }

  /**
   * @brief Fill all elements with one value.
   * @param value Value assigned to every element.
   */
  void Fill(const T& value) {
    for (std::size_t i = 0; i < size_; ++i) {
      data_[i] = value;
    }
  }

  /**
   * @brief Return a mutable view over the entire array.
   * @return Non-owning view spanning the full allocation.
   */
  [[nodiscard]] ArrayView<T, Rank> View() {
    return ArrayView<T, Rank>(data_, extents_, strides_);
  }

  /**
   * @brief Return a read-only view over the entire array.
   * @return Non-owning const view spanning the full allocation.
   */
  [[nodiscard]] ArrayView<const T, Rank> ConstView() const {
    return ArrayView<const T, Rank>(data_, extents_, strides_);
  }

  /**
   * @brief Return the logical extents for each dimension.
   * @return Immutable rank-sized extent array.
   */
  [[nodiscard]] const extent_type& extents() const { return extents_; }
  /**
   * @brief Return the total number of stored elements.
   * @return Element count in the contiguous allocation.
   */
  [[nodiscard]] std::size_t size() const { return size_; }
  /**
   * @brief Return a mutable pointer to the contiguous storage.
   * @return Pointer to the first owned element, or `nullptr` for an empty array.
   */
  [[nodiscard]] T* data() { return data_; }
  /**
   * @brief Return a read-only pointer to the contiguous storage.
   * @return Pointer to the first owned element, or `nullptr` for an empty array.
   */
  [[nodiscard]] const T* data() const { return data_; }

 private:
  /**
   * @brief Deep-copy another array's storage and metadata.
   * @param other Source array.
   */
  void CopyFrom(const StreamArray& other) {
    Resize(other.extents_);
    for (std::size_t i = 0; i < size_; ++i) {
      data_[i] = other.data_[i];
    }
  }

  /**
   * @brief Steal another array's storage and metadata.
   * @param other Source array that is left empty.
   */
  void MoveFrom(StreamArray&& other) noexcept {
    data_ = other.data_;
    size_ = other.size_;
    extents_ = other.extents_;
    strides_ = other.strides_;
    other.data_ = nullptr;
    other.size_ = 0;
  }

  /** @brief Pointer to the owned contiguous storage. */
  T* data_ = nullptr;
  /** @brief Total number of elements in the allocation. */
  std::size_t size_ = 0;
  /** @brief Logical extent of each dimension. */
  extent_type extents_{};
  /** @brief Row-major stride of each dimension in elements. */
  stride_type strides_{};
};

#endif  // STREAM_ARRAY_HPP
