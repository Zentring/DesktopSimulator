#include "Routes.h"

#include <windows.h>

#include <charconv>
#include <optional>
#include <string>
#include <string_view>

#include "AgentProtocol.h"
#include "AuthToken.h"
#include "DesktopCapture.h"
#include "ErrorText.h"
#include "InputInjector.h"
#include "KeyboardInjector.h"
#include "Utf8.h"

namespace agent {
namespace {

using namespace agent_protocol;

constexpr int kStatusOk = 200;
constexpr int kStatusBadRequest = 400;
constexpr int kStatusUnauthorized = 401;
constexpr int kStatusNotFound = 404;
constexpr int kStatusServerError = 500;

constexpr std::string_view kGet = "GET";
constexpr std::string_view kPost = "POST";

HttpResponse MakeResponse(int status, std::string_view contentType, std::string_view body) {
    return HttpResponse{status, std::string(contentType), std::vector<char>(body.begin(), body.end())};
}

std::string EscapeJson(std::string_view text) {
    std::string escaped;
    for (const char character : text) {
        if (character == '"' || character == '\\') {
            escaped.push_back('\\');
        }
        escaped.push_back(character);
    }
    return escaped;
}

HttpResponse ErrorResponse(int status, std::string_view reason) {
    return MakeResponse(status, kJsonContentType, "{\"error\":\"" + EscapeJson(reason) + "\"}");
}

HttpResponse ErrorResponse(int status, std::string_view reason, HRESULT result) {
    return ErrorResponse(status, std::string(reason) + " (" + std::format("0x{:08X}", static_cast<unsigned long>(result)) + ")");
}

HttpResponse OkResponse() {
    return MakeResponse(kStatusOk, kJsonContentType, "{\"ok\":true}");
}

std::optional<int> QueryInteger(const HttpRequest& request, const char* name) {
    const auto found = request.query.find(name);
    if (found == request.query.end()) {
        return std::nullopt;
    }
    const std::string& text = found->second;
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

HttpResponse HandleHealth() {
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    const SIZE screen = PrimaryScreenSize();
    return MakeResponse(kStatusOk, kJsonContentType,
                        std::format("{{\"session\":{},\"width\":{},\"height\":{}}}", session, screen.cx, screen.cy));
}

HttpResponse HandleScreenshot() {
    std::vector<BYTE> png;
    const HRESULT result = CaptureDesktopPng(png);
    if (FAILED(result)) {
        return ErrorResponse(kStatusServerError, "capture failed", result);
    }
    return HttpResponse{kStatusOk, kPngContentType, std::vector<char>(png.begin(), png.end())};
}

HttpResponse HandleClick(const HttpRequest& request) {
    const std::optional<int> x = QueryInteger(request, kClickXParameter);
    const std::optional<int> y = QueryInteger(request, kClickYParameter);
    if (!x || !y) {
        return ErrorResponse(kStatusBadRequest, "usage: POST /click?x=<pixel>&y=<pixel>");
    }
    const HRESULT result = ClickAt(*x, *y);
    if (result == E_INVALIDARG) {
        return ErrorResponse(kStatusBadRequest, "point is outside the screen");
    }
    return FAILED(result) ? ErrorResponse(kStatusServerError, "click failed", result) : OkResponse();
}

HttpResponse HandleType(const HttpRequest& request) {
    const std::optional<std::wstring> text = DecodeUtf8(request.body);
    if (!text) {
        return ErrorResponse(kStatusBadRequest, "body is not valid UTF-8");
    }
    const HRESULT result = TypeText(*text);
    return FAILED(result) ? ErrorResponse(kStatusServerError, "type failed", result) : OkResponse();
}

std::optional<KeyAction> ParseKeyAction(const HttpRequest& request) {
    const auto found = request.query.find(kKeyActionParameter);
    if (found == request.query.end() || found->second == kKeyActionPress) {
        return KeyAction::Press;
    }
    if (found->second == kKeyActionDown) {
        return KeyAction::Down;
    }
    return found->second == kKeyActionUp ? std::optional<KeyAction>(KeyAction::Up) : std::nullopt;
}

HttpResponse HandleKey(const HttpRequest& request) {
    const std::optional<std::wstring> sequence = DecodeUtf8(request.body);
    const std::optional<KeyAction> action = ParseKeyAction(request);
    const std::optional<int> hold = QueryInteger(request, kKeyHoldParameter);
    if (!sequence || !action || (hold && *hold < 0)) {
        return ErrorResponse(kStatusBadRequest, "bad request; action must be press, down or up and hold_ms a non-negative number");
    }
    const HRESULT result = PressKeys(*sequence, KeyOptions{*action, static_cast<DWORD>(hold.value_or(0))});
    if (result == E_INVALIDARG) {
        return ErrorResponse(kStatusBadRequest, "cannot parse keys; example body: CTRL\u00B7A CTRL\u00B7C (down/up take one step, hold_ms up to 5000)");
    }
    return FAILED(result) ? ErrorResponse(kStatusServerError, "key failed", result) : OkResponse();
}

// 登出代理程式所在的工作階段，代理程式也隨之結束。ExitWindowsEx 只是發起登出就返回，
// 所以回應還來得及送出。不強制時，有程式拒絕關閉（例如有未儲存的內容）會讓登出停住
HttpResponse HandleLogout(const HttpRequest& request) {
    const bool force = request.query.count(kLogoutForceParameter) != 0;
    if (!ExitWindowsEx(EWX_LOGOFF | (force ? EWX_FORCE : 0), 0)) {
        return ErrorResponse(kStatusServerError, "logout failed", simulator::LastErrorAsHResult());
    }
    return OkResponse();
}

}  // namespace

HttpResponse RouteRequest(const HttpRequest& request, const std::string& token) {
    if (!IsAuthorized(request.authorization, token)) {
        return ErrorResponse(kStatusUnauthorized, "missing or wrong token");
    }
    if (request.method == kGet && request.path == kHealthPath) {
        return HandleHealth();
    }
    if (request.method == kGet && request.path == kScreenshotPath) {
        return HandleScreenshot();
    }
    if (request.method == kPost && request.path == kClickPath) {
        return HandleClick(request);
    }
    if (request.method == kPost && request.path == kTypePath) {
        return HandleType(request);
    }
    if (request.method == kPost && request.path == kKeyPath) {
        return HandleKey(request);
    }
    if (request.method == kPost && request.path == kLogoutPath) {
        return HandleLogout(request);
    }
    return ErrorResponse(kStatusNotFound, "no such route");
}

}  // namespace agent
