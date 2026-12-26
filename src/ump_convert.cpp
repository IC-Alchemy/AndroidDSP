#include <rpdsp_android/midi_router.h>

namespace rpdsp_android {
namespace {

// Even reserved message types have a packet width. Consume the entire packet
// so payload words never become spurious status words.
constexpr std::uint8_t packetWords[16] = {1, 1, 1, 2, 2, 4, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4};

MidiEvent channelVoice2(std::uint32_t header, std::uint32_t data, std::uint64_t block) noexcept {
  MidiEvent event{};
  event.block = block;
  event.group = (header >> 24) & 0x0f;
  event.channel = (header >> 16) & 0x0f;
  event.status = (header >> 16) & 0xf0;
  event.data1 = (header >> 8) & 0x7f;
  event.data2 = data >> 25;
  event.value = static_cast<float>(data) / 4294967295.0f;
  switch (event.status) {
    case 0x80:
    case 0x90:
      // MIDI 2 note-on never means note-off. Preserve a nonzero trigger
      // even at the floor of the MIDI 1 velocity range.
      event.value = static_cast<float>(data >> 16) / 65535.0f;
      if (event.status == 0x90 && event.data2 == 0) {
        event.data2 = 1;
        if (event.value == 0) event.value = 1.0f / 65535.0f;
      }
      break;
    case 0xc0:
      event.data1 = (data >> 24) & 0x7f;
      event.data2 = 0;
      event.value = event.data1 / 127.0f;
      break;
    case 0xd0:
      event.data1 = event.data2;
      event.data2 = 0;
      break;
    case 0xe0:
      event.data1 = (data >> 18) & 0x7f;
      break;
  }
  return event;
}

}  // namespace

bool MidiRouter::sendUmp(const std::uint32_t* words, std::size_t count,
                         std::uint64_t block) noexcept {
  if (!words || count == 0) return false;
  bool ok = true;
  while (count > 0) {
    const auto header = words[0];
    const auto type = header >> 28;
    const auto width = packetWords[type];
    if (count < width) return false;

    const auto status = static_cast<std::uint8_t>(header >> 16);
    if (type == 1 || type == 2) {
      const bool valid = type == 1 ? status >= 0xf0 : status >= 0x80 && status < 0xf0;
      const auto first = static_cast<std::uint8_t>(header >> 8);
      const auto second = static_cast<std::uint8_t>(header);
      const auto group = static_cast<std::uint8_t>((header >> 24) & 0x0f);
      if (!valid || !pushMidi1(status, first, second, group, block)) ok = false;
    } else if (type == 4 && status >= 0x80 && status < 0xf0) {
      if ((header & 0x8000) != 0 || !enqueue(channelVoice2(header, words[1], block))) {
        ok = false;
      }
    }
    words += width;
    count -= width;
  }
  if (ok) observe(MidiTransport::Ump);
  return ok;
}

}  // namespace rpdsp_android
