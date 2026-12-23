#include "PauseSwitch.h"

#include <atomic>

namespace agent {
namespace {

std::atomic<bool> g_paused{false};

}  // namespace

void SetPaused(bool paused) {
    g_paused = paused;
}

bool IsPaused() {
    return g_paused;
}

}  // namespace agent
