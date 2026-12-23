#include "McpTools.h"

#include <windows.h>

#include <format>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <string_view>

#include "AgentClient.h"
#include "AgentProtocol.h"
#include "AiSettings.h"
#include "Query.h"
#include "ScreenshotStore.h"
#include "SimulatorLauncher.h"
#include "Strings.h"

namespace mcp {
namespace {

using namespace agent_protocol;

// 引數不合法時丟出，由 CallTool 轉成 isError 結果；讓各工具只寫正常路徑
class BadArgument : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class Arguments {
public:
    explicit Arguments(const json::Value& value) : value_(value) {}

    int RequiredInteger(const char* key) const {
        const std::optional<int> number = OptionalInteger(key);
        if (!number) {
            throw BadArgument(std::string("missing integer argument: ") + key);
        }
        return *number;
    }

    std::optional<int> OptionalInteger(const char* key) const {
        const json::Value* found = value_.Find(key);
        if (!found) {
            return std::nullopt;
        }
        const std::optional<int> number = found->AsInteger();
        if (!number) {
            throw BadArgument(std::string("argument must be an integer: ") + key);
        }
        return number;
    }

    std::string RequiredString(const char* key) const {
        const json::Value* found = value_.Find(key);
        const std::string* text = found ? found->AsString() : nullptr;
        if (!text) {
            throw BadArgument(std::string("missing string argument: ") + key);
        }
        return *text;
    }

    bool Flag(const char* key) const {
        const json::Value* found = value_.Find(key);
        if (!found) {
            return false;
        }
        const std::optional<bool> flag = found->AsBool();
        if (!flag) {
            throw BadArgument(std::string("argument must be true or false: ") + key);
        }
        return *flag;
    }

    // 值會直接放進查詢字串，所以只接受事先列好的選項，也避免亂值被當成參數注入
    std::optional<std::string> Choice(const char* key, std::initializer_list<std::string_view> allowed) const {
        const json::Value* found = value_.Find(key);
        if (!found) {
            return std::nullopt;
        }
        const std::string* text = found->AsString();
        for (const std::string_view option : allowed) {
            if (text && *text == option) {
                return *text;
            }
        }
        std::string options;
        for (const std::string_view option : allowed) {
            options += (options.empty() ? "" : ", ") + std::string(option);
        }
        throw BadArgument(std::string("argument ") + key + " must be one of: " + options);
    }

