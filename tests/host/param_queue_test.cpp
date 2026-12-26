#include <rpdsp_android/param_queue.h>

#include <cstdio>
#include <cstdlib>
#include <thread>

using rpdsp_android::ParamQueue;

namespace {
void check(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
  }
}
}  // namespace

int main() {
  ParamQueue<int, 3> queue;
  int item = -1;
  check(!queue.pop(item) && item == -1, "empty pop leaves output untouched");
  check(queue.push(1) && queue.push(2) && queue.push(3), "capacity is usable");
  check(!queue.push(4) && queue.size() == 3, "overflow rejects newest item");
  check(queue.pop(item) && item == 1, "oldest item survives overflow");
  check(queue.push(4) && queue.size() == 3, "ring wraps");
  for (int expected = 2; expected <= 4; ++expected) {
    check(queue.pop(item) && item == expected, "FIFO order across wrap");
  }
  check(queue.push(5), "reuse empty queue");
  queue.clear();
  check(queue.size() == 0 && !queue.pop(item), "reset discards pending items");

  constexpr int count = 100000;
  std::thread producer([&] {
    for (int i = 0; i < count; ++i) {
      while (!queue.push(i)) std::this_thread::yield();
    }
  });
  for (int i = 0; i < count; ++i) {
    while (!queue.pop(item)) std::this_thread::yield();
    check(item == i, "concurrent consumer sees every item in order");
  }
  producer.join();
  check(queue.size() == 0, "concurrent drain");
}
