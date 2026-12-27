#include <rpdsp_android/midi_router.h>

#include <cstdio>
#include <cstdlib>
#include <iterator>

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
  const std::uint32_t note[] = {0x43953c00, 0x80001234};
  check(!router.sendUmp(nullptr, 2, 4) && !router.sendUmp(note, 1, 4), "reject truncated packet");
  check(router.transport() == MidiTransport::None && router.size() == 0, "no phantom capability");
  check(router.sendUmp(note, 2, 5) && router.transport() == MidiTransport::Ump, "observed UMP");
  check(router.pop(event) && event.block == 5 && event.status == 0x90 && event.data1 == 60 &&
            event.channel == 5 && event.group == 3 && event.data2 == 64 &&
            event.value == 32768.0f / 65535.0f,
        "MIDI 2 note velocity excludes attribute data");

  const std::uint32_t mixed[] = {
      0x50000000, 0x20903c7f, 0x20903c7f, 0x20903c7f,  // skip data packet
      0x21943c00, 0x11f80000, 0x41943d00, 0x00010000, 0x41843d00, 0xffff0000};
  check(router.sendUmp(mixed, std::size(mixed), 6) && router.size() == 4, "mixed packet widths");
  check(router.pop(event) && event.status == 0x80 && event.group == 1 && event.channel == 4,
        "UMP carrying MIDI 1 follows MIDI 1 velocity rules");
  check(router.pop(event) && event.status == 0xf8 && event.group == 1, "UMP system message");
  check(router.pop(event) && event.status == 0x90 && event.data2 == 1 && event.value == 1.0f / 65535.0f,
        "quiet MIDI 2 note keeps 16-bit velocity");
  check(router.pop(event) && event.status == 0x80 && event.value == 1, "release velocity");

  const std::uint32_t controls[] = {
      0x40b27400, 0x80000000, 0x40c20001, 0x47000403, 0x40d20000, 0xffffffff, 0x40e20000, 0x80000000};
  check(router.sendUmp(controls, std::size(controls), 7), "MIDI 2 controls");
  check(router.pop(event) && event.data1 == 116 && event.data2 == 64 && event.value == 0.5f,
        "controller normalization");
  check(router.pop(event) && event.data1 == 71 && event.data2 == 0, "program from second word");
  check(router.pop(event) && event.data1 == 127 && event.value == 1, "pressure");
  check(router.pop(event) && event.data1 == 0 && event.data2 == 64, "pitch center");

  const std::uint32_t invalid[] = {0x20f80000, 0x4090ff00, 0xffffffff};
  check(!router.sendUmp(invalid, 3, 8) && router.size() == 0, "invalid status or key");
  const std::uint8_t bytes[] = {0x90, 60, 1};
  check(router.sendMidi(bytes, 3, 9) && router.transport() == MidiTransport::Both,
        "report both observed transports");
}
