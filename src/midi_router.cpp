#include <rpdsp_android/midi_router.h>

namespace rpdsp_android {
namespace {

int dataLength(std::uint8_t status) noexcept {
  if (status < 0x80) return -1;
  if (status < 0xf0) {
    const auto opcode = status & 0xf0;
    return opcode == 0xc0 || opcode == 0xd0 ? 1 : 2;
  }
  switch (status) {
    case 0xf1:
    case 0xf3:
      return 1;
    case 0xf2:
      return 2;
    case 0xf6:
    case 0xf8:
    case 0xfa:
    case 0xfb:
    case 0xfc:
    case 0xfe:
    case 0xff:
      return 0;
    default:
      return -1;
  }
}

}  // namespace

void MidiRouter::clear() noexcept {
  events_.clear();
  overflow_.store(false, std::memory_order_relaxed);
  transport_.store(MidiTransport::None, std::memory_order_relaxed);
  status_ = 0;
  haveFirst_ = false;
}

bool MidiRouter::enqueue(const MidiEvent& event) noexcept {
  if (events_.push(event)) return true;
  overflow_.store(true, std::memory_order_release);
  return false;
}

bool MidiRouter::pushMidi1(std::uint8_t status, std::uint8_t first, std::uint8_t second,
                           std::uint8_t group, std::uint64_t block) noexcept {
  const int length = dataLength(status);
  if (length < 0 || first > 127 || second > 127) return false;
  if (length < 2) second = 0;
  if (length == 0) first = 0;

  MidiEvent event{};
  event.block = block;
  event.group = group;
  event.status = status;
  event.data1 = first;
  event.data2 = second;
  if (status < 0xf0) {
    event.channel = status & 0x0f;
    event.status = status & 0xf0;
    if (event.status == 0x90 && second == 0) event.status = 0x80;
    event.value = (length == 1 ? first : second) / 127.0f;
    if (event.status == 0xe0) event.value = (first | (second << 7)) / 16383.0f;
  }
  return enqueue(event);
}

bool MidiRouter::sendMidi(const std::uint8_t* bytes, std::size_t count,
                          std::uint64_t block) noexcept {
  if (!bytes || count == 0) return false;
  bool ok = true;
  for (std::size_t i = 0; i < count; ++i) {
    const auto byte = bytes[i];
    // Real-time messages can interrupt any message, even a SysEx transfer.
    if (byte >= 0xf8) {
      if (!pushMidi1(byte, 0, 0, 0, block)) ok = false;
    } else if (byte >= 0x80) {
      haveFirst_ = false;
      status_ = byte;
      if (byte == 0xf7) {
        status_ = 0;
      } else if (byte >= 0xf4) {
        if (!pushMidi1(byte, 0, 0, 0, block)) ok = false;
        status_ = 0;
      }
    } else if (status_ == 0) {
      ok = false;
    } else if (status_ != 0xf0) {
      if (!haveFirst_ && dataLength(status_) == 2) {
        first_ = byte;
        haveFirst_ = true;
        continue;
      }
      if (!pushMidi1(status_, haveFirst_ ? first_ : byte, haveFirst_ ? byte : 0, 0, block)) {
        ok = false;
      }
      haveFirst_ = false;
      // Only channel voice messages have running status.
      if (status_ >= 0xf0) status_ = 0;
    }
  }
  if (ok) observe(MidiTransport::Midi1);
  return ok;
}

}  // namespace rpdsp_android
