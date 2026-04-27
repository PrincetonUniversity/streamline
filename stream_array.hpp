#ifndef STREAM_ARRAY_HPP_
#define STREAM_ARRAY_HPP_

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <utility>

template <std::size_t Rank>
class View {
 public:
  using index_type = std::size_t;

  View() { Reset(); }
  ~View() = default;
  View(const View&) = default;
  View& operator=(const View&) = default;
  View(View&&) = default;
  View& operator=(View&&) = default;

  void Reset() {
    rank_ = 1;
    offset_ = 0;
    shape_.fill(0);
    strides_.fill(0);
    strides_[0] = 1;
  }

  void Reset1D(index_type length, index_type offset = 0) {
    Reset();
    shape_[0] = length;
    offset_ = offset;
  }

  void Configure(index_type rank, const std::array<index_type, Rank>& shape,
                 const std::array<std::ptrdiff_t, Rank>& strides,
                 index_type offset = 0) {
    if (rank == 0 || rank > Rank) {
      throw std::invalid_argument("View::Configure received invalid rank");
    }
    rank_ = rank;
    shape_ = shape;
    strides_ = strides;
    offset_ = offset;
  }

  index_type rank() const { return rank_; }
  index_type offset() const { return offset_; }
  const std::array<index_type, Rank>& shape() const { return shape_; }
  const std::array<std::ptrdiff_t, Rank>& strides() const { return strides_; }

  index_type TotalSize() const {
    if (rank_ == 0) {
      return 0;
    }
    index_type total = 1;
    for (index_type dim = 0; dim < rank_; ++dim) {
      total *= shape_[dim];
    }
    return total;
  }

  template <typename... Indices>
  index_type LinearIndex(Indices... indices) const {
    static_assert(sizeof...(Indices) <= Rank, "View::LinearIndex too many indices");
    const index_type idxs[] = {static_cast<index_type>(indices)...};
    const std::size_t provided = sizeof...(Indices);
    if (provided != rank_) {
      throw std::invalid_argument("View::LinearIndex index rank mismatch");
    }
    index_type idx = offset_;
    for (std::size_t dim = 0; dim < provided; ++dim) {
      if (idxs[dim] >= shape_[dim]) {
        throw std::out_of_range("View::LinearIndex index out of bounds");
      }
      idx += idxs[dim] * static_cast<index_type>(strides_[dim]);
    }
    return idx;
  }

  index_type LinearIndex1D(index_type index) const {
    if (rank_ != 1) {
      throw std::invalid_argument("View::LinearIndex1D requires rank 1 view");
    }
    if (index >= shape_[0]) {
      throw std::out_of_range("View::LinearIndex1D index out of bounds");
    }
    return offset_ + index * static_cast<index_type>(strides_[0]);
  }

 private:
  index_type rank_;
  index_type offset_;
  std::array<index_type, Rank> shape_;
  std::array<std::ptrdiff_t, Rank> strides_;
};

template <typename T>
class StreamArray {
 public:
  enum class DataStatus { empty, shallow, allocated };
  static constexpr std::size_t kMaxRank = 6;
  using view_type = View<kMaxRank>;

  StreamArray()
      : pdata_(nullptr),
        size_(0),
        pos_(0),
        state_(DataStatus::empty),
        view_() {}

  explicit StreamArray(std::size_t size)
      : StreamArray() {
    size_ = size;
    AllocateData(true);
  }

  ~StreamArray() { DeleteStreamArray(); }

  StreamArray(const StreamArray& src)
      : StreamArray() {
    AssignFrom(src);
  }

  StreamArray& operator=(const StreamArray& src) {
    if (this != &src) {
      AssignFrom(src);
    }
    return *this;
  }

  StreamArray(StreamArray&& src) noexcept
      : pdata_(src.pdata_),
        size_(src.size_),
        pos_(src.pos_),
        state_(src.state_),
        view_(src.view_) {
    src.pdata_ = nullptr;
    src.size_ = 0;
    src.pos_ = 0;
    src.state_ = DataStatus::empty;
    src.view_.Reset();
  }

