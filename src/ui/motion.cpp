#include "ui/motion.h"

namespace motion {
namespace {
bool g_reduced = false;
}
bool reduced() { return g_reduced; }
void setReduced(bool on) { g_reduced = on; }
}  // namespace motion
