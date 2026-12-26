#include "../../src/graph.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace rpdsp_android;

namespace {
void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

float render(ExampleGraph& graph, int channels) {
    // Cross both the scratch buffer size and the SIMD tail.
    constexpr int frames = 513;
    std::array<float, 2 * frames + 1> output;
    output.fill(42.0f);
    graph.process(output.data(), frames);
    check(output[frames * channels] == 42.0f, "write within channel bounds");
    float peak = 0;
    for (int i = 0; i < frames * channels; i += channels) {
        check(std::isfinite(output[i]), "finite oscillator output");
        if (channels == 2) check(output[i] == output[i + 1], "duplicate mono into stereo");
        peak = std::max(peak, std::abs(output[i]));
    }
    return peak;
}
}  // namespace

int main() {
    ExampleGraph graph;
    for (const int channels : {1, 2}) {
        graph.prepare({48000, channels, 192});
        check(render(graph, channels) == 0, "start silent");
        MidiEvent note{};
        note.status = 0x90;
        note.data1 = 69;
        note.value = 1;
        graph.onMidi(note);
        graph.setParam(0, 14000);
        check(render(graph, channels) > 0.08f, "note reaches output");
        note.status = 0x80;
        note.channel = 1;
        graph.onMidi(note);
        check(render(graph, channels) > 0.08f, "ignore release on other channel");
        graph.setParam(0, 80);
        render(graph, channels);
        check(render(graph, channels) < 0.07f, "low cutoff attenuates note");
        note.channel = 0;
        graph.onMidi(note);
        for (int i = 0; i < 5; ++i) render(graph, channels);
        check(render(graph, channels) < 1e-6f, "release returns to silence");
        note.status = 0x90;
        graph.onMidi(note);
        render(graph, channels);
        graph.prepare({44100, channels, 256});
        check(render(graph, channels) == 0, "route reset clears held notes");
    }
}
