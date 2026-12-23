#include <windows.h>

#include <objbase.h>

#include <cstdio>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "AgentClient.h"
#include "AgentInstaller.h"
#include "AgentEndpoint.h"
#include "AgentProtocol.h"
#include "SimulatorLauncher.h"
#include "McpServer.h"
#include "Query.h"
#include "Strings.h"

namespace {

constexpr int kExitSuccess = 0;
constexpr int kExitFailure = 1;
constexpr int kExitUsage = 2;

// 從命令列直接下指令時沒有 AI 用戶端可以自報，模擬器就顯示這個名稱
constexpr char kCommandLineClientName[] = "sessionctl";

constexpr char kUsage[] =
    "usage: sessionctl <command>\n"
    "  info                  session, screen size\n"
    "  shot <file.png>       save a screenshot of the Child Session\n"
    "  click <x> <y> [--right | --middle] [--double]\n"
    "                        click at a screen pixel (left button by default)\n"
    "  mouse move <x> <y>    move the pointer\n"
    "  mouse down|up [<x> <y>] [--right | --middle]\n"
    "                        press or release a button, at the pointer unless a point is given\n"
    "  drag <x1> <y1> <x2> <y2> [--right | --middle]\n"
    "                        hold the button at the first point, move to the second, release\n"
    "  scroll <dy> [--dx <n>] [--at <x> <y>]\n"
    "                        wheel notches; positive dy scrolls up, positive dx right\n"
    "  tree [--desktop] [--depth <n>]\n"
    "                        outline of the controls in the foreground window, with click coordinates;\n"
    "                        --desktop lists top-level windows instead\n"
    "  type <text>           type text (Unicode, any layout)\n"
    "  key <keys> [--down | --up | --hold <ms>]\n"
    "                        press keys. Keys pressed together are joined with \u00B7, steps in order are\n"
    "                        separated by spaces or \u2192: CTRL\u00B7A CTRL\u00B7C, WIN \u2192 ENTER, W\u00B7D\n"
    "                        --hold keeps them down for <ms> (max 5000); --down / --up press or release only\n"
    "  start [--minimized]   open DesktopSimulator if it is closed and wait until the agent answers;\n"
    "                        --minimized opens its window minimized without taking focus\n"
    "  launch <file> [args...] [--dir <folder>]\n"
    "                        start a program or open a file inside the Child Session; does not wait for it to exit\n"
    "  jobs                  list programs started with launch: id, pid, state, seconds, exit code\n"
    "  end <id>              end a program started with launch, with the programs it started\n"
    "  mcp                   run as an MCP server on stdin/stdout (for Claude, Codex, Gemini and other MCP clients)\n"
    "  logout [--force]      sign out of the Child Session; --force closes programs that refuse to quit\n"
    "  install               start the session agent automatically when a Child Session signs in\n"
    "  uninstall             remove that automatic start\n"
    "  status                show whether the automatic start is installed\n";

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

// 成功回傳 0；連不上或代理程式回報錯誤時把訊息轉給使用者
int Request(const wchar_t* method, const std::wstring& path, const std::string& body, agent_client::AgentReply& reply) {
    std::string errorMessage;
    return agent_client::CallAgent(method, path, body, reply, errorMessage) ? kExitSuccess : Fail(errorMessage);
}

int RunInfo() {
    agent_client::AgentReply reply;
    const int result = Request(L"GET", ToWide(agent_protocol::kHealthPath), {}, reply);
    if (result == kExitSuccess) {
        PrintBody(reply);
    }
    return result;
}

int RunStart(bool minimized) {
    const agent_client::StartOutcome outcome = agent_client::StartSimulator(minimized);
    if (!outcome.ready) {
        return Fail(outcome.message);
    }
    std::fputs((outcome.message + "\n").c_str(), stdout);
    return kExitSuccess;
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

int PrintUsage() {
    std::fputs(kUsage, stderr);
    return kExitUsage;
}

// 第一個引數是要開的檔案，其餘（到 --dir 之前）原樣接成命令列；引數裡有空白時由呼叫端自己加引號
int RunLaunch(const std::vector<std::wstring>& arguments) {
    constexpr std::wstring_view kDirectoryFlag = L"--dir";
    if (arguments.size() < 2) {
        return PrintUsage();
    }
    std::vector<std::wstring> commandLine;
    std::wstring directory;
    for (std::size_t index = 2; index < arguments.size(); ++index) {
        if (arguments[index] == kDirectoryFlag && index + 1 < arguments.size()) {
            directory = arguments[++index];
        } else {
            commandLine.push_back(arguments[index]);
        }
    }
    Query query;
    query.AddText(agent_protocol::kLaunchFileParameter, ToUtf8(arguments[1]));
    if (!commandLine.empty()) {
        query.AddText(agent_protocol::kLaunchArgumentsParameter, JoinArguments(commandLine, 0));
    }
    if (!directory.empty()) {
        query.AddText(agent_protocol::kLaunchDirectoryParameter, ToUtf8(directory));
    }
    agent_client::AgentReply reply;
    const int result = Request(L"POST", ToWide(agent_protocol::kLaunchPath) + query.Text(), {}, reply);
    if (result == kExitSuccess) {
        PrintBody(reply);
    }
    return result;
}

// 滑鼠指令共用的旗標：--right / --middle 換按鍵，--double 連按兩下。不認得的旗標與位置引數分開
struct MouseFlags {
    const char* button = nullptr;
    bool doubleClick = false;
    std::vector<std::wstring> positional;
};

MouseFlags ParseMouseFlags(const std::vector<std::wstring>& arguments, std::size_t from) {
    MouseFlags flags;
    for (std::size_t index = from; index < arguments.size(); ++index) {
        if (arguments[index] == L"--right") {
            flags.button = agent_protocol::kButtonRight;
        } else if (arguments[index] == L"--middle") {
            flags.button = agent_protocol::kButtonMiddle;
        } else if (arguments[index] == L"--double") {
            flags.doubleClick = true;
        } else {
            flags.positional.push_back(arguments[index]);
        }
    }
    return flags;
}

void AddButton(Query& query, const MouseFlags& flags) {
    if (flags.button) {
        query.Add(agent_protocol::kButtonParameter, ToWide(flags.button));
    }
}

int PostQuery(const char* route, const Query& query) {
    agent_client::AgentReply reply;
    return Request(L"POST", ToWide(route) + query.Text(), {}, reply);
}

// click <x> <y> [--right | --middle] [--double]
int RunClick(const std::vector<std::wstring>& arguments) {
    const MouseFlags flags = ParseMouseFlags(arguments, 1);
    if (flags.positional.size() != 2) {
        return PrintUsage();
    }
    Query query;
    query.AddPoint(agent_protocol::kPointXParameter, agent_protocol::kPointYParameter, flags.positional[0], flags.positional[1]);
    AddButton(query, flags);
    if (flags.doubleClick) {
        query.Add(agent_protocol::kClickCountParameter, L"2");
    }
    return PostQuery(agent_protocol::kClickPath, query);
}

// mouse move <x> <y> | mouse down|up [<x> <y>] [--right | --middle]
int RunMouse(const std::vector<std::wstring>& arguments) {
    const std::wstring action = arguments.size() > 1 ? arguments[1] : L"";
    const MouseFlags flags = ParseMouseFlags(arguments, 2);
    const bool isMove = action == L"move";
    const bool isPress = action == L"down" || action == L"up";
    const std::size_t pointArguments = flags.positional.size();
    if ((!isMove && !isPress) || (pointArguments != 2 && (isMove || pointArguments != 0))) {
        return PrintUsage();
    }
    Query query;
    query.Add(agent_protocol::kMouseActionParameter, action);
    if (pointArguments == 2) {
        query.AddPoint(agent_protocol::kPointXParameter, agent_protocol::kPointYParameter, flags.positional[0], flags.positional[1]);
    }
    AddButton(query, flags);
    return PostQuery(agent_protocol::kMousePath, query);
}

// drag <x1> <y1> <x2> <y2> [--right | --middle]
int RunDrag(const std::vector<std::wstring>& arguments) {
    const MouseFlags flags = ParseMouseFlags(arguments, 1);
    if (flags.positional.size() != 4) {
        return PrintUsage();
    }
    Query query;
    query.AddPoint(agent_protocol::kPointXParameter, agent_protocol::kPointYParameter, flags.positional[0], flags.positional[1]);
    query.AddPoint(agent_protocol::kDragToXParameter, agent_protocol::kDragToYParameter, flags.positional[2], flags.positional[3]);
    AddButton(query, flags);
    return PostQuery(agent_protocol::kDragPath, query);
}

// scroll <dy> [--dx <n>] [--at <x> <y>]；dy 正值往上
int RunScroll(const std::vector<std::wstring>& arguments) {
    Query query;
    bool hasVertical = false;
    for (std::size_t index = 1; index < arguments.size(); ++index) {
        if (arguments[index] == L"--dx" && index + 1 < arguments.size()) {
            query.Add(agent_protocol::kScrollHorizontalParameter, arguments[++index]);
        } else if (arguments[index] == L"--at" && index + 2 < arguments.size()) {
            query.AddPoint(agent_protocol::kPointXParameter, agent_protocol::kPointYParameter, arguments[index + 1], arguments[index + 2]);
            index += 2;
        } else if (!hasVertical) {
            query.Add(agent_protocol::kScrollVerticalParameter, arguments[index]);
            hasVertical = true;
        } else {
            return PrintUsage();
        }
    }
    return hasVertical ? PostQuery(agent_protocol::kScrollPath, query) : PrintUsage();
}

// tree [--desktop] [--depth <n>]
int RunTree(const std::vector<std::wstring>& arguments) {
    Query query;
    for (std::size_t index = 1; index < arguments.size(); ++index) {
        if (arguments[index] == L"--desktop") {
            query.Add(agent_protocol::kTreeRootParameter, ToWide(agent_protocol::kTreeRootDesktop));
        } else if (arguments[index] == L"--depth" && index + 1 < arguments.size()) {
            query.Add(agent_protocol::kTreeDepthParameter, arguments[++index]);
        } else {
            return PrintUsage();
        }
    }
    agent_client::AgentReply reply;
    const int result = Request(L"GET", ToWide(agent_protocol::kTreePath) + query.Text(), {}, reply);
    if (result == kExitSuccess) {
        std::fwrite(reply.body.data(), 1, reply.body.size(), stdout);
    }
    return result;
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

int RunJobs() {
    agent_client::AgentReply reply;
    const int result = Request(L"GET", ToWide(agent_protocol::kJobsPath), {}, reply);
    if (result == kExitSuccess) {
        PrintBody(reply);
    }
    return result;
}

int RunEndJob(const std::vector<std::wstring>& arguments) {
    int id = 0;
    const std::string text = ToUtf8(arguments[1]);
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
    if (error != std::errc{} || end != text.data() + text.size()) {
        return PrintUsage();
    }
    Query query;
    query.Add(agent_protocol::kJobIdParameter, id);
    agent_client::AgentReply reply;
    return Request(L"POST", ToWide(agent_protocol::kEndJobPath) + query.Text(), {}, reply);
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
    agent_client::SetClientName(kCommandLineClientName);
    const std::vector<std::wstring> arguments(argumentValues + 1, argumentValues + argumentCount);
    const std::wstring command = arguments.empty() ? L"" : arguments[0];

    if (command == L"info" && arguments.size() == 1) {
        return RunInfo();
    }
    if (command == L"launch") {
        return RunLaunch(arguments);
    }
    if (command == L"start" && arguments.size() == 1) {
        return RunStart(false);
    }
    if (command == L"start" && arguments.size() == 2 && arguments[1] == L"--minimized") {
        return RunStart(true);
    }
    if (command == L"shot" && arguments.size() == 2) {
        return RunShot(arguments[1]);
    }
    if (command == L"click") {
        return RunClick(arguments);
    }
    if (command == L"mouse") {
        return RunMouse(arguments);
    }
    if (command == L"drag") {
        return RunDrag(arguments);
    }
    if (command == L"scroll") {
        return RunScroll(arguments);
    }
    if (command == L"mcp" && arguments.size() == 1) {
        return mcp::RunServer();
    }
    if (command == L"tree") {
        return RunTree(arguments);
    }
    if (command == L"type" && arguments.size() >= 2) {
        return RunBodyCommand(agent_protocol::kTypePath, JoinArguments(arguments, 1));
    }
    if (command == L"key" && arguments.size() >= 2) {
        return RunKey(arguments);
    }
    if (command == L"jobs" && arguments.size() == 1) {
        return RunJobs();
    }
    if (command == L"end" && arguments.size() == 2) {
        return RunEndJob(arguments);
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
