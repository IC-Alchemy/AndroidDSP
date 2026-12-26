#include <rpdsp_android/midi_router.h>

#include <cstdio>
#include <cstdlib>

using namespace rpdsp_android;

namespace {
void check(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}
}  // namespace

int main() {
  MidiRouter router;
  MidiEvent event{};
  check(router.transport() == MidiTransport::None, "starts with no observed transport");
  check(!router.sendMidi(nullptr, 1, 1), "null input rejected");
  const std::uint8_t partial[] = {0x92, 60};
  check(router.sendMidi(partial, 2, 1) && router.size() == 0, "buffer incomplete message");
  const std::uint8_t continuation[] = {0xf8, 127, 60, 0};
  check(router.sendMidi(continuation, 4, 2), "complete interrupted message then running status");
  check(router.transport() == MidiTransport::Midi1, "observed MIDI bytes");
  check(router.pop(event) && event.status == 0xf8, "clock bypasses running status");
  check(router.pop(event) && event.status == 0x90 && event.channel == 2 && event.group == 0 &&
            event.data1 == 60 && event.data2 == 127 && event.value == 1 && event.block == 2,
        "event takes timestamp of last byte");
  check(router.pop(event) && event.status == 0x80 && event.data1 == 60 && event.value == 0,
        "zero-velocity MIDI 1 note-on releases note");

  const std::uint8_t controls[] = {0xc4, 1, 7, 0xd4, 127, 0xb4, 123, 0, 0xe4, 127, 127};
  check(router.sendMidi(controls, sizeof controls, 3), "channel voice messages");
  check(router.pop(event) && event.status == 0xc0 && event.data1 == 1, "program change");
  check(router.pop(event) && event.status == 0xc0 && event.data1 == 7, "single-byte running status");
  check(router.pop(event) && event.status == 0xd0 && event.value == 1, "channel pressure");
  check(router.pop(event) && event.status == 0xb0 && event.data1 == 123, "all notes off");
  check(router.pop(event) && event.status == 0xe0 && event.value == 1, "14-bit pitch bend");

  const std::uint8_t system[] = {0xf0, 1, 0xfa, 3, 0xf7, 0xf2, 3, 2};
  check(router.sendMidi(system, sizeof system, 4), "system messages");
  check(router.pop(event) && event.status == 0xfa, "realtime survives SysEx");
  check(router.pop(event) && event.status == 0xf2 && event.data1 == 3 && event.data2 == 2,
        "song position");
  check(!router.sendMidi(continuation + 1, 3, 4) && router.size() == 0, "system cancels running status");

  check(router.sendMidi(partial, 2, 5), "pending partial note");
  router.clear();
  check(router.transport() == MidiTransport::None && !router.sendMidi(continuation + 1, 1, 6),
        "clear forgets transport and incomplete messages");
  const std::uint8_t note[] = {0x80, 60, 100};
  for (int i = 0; i < 256; ++i) check(router.sendMidi(note, 3, 7), "fill MIDI FIFO");
  check(!router.sendMidi(note, 3, 8), "overflow reported");
  check(router.takeOverflow() && !router.takeOverflow(), "audio sees overflow once");
  check(router.pop(event) && event.block == 7 && router.sendMidi(note, 3, 9), "recover from overflow");
}
