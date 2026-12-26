#pragma once

#include <rpdsp_android/param_queue.h>

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace rpdsp_android {

// Transport observed since clear(). UMP can carry either MIDI protocol.
enum class MidiTransport : std::uint8_t { None = 0, Midi1 = 1, Ump = 2, Both = 3 };

struct MidiEvent {
  std::uint64_t block;
  std::uint8_t status;  // Channel voice opcode (0x80..0xe0) or full system status.
  std::uint8_t channel;
  std::uint8_t group;
  std::uint8_t data1;   // MIDI 1 view of the payload (e.g. key, velocity).
  std::uint8_t data2;
  float value;          // Normalized velocity, pressure, controller or pitch.
};

class MidiRouter {
 public:
  // One producer. MIDI bytes can span sends. UMP accepts complete packets
  // in host-order words. False indicates malformed input or a full queue.
  // Events accepted before a failure stay queued.
  bool sendMidi(const std::uint8_t* bytes, std::size_t count, std::uint64_t block) noexcept;
  bool sendUmp(const std::uint32_t* words, std::size_t count, std::uint64_t block) noexcept;

  // One consumer, on the audio thread.
  bool pop(MidiEvent& event) noexcept { return events_.pop(event); }
  std::size_t size() const noexcept { return events_.size(); }
  // Snapshot before size(). Issue all-notes-off after draining the snapshot
  // in case the queue dropped a release.
  bool takeOverflow() noexcept {
    return overflow_.exchange(false, std::memory_order_acquire);
  }
  MidiTransport transport() const noexcept { return transport_.load(std::memory_order_relaxed); }
  void clear() noexcept;  // Both threads must be idle.

 private:
  bool enqueue(const MidiEvent& event) noexcept;
  bool pushMidi1(std::uint8_t status, std::uint8_t first, std::uint8_t second,
                 std::uint8_t group, std::uint64_t block) noexcept;
  void observe(MidiTransport source) noexcept {
    transport_.store(static_cast<MidiTransport>(static_cast<unsigned>(transport()) |
                                                static_cast<unsigned>(source)),
                     std::memory_order_relaxed);
  }

  ParamQueue<MidiEvent, 256> events_;
  static_assert(std::atomic<bool>::is_always_lock_free);
  std::atomic<bool> overflow_{false};
  std::atomic<MidiTransport> transport_{MidiTransport::None};
  std::uint8_t status_ = 0;
  std::uint8_t first_ = 0;
  bool haveFirst_ = false;
};

}  // namespace rpdsp_android
