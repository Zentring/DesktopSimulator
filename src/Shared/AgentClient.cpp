#include "AgentClient.h"

#include <winhttp.h>

#include <memory>

#include "AgentDiagnosis.h"
#include "AgentProtocol.h"

namespace agent_client {
namespace {

constexpr wchar_t kUserAgent[] = L"sessionctl";
constexpr wchar_t kLoopbackHost[] = L"127.0.0.1";
constexpr DWORD kStatusOk = 200;

std::string g_clientName;

struct CloseWinHttpHandle {
    void operator()(HINTERNET handle) const { WinHttpCloseHandle(handle); }
};
using ScopedHandle = std::unique_ptr<std::remove_pointer_t<HINTERNET>, CloseWinHttpHandle>;

std::wstring ToWide(std::string_view text) {
    if (text.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    return wide;
}

bool ReadResponseBody(HINTERNET request, std::vector<char>& body) {
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request, &available)) {
            return false;
        }
        if (available == 0) {
            return true;
        }
        const std::size_t offset = body.size();
        body.resize(offset + available);
        DWORD read = 0;
        if (!WinHttpReadData(request, body.data() + offset, available, &read)) {
            return false;
        }
        body.resize(offset + read);
    }
}

bool QueryStatus(HINTERNET request, DWORD& status) {
    DWORD size = sizeof(status);
    return WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                               &status, &size, WINHTTP_NO_HEADER_INDEX) != FALSE;
}

}  // namespace

void SetClientName(std::string_view name) {
    g_clientName.assign(name);
}

bool SendAgentRequest(const AgentEndpoint& endpoint, const wchar_t* method, const std::wstring& pathAndQuery,
                      std::string_view body, AgentReply& reply, std::string& errorMessage) {
    const ScopedHandle session(WinHttpOpen(kUserAgent, WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME,
                                           WINHTTP_NO_PROXY_BYPASS, 0));
    const ScopedHandle connection(session ? WinHttpConnect(session.get(), kLoopbackHost, endpoint.port, 0) : nullptr);
    const ScopedHandle request(connection ? WinHttpOpenRequest(connection.get(), method, pathAndQuery.c_str(), nullptr,
                                                               WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0)
                                          : nullptr);
    if (!request) {
        errorMessage = "cannot create the HTTP request";
        return false;
    }

    std::wstring header = std::wstring(ToWide(agent_protocol::kAuthorizationHeader)) + L": " +
                          ToWide(agent_protocol::kBearerPrefix) + ToWide(endpoint.token);
    if (!g_clientName.empty()) {
        header += L"\r\n" + ToWide(agent_protocol::kClientHeader) + L": " + ToWide(g_clientName);
    }
    const DWORD bodySize = static_cast<DWORD>(body.size());
    void* bodyData = body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data());
    const bool sent = WinHttpSendRequest(request.get(), header.c_str(), static_cast<DWORD>(header.size()), bodyData, bodySize,
                                         bodySize, 0) &&
                      WinHttpReceiveResponse(request.get(), nullptr);
    if (!sent) {
        errorMessage = "agent is not reachable";
        return false;
    }
    if (!QueryStatus(request.get(), reply.status) || !ReadResponseBody(request.get(), reply.body)) {
        errorMessage = "cannot read the agent response";
        return false;
    }
    return true;
}

bool CallAgent(const wchar_t* method, const std::wstring& pathAndQuery, std::string_view body, AgentReply& reply,
               std::string& errorMessage) {
    AgentEndpoint endpoint;
    if (!LoadAgentEndpoint(endpoint, errorMessage) ||
        !SendAgentRequest(endpoint, method, pathAndQuery, body, reply, errorMessage)) {
        // 找不到設定檔或連不上，都是代理程式沒在跑；原因交給診斷說明，讓呼叫端拿到的是可執行的指示
        errorMessage = DescribeAgentUnavailable(errorMessage);
        return false;
    }
    if (reply.status != kStatusOk) {
        errorMessage.assign(reply.body.begin(), reply.body.end());
        return false;
    }
    return true;
}

bool ProbeAgent(AgentReply& reply) {
    AgentEndpoint endpoint;
    std::string ignoredReason;
    return LoadAgentEndpoint(endpoint, ignoredReason) &&
           SendAgentRequest(endpoint, L"GET", ToWide(agent_protocol::kHealthPath), {}, reply, ignoredReason) && reply.status == kStatusOk;
}

}  // namespace agent_client
