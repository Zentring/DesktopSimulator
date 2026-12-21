#include "McpServer.h"

#include <windows.h>
#include <wincrypt.h>
#include <fcntl.h>
#include <io.h>

#include <array>
#include <cstdio>
#include <iostream>
#include <string>
#include <string_view>

#include "AgentClient.h"
#include "Json.h"
#include "McpTools.h"

namespace mcp {
namespace {

constexpr int kExitSuccess = 0;
constexpr int kExitFailure = 1;

constexpr char kServerName[] = "desktop-simulator";
constexpr char kUnknownClientName[] = "MCP client";
// 協定介面的版本，不是發行版號：工具或參數有不相容的改動時才調整
constexpr char kServerVersion[] = "0.1";

// 用戶端要求的版本在這份清單裡就照它回，否則回我們支援的最新版（MCP 規定的協商方式）。工具與 stdio 的行為在這些版本之間相同
constexpr std::array<std::string_view, 4> kSupportedProtocolVersions = {"2024-11-05", "2025-03-26", "2025-06-18", "2025-11-25"};

constexpr int kErrorParse = -32700;
constexpr int kErrorInvalidRequest = -32600;
constexpr int kErrorMethodNotFound = -32601;
constexpr int kErrorInvalidParams = -32602;

constexpr char kPngMimeType[] = "image/png";

// 連到 initialize 的回應，所有支援 instructions 的用戶端都會把它放進模型的脈絡，所以通用的使用說明寫在這裡，
// 不必每個平台各維護一份
constexpr char kInstructions[] =
    "Controls an isolated Windows Child Session (a second desktop shown in the DesktopSimulator window). The owner's real mouse and "
    "keyboard are never touched, so it is safe to act without asking.\n"
    "Workflow: look first (ui_tree for controls and their click centers, screenshot for what is drawn), act, then look again to verify. "
    "Never assume an action worked.\n"
    "- All coordinates are pixels of the Child Session screen, origin top-left; ui_tree gives each control's center as @(x,y).\n"
    "- Text goes through type_text (any language, ignores IME). press_keys is for shortcuts and function keys; it sends physical keys, so "
    "a Chinese IME may swallow letters. Never send SHIFT alone.\n"
    "- It is the same Windows account as the owner but a separate session: programs opened in the owner's desktop are not there.\n"
    "- If a tool fails because the agent is not reachable, read the message. When it says the simulator is closed, call start_simulator "
    "once: it opens DesktopSimulator and waits for the agent. Everything else the message names needs the user (typing the Windows password "
    "in the sign-in or Windows Security window, installing AI control, signing out and reconnecting): stop calling tools, tell the user, "
    "and wait for them to say it is fixed. Retrying in a loop does not help and looks like the software is broken. Do not log out unless asked.";

std::string EncodeBase64(const std::vector<char>& bytes) {
    DWORD length = 0;
    const auto* data = reinterpret_cast<const BYTE*>(bytes.data());
    const DWORD flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    if (!CryptBinaryToStringA(data, static_cast<DWORD>(bytes.size()), flags, nullptr, &length)) {
        return {};
    }
    std::string encoded(length, '\0');
    if (!CryptBinaryToStringA(data, static_cast<DWORD>(bytes.size()), flags, encoded.data(), &length)) {
        return {};
    }
    // 第一次呼叫的長度含結尾空字元；第二次寫完後 length 更新為實際寫入的字元數
    encoded.resize(length);
    return encoded;
}

json::Value ErrorResponse(const json::Value& id, int code, const std::string& message) {
    return json::Object{{"jsonrpc", "2.0"},
                        {"id", id},
                        {"error", json::Object{{"code", code}, {"message", message}}}};
}

json::Value ResultResponse(const json::Value& id, json::Value result) {
    return json::Object{{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(result)}};
}

std::string NegotiateProtocolVersion(const json::Value& params) {
    const json::Value* requested = params.Find("protocolVersion");
    const std::string* version = requested ? requested->AsString() : nullptr;
    for (const std::string_view supported : kSupportedProtocolVersions) {
        if (version && *version == supported) {
            return *version;
        }
    }
    return std::string(kSupportedProtocolVersions.back());
}

// 用戶端在 initialize 自報的名稱（Claude Code、Codex、Gemini CLI…）。帶給代理程式，模擬器才能顯示誰在操作；
// 沒帶時用通用名稱，仍表示「有 AI 在操作」
void RememberClientName(const json::Value& params) {
    const json::Value* clientInfo = params.Find("clientInfo");
    const json::Value* name = clientInfo ? clientInfo->Find("name") : nullptr;
    const std::string* text = name ? name->AsString() : nullptr;
    agent_client::SetClientName(text && !text->empty() ? *text : std::string(kUnknownClientName));
}

json::Value HandleInitialize(const json::Value& params) {
    RememberClientName(params);
    return json::Object{
        {"protocolVersion", NegotiateProtocolVersion(params)},
        {"capabilities", json::Object{{"tools", json::Object{}}}},
        {"serverInfo", json::Object{{"name", kServerName}, {"version", kServerVersion}}},
        {"instructions", kInstructions},
    };
}

json::Value ToContent(const ToolOutput& output) {
    if (!output.png.empty()) {
        return json::Array{json::Object{{"type", "image"}, {"data", EncodeBase64(output.png)}, {"mimeType", kPngMimeType}}};
    }
    return json::Array{json::Object{{"type", "text"}, {"text", output.text}}};
}

// 回傳空值表示這是通知（或不需回應的訊息），不要回任何東西
std::optional<json::Value> HandleRequest(const json::Value& request) {
    const json::Value* idField = request.Find("id");
    const json::Value* methodField = request.Find("method");
    const std::string* method = methodField ? methodField->AsString() : nullptr;
    const json::Value id = idField ? *idField : json::Value(nullptr);
    if (!method) {
        return idField ? std::optional<json::Value>(ErrorResponse(id, kErrorInvalidRequest, "missing method")) : std::nullopt;
    }
    if (!idField) {
        return std::nullopt;  // 通知（notifications/initialized、notifications/cancelled 等）不需要回應
    }

    const json::Value* paramsField = request.Find("params");
    const json::Value params = paramsField ? *paramsField : json::Value(json::Object{});
    if (*method == "initialize") {
        return ResultResponse(id, HandleInitialize(params));
    }
    if (*method == "ping") {
        return ResultResponse(id, json::Object{});
    }
    if (*method == "tools/list") {
        return ResultResponse(id, json::Object{{"tools", ListTools()}});
    }
    if (*method == "tools/call") {
        const json::Value* nameField = params.Find("name");
        const std::string* name = nameField ? nameField->AsString() : nullptr;
        if (!name) {
            return ErrorResponse(id, kErrorInvalidParams, "tools/call needs a tool name");
        }
        const json::Value* argumentsField = params.Find("arguments");
        const ToolOutput output = CallTool(*name, argumentsField ? *argumentsField : json::Value(json::Object{}));
        return ResultResponse(id, json::Object{{"content", ToContent(output)}, {"isError", output.isError}});
    }
    return ErrorResponse(id, kErrorMethodNotFound, "method not found: " + *method);
}

void WriteMessage(const json::Value& message) {
    const std::string line = json::Serialize(message) + "\n";
    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fflush(stdout);
}

void HandleLine(const std::string& line) {
    const std::optional<json::Value> request = json::Parse(line);
    if (!request) {
        WriteMessage(ErrorResponse(nullptr, kErrorParse, "invalid JSON"));
        return;
    }
    if (!request->AsObject()) {
        WriteMessage(ErrorResponse(nullptr, kErrorInvalidRequest, "expected a JSON-RPC request object"));
        return;
    }
    if (const std::optional<json::Value> response = HandleRequest(*request)) {
        WriteMessage(*response);
    }
}

}  // namespace

int RunServer() {
    // 文字模式會把 \n 換成 \r\n 並解讀 Ctrl+Z，破壞逐行的 JSON；兩個方向都要改成二進位
    if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) {
        std::fputs("sessionctl: cannot switch stdio to binary mode\n", stderr);
        return kExitFailure;
    }
    std::string line;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (!line.empty()) {
            HandleLine(line);
        }
    }
    return kExitSuccess;
}

}  // namespace mcp
