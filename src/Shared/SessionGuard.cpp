#include "SessionGuard.h"

#include <windows.h>
#include <wtsapi32.h>

#include <climits>
#include <memory>
#include <string>

#include "ErrorText.h"

namespace session_guard {
namespace {

struct FreeWtsMemory {
    void operator()(void* memory) const { WTSFreeMemory(memory); }
};
using WtsBuffer = std::unique_ptr<void, FreeWtsMemory>;

bool QuerySession(DWORD sessionId, WTS_INFO_CLASS informationClass, WtsBuffer& buffer) {
    LPWSTR raw = nullptr;
    DWORD size = 0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, sessionId, informationClass, &raw, &size)) {
        simulator::TraceFailure(L"WTSQuerySessionInformation", simulator::LastErrorAsHResult());
        return false;
    }
    buffer.reset(raw);
    return true;
}

bool IsRdpProtocol(DWORD sessionId) {
    WtsBuffer buffer;
    if (!QuerySession(sessionId, WTSClientProtocolType, buffer)) {
        return false;
    }
    return *static_cast<USHORT*>(buffer.get()) == WTS_PROTOCOL_TYPE_RDP;
}

std::wstring QueryString(DWORD sessionId, WTS_INFO_CLASS informationClass) {
    WtsBuffer buffer;
    return QuerySession(sessionId, informationClass, buffer) ? std::wstring(static_cast<const wchar_t*>(buffer.get())) : std::wstring{};
}

// 登入距今幾秒；查不到時回傳最大值，讓呼叫端不把它當成「剛登入」
ULONGLONG SecondsSinceLogon(DWORD sessionId) {
    WtsBuffer buffer;
    if (!QuerySession(sessionId, WTSSessionInfo, buffer)) {
        return ULLONG_MAX;
    }
    const auto* info = static_cast<const WTSINFOW*>(static_cast<const void*>(buffer.get()));
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER current{};
    current.LowPart = now.dwLowDateTime;
    current.HighPart = now.dwHighDateTime;
    const ULONGLONG logon = static_cast<ULONGLONG>(info->LogonTime.QuadPart);
    constexpr ULONGLONG kTicksPerSecond = 10000000ULL;
    return logon == 0 || logon > current.QuadPart ? ULLONG_MAX : (current.QuadPart - logon) / kTicksPerSecond;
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

// 任何一個查不到都視為不是：寧可不啟動，也不能在不確定的 session 裡開放操作
bool IsChildSession(DWORD sessionId) {
    const std::wstring client = QueryString(sessionId, WTSClientName);
    const std::wstring local = LocalComputerName();
    return IsRdpProtocol(sessionId) && !client.empty() && !local.empty() && EqualsIgnoringCase(client, local);
}

}  // namespace

bool IsRunningInChildSession() {
    DWORD ownSession = 0;
    return ProcessIdToSessionId(GetCurrentProcessId(), &ownSession) && IsChildSession(ownSession);
}

std::optional<ChildSessionInfo> FindChildSession() {
    PWTS_SESSION_INFOW sessions = nullptr;
    DWORD count = 0;
    if (!WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &sessions, &count)) {
        simulator::TraceFailure(L"WTSEnumerateSessions", simulator::LastErrorAsHResult());
        return std::nullopt;
    }
    const std::unique_ptr<WTS_SESSION_INFOW, FreeWtsMemory> guard(sessions);
    for (DWORD index = 0; index < count; ++index) {
        const DWORD sessionId = sessions[index].SessionId;
        if (!IsChildSession(sessionId)) {
            continue;
        }
        const bool signedIn = !QueryString(sessionId, WTSUserName).empty();
        return ChildSessionInfo{sessionId, sessions[index].State, signedIn, signedIn ? SecondsSinceLogon(sessionId) : ULLONG_MAX};
    }
    return std::nullopt;
}

HRESULT LogoffSession(DWORD sessionId) {
    if (!WTSLogoffSession(WTS_CURRENT_SERVER_HANDLE, sessionId, FALSE)) {
        return simulator::Traced(simulator::LastErrorAsHResult(), L"WTSLogoffSession");
    }
    return S_OK;
}

}  // namespace session_guard
