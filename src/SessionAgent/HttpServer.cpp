#include "HttpServer.h"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "AgentConstants.h"
#include "AgentProtocol.h"
#include "ErrorText.h"

namespace agent {
namespace {

using simulator::Traced;

constexpr std::string_view kHeaderTerminator = "\r\n\r\n";
constexpr std::string_view kLineBreak = "\r\n";
constexpr std::size_t kReceiveChunkBytes = 4096;

constexpr int kStatusBadRequest = 400;
constexpr int kStatusPayloadTooLarge = 413;

struct CloseSocket {
    void operator()(SOCKET* socketHandle) const {
        closesocket(*socketHandle);
        delete socketHandle;
    }
};
using ScopedSocket = std::unique_ptr<SOCKET, CloseSocket>;

ScopedSocket Own(SOCKET socketHandle) {
    return ScopedSocket(new SOCKET(socketHandle));
}

std::string ToLower(std::string_view text) {
    std::string lower(text);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower;
}

// 用戶端名稱會顯示在使用者的螢幕上，所以只留可見字元並限制長度，不讓控制字元或過長的字串進到畫面
std::string SanitizeClientName(std::string_view value) {
    std::string name;
    for (const char character : value) {
        if (name.size() >= agent_protocol::kClientNameMaxLength) {
            break;
        }
        if (static_cast<unsigned char>(character) >= 0x20 && character != 0x7F) {
            name.push_back(character);
        }
    }
    return name;
}

std::string_view Trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
        text.remove_suffix(1);
    }
    return text;
}

int HexValue(char digit) {
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
    if (digit >= 'A' && digit <= 'F') return digit - 'A' + 10;
    return -1;
}

std::string PercentDecode(std::string_view text) {
    std::string decoded;
    for (std::size_t index = 0; index < text.size(); ++index) {
        const bool escape = text[index] == '%' && index + 2 < text.size() && HexValue(text[index + 1]) >= 0 &&
                            HexValue(text[index + 2]) >= 0;
        if (escape) {
            decoded.push_back(static_cast<char>(HexValue(text[index + 1]) * 16 + HexValue(text[index + 2])));
            index += 2;
        } else {
            decoded.push_back(text[index]);
        }
    }
    return decoded;
}

void ParseQuery(std::string_view queryText, std::map<std::string, std::string>& query) {
    while (!queryText.empty()) {
        const std::size_t end = queryText.find('&');
        const std::string_view pair = queryText.substr(0, end);
        const std::size_t equals = pair.find('=');
        if (equals != std::string_view::npos) {
            query[PercentDecode(pair.substr(0, equals))] = PercentDecode(pair.substr(equals + 1));
        }
        if (end == std::string_view::npos) {
            return;
        }
        queryText.remove_prefix(end + 1);
    }
}

bool ParseRequestLine(std::string_view line, HttpRequest& request) {
    const std::size_t methodEnd = line.find(' ');
    const std::size_t targetEnd = line.find(' ', methodEnd + 1);
    if (methodEnd == std::string_view::npos || targetEnd == std::string_view::npos) {
        return false;
    }
    request.method = std::string(line.substr(0, methodEnd));
    const std::string_view target = line.substr(methodEnd + 1, targetEnd - methodEnd - 1);
    const std::size_t queryStart = target.find('?');
    request.path = std::string(target.substr(0, queryStart));
    if (queryStart != std::string_view::npos) {
        ParseQuery(target.substr(queryStart + 1), request.query);
    }
    return !request.method.empty() && !request.path.empty();
}

// 逐行讀標頭，只留下用得到的：Authorization、X-Client 與 Content-Length
bool ParseHeaders(std::string_view headerBlock, HttpRequest& request, std::size_t& contentLength) {
    bool first = true;
    while (!headerBlock.empty()) {
        const std::size_t end = headerBlock.find(kLineBreak);
        const std::string_view line = headerBlock.substr(0, end);
        headerBlock = end == std::string_view::npos ? std::string_view{} : headerBlock.substr(end + kLineBreak.size());
        if (first) {
            if (!ParseRequestLine(line, request)) {
                return false;
            }
            first = false;
            continue;
        }
        const std::size_t colon = line.find(':');
        if (colon == std::string_view::npos) {
            continue;
        }
        const std::string name = ToLower(Trim(line.substr(0, colon)));
        const std::string_view value = Trim(line.substr(colon + 1));
        if (name == ToLower(agent_protocol::kAuthorizationHeader)) {
            request.authorization = std::string(value);
        } else if (name == ToLower(agent_protocol::kClientHeader)) {
            request.client = SanitizeClientName(value);
        } else if (name == "content-length") {
            const auto [pointer, error] = std::from_chars(value.data(), value.data() + value.size(), contentLength);
            if (error != std::errc{}) {
                return false;
            }
        }
    }
    return !first;
}

