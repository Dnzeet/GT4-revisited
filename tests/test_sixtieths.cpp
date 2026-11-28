// The menus' 60 steps a second on displays whose frames come a little early or late (src/gt4r/app/sixtieths.h). No game data.

#include "test_framework.h"

#include "gt4r/app/sixtieths.h"

#include <random>
#include <vector>

namespace {

// `frames` frames of a `hz` display whose frame times wobble by up to `wobble_ms` either way
// (each frame's start late or early, the display's pace kept); the steps each took.
std::vector<int> steps_on(double hz, double wobble_ms, int frames) {
    std::mt19937 rng(7);
    std::uniform_real_distribution<double> off(-wobble_ms / 1e3, wobble_ms / 1e3);
    std::vector<int> out;
    double time = 0, last = 0;
    for (int i = 1; i <= frames; ++i) {
        const double at = i / hz + off(rng);
        time += at - last, last = at;
        out.push_back(gt4r::take_sixtieths(time));
    }
    return out;
}

} // namespace

TEST(sixtieths_step_a_60_hz_display_once_a_frame) {
    // Frame times of 15.7 to 17.7 ms: every frame steps the pages once.
    int uneven = 0;
    for (int s : steps_on(60, 1.0, 6000)) uneven += s != 1;
    CHECK(uneven == 0);
}

TEST(sixtieths_step_other_rates_evenly) {
    // 120 Hz: every other frame, never two in a row or two missed.
    const std::vector<int> fast = steps_on(120, 1.0, 1200);
    int total = 0;
    bool even = true;
    for (size_t i = 0; i < fast.size(); ++i) {
        total += fast[i];
        if (fast[i] > 1 || (i > 0 && fast[i] == fast[i - 1])) even = false;
    }
    CHECK(even);
    CHECK(total >= 599 && total <= 601);
    // 30 Hz: two a frame.
    for (int s : steps_on(30, 1.0, 300)) CHECK(s == 2);
}

TEST(sixtieths_drop_what_a_long_frame_left) {
    // A load of half a second: four steps, the rest dropped, then one a frame again.
    double time = 0.5;
    CHECK(gt4r::take_sixtieths(time) == 4);
    CHECK(time == 0.0);
    time += 1.0 / 60;
    CHECK(gt4r::take_sixtieths(time) == 1);
}
