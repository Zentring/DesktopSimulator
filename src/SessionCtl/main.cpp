#include <windows.h>

#include <objbase.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "AgentClient.h"
#include "AgentInstaller.h"
#include "AgentEndpoint.h"
#include "AgentProtocol.h"

namespace {

constexpr int kExitSuccess = 0;
constexpr int kExitFailure = 1;
constexpr int kExitUsage = 2;
constexpr DWORD kStatusOk = 200;

constexpr char kUsage[] =
    "usage: sessionctl <command>\n"
    "  info                  session, screen size\n"
    "  shot <file.png>       save a screenshot of the Child Session\n"
    "  click <x> <y>         left click at a screen pixel\n"
    "  type <text>           type text (Unicode, any layout)\n"
    "  key <keys> [--down | --up | --hold <ms>]\n"
    "                        press keys. Keys pressed together are joined with \u00B7, steps in order are\n"
    "                        separated by spaces or \u2192: CTRL\u00B7A CTRL\u00B7C, WIN \u2192 ENTER, W\u00B7D\n"
    "                        --hold keeps them down for <ms> (max 5000); --down / --up press or release only\n"
    "  logout [--force]      sign out of the Child Session; --force closes programs that refuse to quit\n"
    "  install               start the session agent automatically when a Child Session signs in\n"
    "  uninstall             remove that automatic start\n"
    "  status                show whether the automatic start is installed\n";

std::string ToUtf8(const std::wstring& wide) {
    if (wide.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), length, nullptr, nullptr);
    return utf8;
}

// 協定常數都是 ASCII，逐位元組擴成寬字元即可
std::wstring ToWide(const char* ascii) {
    return std::wstring(ascii, ascii + std::char_traits<char>::length(ascii));
}

// 把剩下的引數用空白接起來，讓 `type hello world` 不必加引號
std::string JoinArguments(const std::vector<std::wstring>& arguments, std::size_t from) {
    std::wstring joined;
    for (std::size_t index = from; index < arguments.size(); ++index) {
        joined += (index > from ? L" " : L"") + arguments[index];
    }
    return ToUtf8(joined);
}

int Fail(const std::string& message) {
    std::fprintf(stderr, "sessionctl: %s\n", message.c_str());
    return kExitFailure;
}

void PrintBody(const agent_client::AgentReply& reply) {
    std::fwrite(reply.body.data(), 1, reply.body.size(), stdout);
    std::fputc('\n', stdout);
}

// 成功回傳 0；代理程式回報錯誤時把它的訊息轉給使用者
int Request(const wchar_t* method, const std::wstring& path, const std::string& body, agent_client::AgentReply& reply) {
    agent_client::AgentEndpoint endpoint;
    std::string errorMessage;
    if (!agent_client::LoadAgentEndpoint(endpoint, errorMessage) ||
        !agent_client::SendAgentRequest(endpoint, method, path, body, reply, errorMessage)) {
        return Fail(errorMessage);
    }
    if (reply.status != kStatusOk) {
        return Fail(std::string(reply.body.begin(), reply.body.end()));
    }
    return kExitSuccess;
}

int RunInfo() {
    agent_client::AgentReply reply;
    const int result = Request(L"GET", ToWide(agent_protocol::kHealthPath), {}, reply);
    if (result == kExitSuccess) {
        PrintBody(reply);
    }
    return result;
}

int RunShot(const std::wstring& outputPath) {
    agent_client::AgentReply reply;
    const int result = Request(L"GET", ToWide(agent_protocol::kScreenshotPath), {}, reply);
    if (result != kExitSuccess) {
        return result;
    }
    std::ofstream file(outputPath, std::ios::binary | std::ios::trunc);
    file.write(reply.body.data(), static_cast<std::streamsize>(reply.body.size()));
    return file.good() ? kExitSuccess : Fail("cannot write " + ToUtf8(outputPath));
}

int RunClick(const std::wstring& x, const std::wstring& y) {
    agent_client::AgentReply reply;
    const std::wstring path = ToWide(agent_protocol::kClickPath) + L"?" + ToWide(agent_protocol::kClickXParameter) + L"=" + x +
                              L"&" + ToWide(agent_protocol::kClickYParameter) + L"=" + y;
    return Request(L"POST", path, {}, reply);
}

int RunBodyCommand(const char* route, const std::string& body) {
    agent_client::AgentReply reply;
    return Request(L"POST", ToWide(route), body, reply);
}