// 收到成功就回傳 true；對方斷線、逾時或出錯回傳 false
bool ReceiveMore(SOCKET client, std::string& buffer) {
    char chunk[kReceiveChunkBytes];
    const int received = recv(client, chunk, sizeof(chunk), 0);
    if (received <= 0) {
        return false;
    }
    buffer.append(chunk, static_cast<std::size_t>(received));
    return true;
}

// 讀出整個請求。回傳 0 表示成功，否則是該回的錯誤狀態碼；連線已斷時回傳 -1，不必回應
int ReadRequest(SOCKET client, HttpRequest& request) {
    std::string buffer;
    std::size_t headerEnd = std::string::npos;
    while ((headerEnd = buffer.find(kHeaderTerminator)) == std::string::npos) {
        if (buffer.size() > kMaxHeaderBytes) {
            return kStatusPayloadTooLarge;
        }
        if (!ReceiveMore(client, buffer)) {
            return -1;
        }
    }

    std::size_t contentLength = 0;
    if (!ParseHeaders(std::string_view(buffer).substr(0, headerEnd), request, contentLength)) {
        return kStatusBadRequest;
    }
    if (contentLength > kMaxBodyBytes) {
        return kStatusPayloadTooLarge;
    }

    const std::size_t bodyStart = headerEnd + kHeaderTerminator.size();
    while (buffer.size() - bodyStart < contentLength) {
        if (!ReceiveMore(client, buffer)) {
            return -1;
        }
    }
    request.body = buffer.substr(bodyStart, contentLength);
    return 0;
}

std::string_view ReasonPhrase(int status) {
    switch (status) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 404: return "Not Found";
        case 423: return "Locked";
        case 413: return "Payload Too Large";
        default: return "Internal Server Error";
    }
}

void SendAll(SOCKET client, const char* data, std::size_t size) {
    std::size_t sent = 0;
    while (sent < size) {
        const int written = send(client, data + sent, static_cast<int>(size - sent), 0);
        if (written == SOCKET_ERROR) {
            Traced(HRESULT_FROM_WIN32(WSAGetLastError()), L"send");
            return;
        }
        sent += static_cast<std::size_t>(written);
    }
}

void SendResponse(SOCKET client, const HttpResponse& response) {
    std::string head = "HTTP/1.1 " + std::to_string(response.status) + " " + std::string(ReasonPhrase(response.status)) + "\r\n";
    head += "Content-Type: " + response.contentType + "\r\n";
    head += "Content-Length: " + std::to_string(response.body.size()) + "\r\n";
    head += "Connection: close\r\n\r\n";
    SendAll(client, head.data(), head.size());
    SendAll(client, response.body.data(), response.body.size());
}

HttpResponse ErrorOnly(int status) {
    const std::string body = std::string("{\"error\":\"") + std::string(ReasonPhrase(status)) + "\"}";
    return HttpResponse{status, agent_protocol::kJsonContentType, std::vector<char>(body.begin(), body.end())};
}

void ServeClient(SOCKET client, const RequestHandler& handler) {
    HttpRequest request;
    const int failure = ReadRequest(client, request);
    if (failure > 0) {
        SendResponse(client, ErrorOnly(failure));
    } else if (failure == 0) {
        SendResponse(client, handler(request));
    }
    shutdown(client, SD_BOTH);
}

void ApplyTimeouts(SOCKET client) {
    const DWORD timeout = kSocketTimeoutMilliseconds;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
}

HRESULT CreateLoopbackListener(unsigned short port, ScopedSocket& listener) {
    const SOCKET created = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (created == INVALID_SOCKET) {
        return Traced(HRESULT_FROM_WIN32(WSAGetLastError()), L"socket");
    }
    listener = Own(created);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    // 只綁 127.0.0.1：同一台機器上的其他工作階段連得到，區域網路上的其他電腦連不到
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
    if (bind(created, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR) {
        return Traced(HRESULT_FROM_WIN32(WSAGetLastError()), L"bind");
    }
    if (listen(created, kListenBacklog) == SOCKET_ERROR) {
        return Traced(HRESULT_FROM_WIN32(WSAGetLastError()), L"listen");
    }
    return S_OK;
}

}  // namespace

HRESULT RunHttpServer(unsigned short port, const RequestHandler& handler) {
    WSADATA startup{};
    const int startupResult = WSAStartup(MAKEWORD(2, 2), &startup);
    if (startupResult != 0) {
        return Traced(HRESULT_FROM_WIN32(startupResult), L"WSAStartup");
    }

    ScopedSocket listener;
    HRESULT result = CreateLoopbackListener(port, listener);
    while (SUCCEEDED(result)) {
        const SOCKET accepted = accept(*listener, nullptr, nullptr);
        if (accepted == INVALID_SOCKET) {
            result = Traced(HRESULT_FROM_WIN32(WSAGetLastError()), L"accept");
            break;
        }
        const ScopedSocket client = Own(accepted);
        ApplyTimeouts(*client);
        ServeClient(*client, handler);
    }
    listener.reset();
    WSACleanup();
    return result;
}

}  // namespace agent
