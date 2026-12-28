#include "UpdateCheck.h"

#include <winhttp.h>

#include <array>
#include <cwchar>
#include <mutex>
#include <string_view>
#include <thread>

#include "AppConstants.h"
#include "ErrorText.h"

namespace simulator {

struct UpdateChecker::Shared {
    mutable std::mutex lock;
    UpdateState latest;
};

namespace {

struct CloseWinHttpHandle {
    void operator()(HINTERNET handle) const { WinHttpCloseHandle(handle); }
};
using ScopedHandle = std::unique_ptr<std::remove_pointer_t<HINTERNET>, CloseWinHttpHandle>;

std::optional<std::wstring> ReportFailure(const wchar_t* operation) {
    TraceFailure(operation, LastErrorAsHResult());
    return std::nullopt;
}

// releases/latest 會轉址到 releases/tag/v1.2.3，讀轉址目標就知道版本，不必呼叫有次數限制的 API 再解 JSON
std::optional<std::wstring> ReadRedirectTarget(HINTERNET request) {
    std::array<wchar_t, kRedirectTargetCapacity> target{};
    DWORD size = static_cast<DWORD>(sizeof(target));
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, target.data(), &size,
                             WINHTTP_NO_HEADER_INDEX)) {
        return ReportFailure(L"WinHttpQueryHeaders(Location)");
    }
    return std::wstring(target.data());
}

std::optional<std::wstring> ParseTagVersion(const std::wstring& releaseUrl) {
    constexpr std::wstring_view kTagMarker = L"/releases/tag/v";
    const std::size_t marker = releaseUrl.find(kTagMarker);
    if (marker == std::wstring::npos) {
        return std::nullopt;
    }
    return releaseUrl.substr(marker + kTagMarker.size());
}

std::optional<std::array<unsigned, 3>> ParseVersionParts(const std::wstring& version) {
    std::array<unsigned, 3> parts{};
    if (swscanf_s(version.c_str(), L"%u.%u.%u", &parts[0], &parts[1], &parts[2]) != static_cast<int>(parts.size())) {
        return std::nullopt;
    }
    return parts;
}

}  // namespace

std::optional<std::wstring> FetchLatestVersion() {
    const ScopedHandle session(WinHttpOpen(kUpdateUserAgent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                           WINHTTP_NO_PROXY_BYPASS, 0));
    const ScopedHandle connection(
        session ? WinHttpConnect(session.get(), kReleasesHost, INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr);
    const ScopedHandle request(connection
                                   ? WinHttpOpenRequest(connection.get(), L"HEAD", kLatestReleasePath, nullptr,
                                                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                                   : nullptr);
    if (!request) {
        return ReportFailure(L"WinHttpOpenRequest(update)");
    }
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy))) {
        return ReportFailure(L"WinHttpSetOption(redirect)");
    }
    if (!WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.get(), nullptr)) {
        return ReportFailure(L"WinHttpSendRequest(update)");
    }
    const std::optional<std::wstring> target = ReadRedirectTarget(request.get());
    return target ? ParseTagVersion(*target) : std::nullopt;
}

bool IsNewerVersion(const std::wstring& candidate, const std::wstring& current) {
    const auto candidateParts = ParseVersionParts(candidate);
    const auto currentParts = ParseVersionParts(current);
    return candidateParts && currentParts && *candidateParts > *currentParts;
}

void UpdateChecker::Check(HWND notifyWindow, UINT notifyMessage) {
    if (!m_shared) {
        m_shared = std::make_shared<Shared>();
    }
    {
        const std::lock_guard<std::mutex> guard(m_shared->lock);
        if (m_shared->latest.status == UpdateStatus::Checking) {
            return;
        }
        m_shared->latest = UpdateState{UpdateStatus::Checking, {}};
    }
    // 不 join：關閉模擬器時不該等網路逾時；執行緒握有自己的 shared_ptr
    std::thread([shared = m_shared, notifyWindow, notifyMessage] {
        const std::optional<std::wstring> version = FetchLatestVersion();
        {
            const std::lock_guard<std::mutex> guard(shared->lock);
            shared->latest = version ? UpdateState{UpdateStatus::Checked, *version} : UpdateState{UpdateStatus::Failed, {}};
        }
        if (!PostMessageW(notifyWindow, notifyMessage, 0, 0)) {
            TraceFailure(L"PostMessage(update)", LastErrorAsHResult());
        }
    }).detach();
}

UpdateState UpdateChecker::Latest() const {
    if (!m_shared) {
        return UpdateState{};
    }
    const std::lock_guard<std::mutex> guard(m_shared->lock);
    return m_shared->latest;
}

}  // namespace simulator