// key 的引數：鍵序列（可含空白分隔的多步，所以收集到旗標之前的全部）加上按住方式的旗標
int RunKey(const std::vector<std::wstring>& arguments) {
    constexpr std::wstring_view kDown = L"--down";
    constexpr std::wstring_view kUp = L"--up";
    constexpr std::wstring_view kHold = L"--hold";

    std::wstring query;
    std::vector<std::wstring> keyArguments;
    for (std::size_t index = 1; index < arguments.size(); ++index) {
        if (arguments[index] == kDown || arguments[index] == kUp) {
            query = std::wstring(L"?") + ToWide(agent_protocol::kKeyActionParameter) + L"=" +
                    (arguments[index] == kDown ? ToWide(agent_protocol::kKeyActionDown) : ToWide(agent_protocol::kKeyActionUp));
        } else if (arguments[index] == kHold && index + 1 < arguments.size()) {
            query = std::wstring(L"?") + ToWide(agent_protocol::kKeyHoldParameter) + L"=" + arguments[++index];
        } else {
            keyArguments.push_back(arguments[index]);
        }
    }
    if (keyArguments.empty()) {
        std::fputs(kUsage, stderr);
        return kExitUsage;
    }
    agent_client::AgentReply reply;
    return Request(L"POST", ToWide(agent_protocol::kKeyPath) + query, JoinArguments(keyArguments, 0), reply);
}

int RunLogout(const std::vector<std::wstring>& arguments) {
    const bool force = arguments.size() == 2 && arguments[1] == L"--force";
    const std::wstring query = force ? std::wstring(L"?") + ToWide(agent_protocol::kLogoutForceParameter) + L"=1" : L"";
    agent_client::AgentReply reply;
    return Request(L"POST", ToWide(agent_protocol::kLogoutPath) + query, {}, reply);
}

std::string DescribeInstallFailure(HRESULT result) {
    char text[96];
    std::snprintf(text, sizeof(text), "0x%08lX%s", static_cast<unsigned long>(result),
                  result == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED) ? " (access denied; run from an elevated prompt)" : "");
    return text;
}

// 代理程式與 sessionctl 放在同一個資料夾
std::wstring AgentPathBesideThisProgram() {
    std::wstring path(MAX_PATH, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return path.substr(0, path.find_last_of(L'\\') + 1) + agent_protocol::kAgentExecutableName;
}

// 安裝、移除、查詢都要用到 COM（排程器），包成一個函式避免每個指令各自初始化
template <typename Action>
int WithCom(const char* failurePrefix, Action&& action) {
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized)) {
        return Fail(std::string(failurePrefix) + DescribeInstallFailure(initialized));
    }
    const int exitCode = action();
    CoUninitialize();
    return exitCode;
}

int RunInstall() {
    const std::wstring agentPath = AgentPathBesideThisProgram();
    if (GetFileAttributesW(agentPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        return Fail("cannot find " + ToUtf8(agentPath) + "; keep SessionAgent.exe next to sessionctl.exe");
    }
    return WithCom("cannot initialize COM: ", [&] {
        const HRESULT result = agent_install::InstallLogonTask(agentPath);
        if (FAILED(result)) {
            return Fail("cannot install: " + DescribeInstallFailure(result));
        }
        std::printf("installed: the agent starts at the next Child Session sign-in (%s)\n", ToUtf8(agentPath).c_str());
        return kExitSuccess;
    });
}

int RunUninstall() {
    return WithCom("cannot initialize COM: ", [] {
        const HRESULT result = agent_install::RemoveLogonTask();
        if (FAILED(result)) {
            return Fail("cannot uninstall: " + DescribeInstallFailure(result));
        }
        std::puts("uninstalled");
        return kExitSuccess;
    });
}

int RunStatus() {
    return WithCom("cannot initialize COM: ", [] {
        bool installed = false;
        const HRESULT result = agent_install::IsLogonTaskInstalled(installed);
        if (FAILED(result)) {
            return Fail("cannot query: " + DescribeInstallFailure(result));
        }
        std::puts(installed ? "installed" : "not installed");
        return kExitSuccess;
    });
}

}  // namespace

int wmain(int argumentCount, wchar_t** argumentValues) {
    const std::vector<std::wstring> arguments(argumentValues + 1, argumentValues + argumentCount);
    const std::wstring command = arguments.empty() ? L"" : arguments[0];

    if (command == L"info" && arguments.size() == 1) {
        return RunInfo();
    }
    if (command == L"shot" && arguments.size() == 2) {
        return RunShot(arguments[1]);
    }
    if (command == L"click" && arguments.size() == 3) {
        return RunClick(arguments[1], arguments[2]);
    }
    if (command == L"type" && arguments.size() >= 2) {
        return RunBodyCommand(agent_protocol::kTypePath, JoinArguments(arguments, 1));
    }
    if (command == L"key" && arguments.size() >= 2) {
        return RunKey(arguments);
    }
    if (command == L"logout" && arguments.size() <= 2) {
        return RunLogout(arguments);
    }
    if (command == L"install" && arguments.size() == 1) {
        return RunInstall();
    }
    if (command == L"uninstall" && arguments.size() == 1) {
        return RunUninstall();
    }
    if (command == L"status" && arguments.size() == 1) {
        return RunStatus();
    }
    std::fputs(kUsage, stderr);
    return kExitUsage;
}