    bool Has(const char* key) const { return value_.Find(key) != nullptr; }

private:
    const json::Value& value_;
};

constexpr std::initializer_list<std::string_view> kButtons = {kButtonLeft, kButtonRight, kButtonMiddle};

ToolOutput Failure(std::string message) {
    ToolOutput output;
    output.isError = true;
    output.text = std::move(message);
    return output;
}

ToolOutput Text(std::string text) {
    ToolOutput output;
    output.text = std::move(text);
    return output;
}

// 對代理程式送一個請求，把回應轉成工具結果
ToolOutput Perform(const wchar_t* method, const char* path, const Query& query, std::string_view body = {}) {
    agent_client::AgentReply reply;
    std::string errorMessage;
    if (!agent_client::CallAgent(method, ToWide(path) + query.Text(), body, reply, errorMessage)) {
        return Failure(errorMessage);
    }
    return Text(std::string(reply.body.begin(), reply.body.end()));
}

ToolOutput PerformAction(const char* path, const Query& query, std::string_view body = {}) {
    ToolOutput output = Perform(L"POST", path, query, body);
    return output.isError ? output : Text("ok");
}

void AddButton(Query& query, const Arguments& arguments) {
    if (const std::optional<std::string> button = arguments.Choice("button", kButtons)) {
        query.Add(kButtonParameter, button->c_str());
    }
}

// x 與 y 要成對給；只給一個通常是模型漏填
void AddOptionalPoint(Query& query, const Arguments& arguments) {
    if (arguments.Has("x") != arguments.Has("y")) {
        throw BadArgument("x and y must be given together");
    }
    if (arguments.Has("x")) {
        query.Add(kPointXParameter, arguments.RequiredInteger("x")).Add(kPointYParameter, arguments.RequiredInteger("y"));
    }
}

ToolOutput SaveToFile(const std::vector<char>& png) {
    std::wstring path;
    const HRESULT result = SaveScreenshot(png, path);
    if (FAILED(result)) {
        return Failure(std::format("cannot save the screenshot (0x{:08X}); the user can switch the screenshot setting back to image", static_cast<unsigned long>(result)));
    }
    return Text("Screenshot saved as a PNG file; open it to see the screen: " + ToUtf8(path));
}

ToolOutput Screenshot(const Arguments&) {
    agent_client::AgentReply reply;
    std::string errorMessage;
    if (!agent_client::CallAgent(L"GET", ToWide(kScreenshotPath), {}, reply, errorMessage)) {
        return Failure(errorMessage);
    }
    // 設定在模擬器的設定面板改；每次都重讀，改了立刻生效
    if (ai_settings::ReadScreenshotDelivery() == ai_settings::ScreenshotDelivery::File) {
        return SaveToFile(reply.body);
    }
    ToolOutput output;
    output.png = std::move(reply.body);
    return output;
}

ToolOutput SessionInfo(const Arguments&) {
    return Perform(L"GET", kHealthPath, Query{});
}

ToolOutput LaunchProgram(const Arguments& arguments) {
    Query query;
    query.AddText(kLaunchFileParameter, arguments.RequiredString("file"));
    if (arguments.Has(kLaunchArgumentsParameter)) {
        query.AddText(kLaunchArgumentsParameter, arguments.RequiredString(kLaunchArgumentsParameter));
    }
    if (arguments.Has(kLaunchDirectoryParameter)) {
        query.AddText(kLaunchDirectoryParameter, arguments.RequiredString(kLaunchDirectoryParameter));
    }
    return Perform(L"POST", kLaunchPath, query);
}

ToolOutput ListJobs(const Arguments&) {
    return Perform(L"GET", kJobsPath, Query{});
}

ToolOutput EndJob(const Arguments& arguments) {
    Query query;
    query.Add(kJobIdParameter, arguments.RequiredInteger("id"));
    return PerformAction(kEndJobPath, query);
}

ToolOutput StartSimulatorTool(const Arguments& arguments) {
    const agent_client::StartOutcome outcome = agent_client::StartSimulator(arguments.Flag("minimized"));
    return outcome.ready ? Text(outcome.message) : Failure(outcome.message);
}

ToolOutput UiTree(const Arguments& arguments) {
    Query query;
    if (const std::optional<std::string> root = arguments.Choice(kTreeRootParameter, {kTreeRootForeground, kTreeRootDesktop})) {
        query.Add(kTreeRootParameter, root->c_str());
    }
    if (const std::optional<int> depth = arguments.OptionalInteger(kTreeDepthParameter)) {
        query.Add(kTreeDepthParameter, *depth);
    }
    return Perform(L"GET", kTreePath, query);
}

ToolOutput Click(const Arguments& arguments) {
    Query query;
    query.Add(kPointXParameter, arguments.RequiredInteger("x")).Add(kPointYParameter, arguments.RequiredInteger("y"));
    AddButton(query, arguments);
    if (arguments.Flag("double")) {
        query.Add(kClickCountParameter, 2);
    }
    return PerformAction(kClickPath, query);
}

ToolOutput Mouse(const Arguments& arguments) {
    Query query;
    const std::optional<std::string> action = arguments.Choice(kMouseActionParameter, {kMouseActionMove, kMouseActionDown, kMouseActionUp});
    if (!action) {
        throw BadArgument("missing argument: action");
    }
    query.Add(kMouseActionParameter, action->c_str());
    AddOptionalPoint(query, arguments);
    AddButton(query, arguments);
    return PerformAction(kMousePath, query);
}

ToolOutput Drag(const Arguments& arguments) {
    Query query;
    query.Add(kPointXParameter, arguments.RequiredInteger("x")).Add(kPointYParameter, arguments.RequiredInteger("y"));
    query.Add(kDragToXParameter, arguments.RequiredInteger("to_x")).Add(kDragToYParameter, arguments.RequiredInteger("to_y"));
    AddButton(query, arguments);
    return PerformAction(kDragPath, query);
}

ToolOutput Scroll(const Arguments& arguments) {
    Query query;
    if (const std::optional<int> vertical = arguments.OptionalInteger(kScrollVerticalParameter)) {
        query.Add(kScrollVerticalParameter, *vertical);
    }
    if (const std::optional<int> horizontal = arguments.OptionalInteger(kScrollHorizontalParameter)) {
        query.Add(kScrollHorizontalParameter, *horizontal);
    }
    AddOptionalPoint(query, arguments);
    return PerformAction(kScrollPath, query);
}

ToolOutput TypeText(const Arguments& arguments) {
    return PerformAction(kTypePath, Query{}, arguments.RequiredString("text"));
}

ToolOutput PressKeys(const Arguments& arguments) {
    Query query;
    if (const std::optional<std::string> mode = arguments.Choice(kKeyActionParameter, {kKeyActionPress, kKeyActionDown, kKeyActionUp})) {
        query.Add(kKeyActionParameter, mode->c_str());
    }
    if (const std::optional<int> hold = arguments.OptionalInteger(kKeyHoldParameter)) {
        query.Add(kKeyHoldParameter, *hold);
    }
    return PerformAction(kKeyPath, query, arguments.RequiredString("keys"));
}

ToolOutput Logout(const Arguments& arguments) {
    Query query;
    if (arguments.Flag("force")) {
        query.Add(kLogoutForceParameter, 1);
    }
    return PerformAction(kLogoutPath, query);
}

enum class ToolKind { ReadOnly, Action, Destructive };

struct ToolDefinition {
    const char* name;
    const char* description;
    const char* inputSchema;
    ToolKind kind;
    ToolOutput (*handler)(const Arguments&);
};

// 座標都是 Child Session 螢幕的像素，原點在左上角，與 screenshot 和 ui_tree 一致
const ToolDefinition kTools[] = {
    {"screenshot",
     "Capture the Child Session screen. Returned as an image, or as the path of a saved PNG to open when the user has chosen file delivery. "
     "Take one before acting and after each step to verify the result.",
     R"json({"type":"object","properties":{}})json", ToolKind::ReadOnly, Screenshot},
    {"ui_tree",
     "Outline of the UI controls (UI Automation) in the foreground window, one per line: Type \"name\" id=... @(x,y) WxH, where @(x,y) is the "
     "center to pass to click. Cheaper and more precise than guessing from a screenshot. Custom-drawn UI may be missing; fall back to the "
     "screenshot. Elevated windows are unreadable.",
     R"json({"type":"object","properties":{
       "root":{"type":"string","enum":["foreground","desktop"],"description":"foreground (default): the active window's controls. desktop: the top-level windows."},
       "depth":{"type":"integer","minimum":0,"maximum":30,"description":"How deep to descend. Default 12 for foreground, 2 for desktop."}}})json",
     ToolKind::ReadOnly, UiTree},
    {"click",
     "Click at a point in Child Session screen pixels (origin top-left, same space as screenshot and ui_tree).",
     R"json({"type":"object","properties":{
       "x":{"type":"integer"},"y":{"type":"integer"},
       "button":{"type":"string","enum":["left","right","middle"],"description":"Default left."},
       "double":{"type":"boolean","description":"Double click."}},"required":["x","y"]})json",
     ToolKind::Action, Click},
    {"mouse",
     "Move the pointer, or only press or release a button (compose custom gestures). down and up act at the pointer unless x and y are given.",
     R"json({"type":"object","properties":{
       "action":{"type":"string","enum":["move","down","up"]},"x":{"type":"integer"},"y":{"type":"integer"},
       "button":{"type":"string","enum":["left","right","middle"],"description":"Default left."}},"required":["action"]})json",
     ToolKind::Action, Mouse},
    {"drag",
     "Press the button at (x,y), move to (to_x,to_y) in steps, release. For dragging icons, sliders, selections and window edges.",
     R"json({"type":"object","properties":{
       "x":{"type":"integer"},"y":{"type":"integer"},"to_x":{"type":"integer"},"to_y":{"type":"integer"},
       "button":{"type":"string","enum":["left","right","middle"],"description":"Default left."}},"required":["x","y","to_x","to_y"]})json",
     ToolKind::Action, Drag},
    {"scroll",
     "Turn the mouse wheel, in notches (max 100). dy > 0 scrolls up, dx > 0 right. The wheel acts on the window under the pointer, so give x "
     "and y to point at the area to scroll.",
     R"json({"type":"object","properties":{"dy":{"type":"integer"},"dx":{"type":"integer"},"x":{"type":"integer"},"y":{"type":"integer"}}})json",
     ToolKind::Action, Scroll},
    {"type_text",
     "Type text into the focused control. Any characters, any language; unaffected by the keyboard layout and IME. Use this for text, "
     "press_keys only for shortcuts and function keys.",
     R"json({"type":"object","properties":{"text":{"type":"string"}},"required":["text"]})json", ToolKind::Action, TypeText},
    {"press_keys",
     "Press keys. Join keys pressed together with \u00B7 (CTRL\u00B7C, W\u00B7D); separate steps with a space or \u2192 (CTRL\u00B7A CTRL\u00B7C, "
     "WIN \u2192 ENTER). A single character is that key (Shift added automatically). Names: CTRL ALT SHIFT WIN ENTER ESC TAB SPACE BACKSPACE "
     "DELETE HOME END PGUP PGDN UP DOWN LEFT RIGHT F1-F12. These are physical keys, so an active Chinese IME captures letters; use type_text "
     "for text. Never send SHIFT alone (it toggles the IME). mode down/up presses or releases one step only; hold_ms (max 5000) keeps the keys down.",
     R"json({"type":"object","properties":{
       "keys":{"type":"string"},
       "mode":{"type":"string","enum":["press","down","up"],"description":"Default press."},
       "hold_ms":{"type":"integer","minimum":0,"maximum":5000}},"required":["keys"]})json",
     ToolKind::Action, PressKeys},
    {"launch_program",
     "Start a program, or open a file with its default app, inside the Child Session (never on the owner's desktop). Use it to run the software "
     "to debug or operate. Returns as soon as it is started with {\"ok\":true,\"pid\":N,\"job\":J} (pid and job are 0 when the system hands the file to a "
     "running program, which then cannot be tracked); use list_jobs to see whether it is still running; it does not wait for the program to exit or to show a window, so take a screenshot afterwards. file is a full path or a name "
     "on PATH; the owner's files are visible at the same paths. Working directory defaults to the file's folder. A program that requires "
     "administrator rights raises a UAC prompt that cannot be operated.",
     R"json({"type":"object","properties":{
       "file":{"type":"string","description":"Executable, document or URI to open."},
       "args":{"type":"string","description":"Command line arguments, quoted as Windows expects."},
       "dir":{"type":"string","description":"Working directory."}},"required":["file"]})json",
     ToolKind::Action, LaunchProgram},
    {"list_jobs",
     "Programs started with launch_program: id, pid, state (running, suspended while the user has paused AI control, or exited with exit_code) and "
     "seconds since start. Poll it to learn whether a long-running program has finished; launch_program itself never waits.",
     R"json({"type":"object","properties":{}})json", ToolKind::ReadOnly, ListJobs},
    {"end_job",
     "End a program started with launch_program, including the programs it started. Unsaved work in it is lost.",
     R"json({"type":"object","properties":{"id":{"type":"integer","description":"Job id from launch_program or list_jobs."}},"required":["id"]})json",
     ToolKind::Destructive, EndJob},
    {"session_info",
     "Child Session id and screen size. Also tells whether the agent is reachable.",
     R"json({"type":"object","properties":{}})json", ToolKind::ReadOnly, SessionInfo},
    {"start_simulator",
     "Open DesktopSimulator if it is not open and wait until the agent is reachable. Use it when another tool says there is no Child Session "
     "or the simulator is closed. Pass minimized to open its window minimized without taking focus, so the user's work is not interrupted. "
     "Normally nothing else is needed from the user; if it reports that Windows is asking for a password, tell the user and wait.",
     R"json({"type":"object","properties":{"minimized":{"type":"boolean","description":"Open the window minimized, without taking focus."}}})json",
     ToolKind::Action, StartSimulatorTool},
    {"logout",
     "Sign out of the Child Session, ending the agent and everything running in it. Only when the user wants the session closed; unsaved work "
     "is lost with force.",
     R"json({"type":"object","properties":{"force":{"type":"boolean","description":"Close programs that refuse to quit."}}})json",
     ToolKind::Destructive, Logout},
};

