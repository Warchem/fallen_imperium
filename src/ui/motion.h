// (0.91.8, Step 4 part 2) Options > Motion: Full / Reduced (setting "motion" 0 / 1), for players who prefer less movement on
// the screen. Reduced: no screen shake, the camera and the zoom go where they are going at once (no gliding), lights hold
// steady (no pulsing). The fleets still fly - they show where ships went.
#pragma once

#include <cstdlib>

namespace motion {
bool reduced();
void setReduced(bool on);

// (0.91.11) the glow-and-light pass (battles and the map): on the PC unless TI4_NOLIGHTS=1 (test only); on the Miyoo Mini (ARM,
// drawing ~15x slower) off unless TI4_LIGHTS=1 - the handheld keeps 0.91.6's frame cost
inline bool lightsOn() {
#if defined(__arm__)
    return std::getenv("TI4_LIGHTS") != nullptr;
#else
    return std::getenv("TI4_NOLIGHTS") == nullptr;
#endif
}
}  // namespace motion
