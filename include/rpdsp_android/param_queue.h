#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace rpdsp_android {

// Fixed-size single-producer, single-consumer FIFO. Serialize multiple senders
// upstream. The audio thread can snapshot size() to bound work per callback.
template <typename T, std::size_t Capacity>
class ParamQueue {
  static_assert(Capacity > 0);
  static_assert(std::is_trivially_copyable_v<T>);
  static_assert(std::atomic<std::size_t>::is_always_lock_free);

 public:
  bool push(const T& item) noexcept {
    const auto write = write_.load(std::memory_order_relaxed);
    const auto next = advance(write);
    if (next == read_.load(std::memory_order_acquire)) return false;
    items_[write] = item;
    write_.store(next, std::memory_order_release);
    return true;
  }

  bool pop(T& item) noexcept {
    const auto read = read_.load(std::memory_order_relaxed);
    if (read == write_.load(std::memory_order_acquire)) return false;
    item = items_[read];
    read_.store(advance(read), std::memory_order_release);
    return true;
  }

  std::size_t size() const noexcept {
    const auto read = read_.load(std::memory_order_acquire);
    const auto write = write_.load(std::memory_order_acquire);
    return write >= read ? write - read : items_.size() - read + write;
  }

  // Call only while both ends are idle.
  void clear() noexcept {
    read_.store(0, std::memory_order_relaxed);
    write_.store(0, std::memory_order_relaxed);
  }

 private:
  static constexpr std::size_t advance(std::size_t index) noexcept {
    return index == Capacity ? 0 : index + 1;
  }

  // Keep the producer and consumer indices apart. The spare slot
  // distinguishes a full ring from an empty ring.
  std::atomic<std::size_t> read_{0};
  std::array<T, Capacity + 1> items_{};
  std::atomic<std::size_t> write_{0};
};

}  // namespace rpdsp_android
