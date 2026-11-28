#pragma once

// The menus' and Photo Travel's steps: the program's 60 a second, whatever the display's rate.
// `time` holds the display time not yet stepped (s); each call takes the whole steps due from it.
// A step is taken once three quarters of it are due, not only once all of it is: a display's
// frames come a fraction of a millisecond early or late, and when a step is due right at a
// frame (every frame at 60 Hz) taking it only when whole steps half the frames twice and the
// others not at all, the pages moving unevenly while every frame is on time. A frame up to a
// quarter of a step (4 ms) early still takes its step; at 120 Hz the step comes every other
// frame, always the same ones. At most 4 a frame: after a longer frame (a load, the window
// dragged) the rest is dropped, not caught up.

#include <algorithm>

namespace gt4r {

inline int take_sixtieths(double& time) {
    const int steps = std::clamp(int(time * 60.0 + 0.25), 0, 4);
    time = steps == 4 ? 0.0 : time - steps / 60.0;
    return steps;
}

} // namespace gt4r
