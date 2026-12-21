#include "ActivityTracker.h"

#include <windows.h>

#include <mutex>

namespace agent {
namespace {

std::mutex g_lock;
std::string g_lastClient;
ULONGLONG g_lastTick = 0;
bool g_hasActivity = false;

}  // namespace

void RecordActivity(const std::string& client) {
    const std::lock_guard<std::mutex> guard(g_lock);
    g_lastClient = client;
    g_lastTick = GetTickCount64();
    g_hasActivity = true;
}

Activity ReadActivity() {
    const std::lock_guard<std::mutex> guard(g_lock);
    if (!g_hasActivity) {
        return Activity{};
    }
    return Activity{g_lastClient, GetTickCount64() - g_lastTick};
}

}  // namespace agent