  StreamArray& operator=(StreamArray&& src) noexcept {
    if (this != &src) {
      DeleteStreamArray();
      pdata_ = src.pdata_;
      size_ = src.size_;
      pos_ = src.pos_;
      state_ = src.state_;
      view_ = src.view_;
      src.pdata_ = nullptr;
      src.size_ = 0;
      src.pos_ = 0;
      src.state_ = DataStatus::empty;
      src.view_.Reset();
    }
    return *this;
  }

  std::size_t size() const { return size_; }
  std::size_t capacity() const { return size_; }
  bool empty() const { return size_ == 0; }
  DataStatus state() const { return state_; }
  view_type& view() { return view_; }
  const view_type& view() const { return view_; }

  T* data() { return pdata_; }
  const T* data() const { return pdata_; }

  T& operator[](std::size_t index) {
    return pdata_[view_.LinearIndex1D(index)];
  }

  const T& operator[](std::size_t index) const {
    return pdata_[view_.LinearIndex1D(index)];
  }

  template <typename... Indices>
  T& operator()(Indices... indices) {
    return pdata_[view_.LinearIndex(indices...)];
  }

  template <typename... Indices>
  const T& operator()(Indices... indices) const {
    return pdata_[view_.LinearIndex(indices...)];
  }

  void Resize(std::size_t new_size) {
    if (state_ == DataStatus::shallow) {
      throw std::runtime_error("StreamArray::Resize cannot resize shallow data");
    }
    if (new_size == size_) {
      return;
    }
    StreamArray tmp(new_size);
    const std::size_t copy_size = std::min(size_, new_size);
    for (std::size_t i = 0; i < copy_size; ++i) {
      tmp.pdata_[i] = pdata_[i];
    }
    *this = std::move(tmp);
  }

  void ResetShallow(T* data, std::size_t size) {
    ReleaseOwned();
    pdata_ = data;
    size_ = size;
    pos_ = 0;
    state_ = (data != nullptr && size != 0) ? DataStatus::shallow : DataStatus::empty;
    view_.Reset1D(size_);
  }

  void DeleteStreamArray() {
    ReleaseOwned();
    size_ = 0;
    pos_ = 0;
    view_.Reset();
  }

 private:
  void AssignFrom(const StreamArray& src) {
    if (src.state_ == DataStatus::allocated) {
      if (state_ != DataStatus::allocated || size_ != src.size_ || pdata_ == nullptr) {
        ReleaseOwned();
        size_ = src.size_;
        if (size_ > 0) {
          pdata_ = new T[size_];
        } else {
          pdata_ = nullptr;
        }
      } else {
        size_ = src.size_;
      }
      state_ = (size_ > 0) ? DataStatus::allocated : DataStatus::empty;
      if (state_ == DataStatus::allocated) {
        std::copy(src.pdata_, src.pdata_ + size_, pdata_);
      }
    } else {
      ReleaseOwned();
      pdata_ = src.pdata_;
      size_ = src.size_;
      state_ = src.state_;
    }
    pos_ = src.pos_;
    view_ = src.view_;
  }

  void AllocateData(bool reset_view) {
    ReleaseOwned();
    if (size_ == 0) {
      if (reset_view) {
        view_.Reset1D(0);
      }
      return;
    }
    pdata_ = new T[size_];
    state_ = DataStatus::allocated;
    pos_ = 0;
    if (reset_view) {
      view_.Reset1D(size_);
    }
  }

  void ReleaseOwned() noexcept {
    if (state_ == DataStatus::allocated && pdata_ != nullptr) {
      delete[] pdata_;
    }
    pdata_ = nullptr;
    state_ = DataStatus::empty;
  }

  T* pdata_;
  std::size_t size_;
  std::size_t pos_;
  DataStatus state_;
  view_type view_;
};

#endif  // STREAM_ARRAY_HPP_