json::Value Annotations(ToolKind kind) {
    return json::Object{{"readOnlyHint", kind == ToolKind::ReadOnly},
                        {"destructiveHint", kind == ToolKind::Destructive},
                        {"openWorldHint", false}};
}

json::Value DescribeTool(const ToolDefinition& tool) {
    // 結構是本檔內固定的字串，解析失敗是寫錯了而不是執行期狀況；退回空結構讓伺服器仍可運作並讓測試看出來
    std::optional<json::Value> schema = json::Parse(tool.inputSchema);
    return json::Object{{"name", tool.name},
                        {"description", tool.description},
                        {"inputSchema", schema ? std::move(*schema) : json::Value(json::Object{})},
                        {"annotations", Annotations(tool.kind)}};
}

}  // namespace

json::Value ListTools() {
    json::Array tools;
    for (const ToolDefinition& tool : kTools) {
        tools.push_back(DescribeTool(tool));
    }
    return tools;
}

ToolOutput CallTool(const std::string& name, const json::Value& arguments) {
    for (const ToolDefinition& tool : kTools) {
        if (name != tool.name) {
            continue;
        }
        try {
            return tool.handler(Arguments(arguments));
        } catch (const BadArgument& problem) {
            return Failure(problem.what());
        }
    }
    return Failure("unknown tool: " + name);
}

}  // namespace mcp
