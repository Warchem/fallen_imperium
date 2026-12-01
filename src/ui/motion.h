// (0.91.8, Step 4 part 2) Options > Motion: Full / Reduced (setting "motion" 0 / 1), for players who prefer less movement on
// the screen. Reduced: no screen shake, the camera and the zoom go where they are going at once (no gliding), lights hold
// steady (no pulsing). The fleets still fly - they show where ships went.
#pragma once

namespace motion {
bool reduced();
void setReduced(bool on);
}  // namespace motion
