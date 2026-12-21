#include "SessionGuard.h"

#include <windows.h>
#include <wtsapi32.h>

#include <memory>
#include <string>

#include "ErrorText.h"

namespace session_guard {
namespace {

struct FreeWtsMemory {
    void operator()(void* memory) const { WTSFreeMemory(memory); }
};
using WtsBuffer = std::unique_ptr<void, FreeWtsMemory>;

bool QueryOwnSession(WTS_INFO_CLASS informationClass, WtsBuffer& buffer) {
    LPWSTR raw = nullptr;
    DWORD size = 0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, informationClass, &raw, &size)) {
        simulator::TraceFailure(L"WTSQuerySessionInformation", simulator::LastErrorAsHResult());
        return false;
    }
    buffer.reset(raw);
    return true;
}

bool IsRdpProtocol() {
    WtsBuffer buffer;
    if (!QueryOwnSession(WTSClientProtocolType, buffer)) {
        return false;
    }
    return *static_cast<USHORT*>(buffer.get()) == WTS_PROTOCOL_TYPE_RDP;
}

std::wstring ClientName() {
    WtsBuffer buffer;
    return QueryOwnSession(WTSClientName, buffer) ? std::wstring(static_cast<const wchar_t*>(buffer.get())) : std::wstring{};
}

std::wstring LocalComputerName() {
    wchar_t name[MAX_COMPUTERNAME_LENGTH + 1] = {};
    DWORD length = ARRAYSIZE(name);
    if (!GetComputerNameW(name, &length)) {
        simulator::TraceFailure(L"GetComputerName", simulator::LastErrorAsHResult());
        return {};
    }
    return std::wstring(name, length);
}

bool EqualsIgnoringCase(const std::wstring& left, const std::wstring& right) {
    return CompareStringOrdinal(left.c_str(), static_cast<int>(left.size()), right.c_str(), static_cast<int>(right.size()), TRUE) ==
           CSTR_EQUAL;
}

}  // namespace

bool IsRunningInChildSession() {
    const std::wstring client = ClientName();
    const std::wstring local = LocalComputerName();
    // 任何一個查不到都視為不是：寧可不啟動，也不能在不確定的 session 裡開放操作
    return IsRdpProtocol() && !client.empty() && !local.empty() && EqualsIgnoringCase(client, local);
}

}  // namespace session_guard
