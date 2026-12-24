#include "Routes.h"

#include <windows.h>

#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

#include "AgentConstants.h"
#include "AgentProtocol.h"
#include "ActivityTracker.h"
#include "AuthToken.h"
#include "BuildId.h"
#include "DesktopCapture.h"
#include "ErrorText.h"
#include "InputInjector.h"
#include "KeyboardInjector.h"
#include "PauseSwitch.h"
#include "ProgramJobs.h"
#include "ProgramLauncher.h"
#include "TouchInjector.h"
#include "UiTree.h"
#include "Utf8.h"

namespace agent {
namespace {

using namespace agent_protocol;

constexpr int kStatusOk = 200;
constexpr int kStatusBadRequest = 400;
constexpr int kStatusUnauthorized = 401;
constexpr int kStatusNotFound = 404;
constexpr int kStatusLocked = 423;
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

HttpResponse HandleActivity() {
    const Activity activity = ReadActivity();
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    return MakeResponse(kStatusOk, kJsonContentType,
                        std::format("{{\"{}\":\"{}\",\"{}\":{},\"{}\":{},\"{}\":\"{}\",\"{}\":{}}}", kActivityClientKey,
                                    EscapeJson(activity.client), kActivityIdleKey, activity.idleMilliseconds, kConfigSessionKey, session,
                                    kActivityBuildKey, OwnBuildId(), kActivityPausedKey, IsPaused()));
}

HttpResponse HandleScreenshot() {
    std::vector<BYTE> png;
    const HRESULT result = CaptureDesktopPng(png);
    if (FAILED(result)) {
        return ErrorResponse(kStatusServerError, "capture failed", result);
    }
    return HttpResponse{kStatusOk, kPngContentType, std::vector<char>(png.begin(), png.end())};
}

// 一組座標參數的讀取結果：沒給、給了一個合法的點、或格式不對（只給一半、不是整數）
enum class PointParse { Absent, Present, Malformed };

PointParse ReadPoint(const HttpRequest& request, const char* xName, const char* yName, ScreenPoint& point) {
    const bool hasX = request.query.count(xName) != 0;
    const bool hasY = request.query.count(yName) != 0;
    if (!hasX && !hasY) {
        return PointParse::Absent;
    }
    const std::optional<int> x = QueryInteger(request, xName);
    const std::optional<int> y = QueryInteger(request, yName);
    if (!x || !y) {
        return PointParse::Malformed;
    }
    point = {*x, *y};
    return PointParse::Present;
}

std::optional<MouseButton> ParseButton(const HttpRequest& request) {
    const auto found = request.query.find(kButtonParameter);
    if (found == request.query.end() || found->second == kButtonLeft) {
        return MouseButton::Left;
    }
    if (found->second == kButtonRight) {
        return MouseButton::Right;
    }
    return found->second == kButtonMiddle ? std::optional<MouseButton>(MouseButton::Middle) : std::nullopt;
}

HttpResponse MouseResult(HRESULT result, const char* operation) {
    if (result == E_INVALIDARG) {
        return ErrorResponse(kStatusBadRequest, "point is outside the screen, or count/amount is out of range");
    }
    return FAILED(result) ? ErrorResponse(kStatusServerError, std::string(operation) + " failed", result) : OkResponse();
}

HttpResponse HandleClick(const HttpRequest& request) {
    ScreenPoint point;
    const std::optional<MouseButton> button = ParseButton(request);
    const std::optional<int> count = request.query.count(kClickCountParameter) ? QueryInteger(request, kClickCountParameter) : 1;
    if (ReadPoint(request, kPointXParameter, kPointYParameter, point) != PointParse::Present || !button || !count) {
        return ErrorResponse(kStatusBadRequest, "usage: POST /click?x=<pixel>&y=<pixel>[&button=left|right|middle][&count=1-3]");
    }
    return MouseResult(ClickAt(point, *button, *count), "click");
}

HttpResponse HandleMouse(const HttpRequest& request) {
    const auto found = request.query.find(kMouseActionParameter);
    const std::string_view action = found == request.query.end() ? std::string_view{} : std::string_view{found->second};
    ScreenPoint point;
    const PointParse parse = ReadPoint(request, kPointXParameter, kPointYParameter, point);
    const std::optional<MouseButton> button = ParseButton(request);
    const std::optional<ScreenPoint> target = parse == PointParse::Present ? std::optional<ScreenPoint>(point) : std::nullopt;
    const bool isMove = action == kMouseActionMove;
    const bool isPress = action == kMouseActionDown || action == kMouseActionUp;
    // move 一定要有座標；down/up 沒給座標就在目前位置，所以只有 Malformed 一律拒絕
    if (parse == PointParse::Malformed || !button || (!isMove && !isPress) || (isMove && !target)) {
        return ErrorResponse(kStatusBadRequest,
                             "usage: POST /mouse?action=move&x=&y= or ?action=down|up[&x=&y=][&button=left|right|middle]");
    }
    return MouseResult(isMove ? MoveTo(*target) : SetButtonState(target, *button, action == kMouseActionDown), "mouse");
}

HttpResponse HandleDrag(const HttpRequest& request) {
    ScreenPoint from;
    ScreenPoint to;
    const std::optional<MouseButton> button = ParseButton(request);
    if (ReadPoint(request, kPointXParameter, kPointYParameter, from) != PointParse::Present ||
        ReadPoint(request, kDragToXParameter, kDragToYParameter, to) != PointParse::Present || !button) {
        return ErrorResponse(kStatusBadRequest, "usage: POST /drag?x=&y=&to_x=&to_y=[&button=left|right|middle]");
    }
    return MouseResult(Drag(from, to, *button), "drag");
}

HttpResponse HandleScroll(const HttpRequest& request) {
    ScreenPoint point;
    const PointParse parse = ReadPoint(request, kPointXParameter, kPointYParameter, point);
    const std::optional<int> horizontal = request.query.count(kScrollHorizontalParameter) ? QueryInteger(request, kScrollHorizontalParameter) : 0;
    const std::optional<int> vertical = request.query.count(kScrollVerticalParameter) ? QueryInteger(request, kScrollVerticalParameter) : 0;
    if (parse == PointParse::Malformed || !horizontal || !vertical) {
        return ErrorResponse(kStatusBadRequest, "usage: POST /scroll?dy=<notches>[&dx=<notches>][&x=&y=]; dy>0 scrolls up, dx>0 right");
    }
    return MouseResult(Scroll(parse == PointParse::Present ? std::optional<ScreenPoint>(point) : std::nullopt, *horizontal, *vertical),
                       "scroll");
}

std::optional<TouchPhase> ParseTouchPhase(const HttpRequest& request) {
    const auto found = request.query.find(kMouseActionParameter);
    if (found == request.query.end()) {
        return std::nullopt;
    }
    if (found->second == kMouseActionDown) {
        return TouchPhase::Down;
    }
    if (found->second == kMouseActionMove) {
        return TouchPhase::Move;
    }
    return found->second == kMouseActionUp ? std::optional<TouchPhase>(TouchPhase::Up) : std::nullopt;
}

HttpResponse HandleTouch(const HttpRequest& request) {
    const std::optional<TouchPhase> phase = ParseTouchPhase(request);
    ScreenPoint first;
    ScreenPoint second;
    if (!phase || ReadPoint(request, kPointXParameter, kPointYParameter, first) != PointParse::Present ||
        ReadPoint(request, kSecondPointXParameter, kSecondPointYParameter, second) != PointParse::Present) {
        return ErrorResponse(kStatusBadRequest, "usage: POST /touch?action=down|move|up&x=&y=&x2=&y2=");
    }
    return MouseResult(InjectTwoFingers(*phase, first, second), "touch");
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

HttpResponse HandleTree(const HttpRequest& request) {
    const auto rootFound = request.query.find(kTreeRootParameter);
    const std::string_view rootName = rootFound == request.query.end() ? std::string_view{kTreeRootForeground} : std::string_view{rootFound->second};
    if (rootName != kTreeRootForeground && rootName != kTreeRootDesktop) {
        return ErrorResponse(kStatusBadRequest, "usage: GET /tree[?root=foreground|desktop][&depth=<0-30>]");
    }
    TreeOptions options;
    options.root = rootName == kTreeRootDesktop ? TreeRoot::Desktop : TreeRoot::Foreground;
    const bool hasDepth = request.query.count(kTreeDepthParameter) != 0;
    const std::optional<int> depth = hasDepth ? QueryInteger(request, kTreeDepthParameter) : DefaultTreeDepth(options.root);
    if (!depth) {
        return ErrorResponse(kStatusBadRequest, "depth must be an integer");
    }
    options.maxDepth = *depth;

    std::string outline;
    const HRESULT result = DescribeUiTree(options, outline);
    if (result == E_INVALIDARG) {
        return ErrorResponse(kStatusBadRequest, "depth must be between 0 and 30");
    }
    if (result == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) {
        return ErrorResponse(kStatusNotFound, "no foreground window; try root=desktop");
    }
    return FAILED(result) ? ErrorResponse(kStatusServerError, "tree failed", result) : MakeResponse(kStatusOk, kTextContentType, outline);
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

std::optional<std::wstring> QueryWide(const HttpRequest& request, const char* name) {
    const auto found = request.query.find(name);
    return found == request.query.end() ? std::optional<std::wstring>(std::wstring{}) : DecodeUtf8(found->second);
}

HttpResponse HandleLaunch(const HttpRequest& request) {
    const std::optional<std::wstring> file = QueryWide(request, kLaunchFileParameter);
    const std::optional<std::wstring> arguments = QueryWide(request, kLaunchArgumentsParameter);
    const std::optional<std::wstring> directory = QueryWide(request, kLaunchDirectoryParameter);
    if (!file || file->empty() || !arguments || !directory) {
        return ErrorResponse(kStatusBadRequest, "usage: POST /launch?file=<path or name>[&args=<command line arguments>][&dir=<working directory>]");
    }
    DWORD processId = 0;
    HANDLE processHandle = nullptr;
    const HRESULT result = LaunchProgram(LaunchRequest{*file, *arguments, *directory}, processId, processHandle);
    if (result == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) || result == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)) {
        return ErrorResponse(kStatusNotFound, "file or directory not found; give a full path or a name on PATH");
    }
    if (FAILED(result)) {
        return ErrorResponse(kStatusServerError, "launch failed", result);
    }
    // 工作編號 0 表示沒有東西可追蹤（系統把檔案交給了既有的程序）
    const int jobId = TrackProgram(processHandle, *file);
    return MakeResponse(kStatusOk, kJsonContentType, std::format("{{\"ok\":true,\"pid\":{},\"job\":{}}}", processId, jobId));
}

std::string_view StateName(ProgramState state) {
    switch (state) {
        case ProgramState::Running: return "running";
        case ProgramState::Suspended: return "suspended";
        case ProgramState::Exited: return "exited";
    }
    return "running";
}

HttpResponse HandleJobs() {
    std::string body = "{\"jobs\":[";
    bool first = true;
    for (const ProgramInfo& program : ListPrograms()) {
        body += std::format("{}{{\"id\":{},\"pid\":{},\"file\":\"{}\",\"state\":\"{}\",\"seconds\":{}", first ? "" : ",", program.id,
                            program.processId, EscapeJson(EncodeUtf8(program.file)), StateName(program.state), program.elapsedMilliseconds / 1000);
        if (program.state == ProgramState::Exited) {
            body += std::format(",\"exit_code\":{}", static_cast<long>(program.exitCode));
        }
        body += "}";
        first = false;
    }
    return MakeResponse(kStatusOk, kJsonContentType, body + "]}");
}

HttpResponse HandleEndJob(const HttpRequest& request) {
    const std::optional<int> id = QueryInteger(request, kJobIdParameter);
    if (!id) {
        return ErrorResponse(kStatusBadRequest, "usage: POST /job/end?id=<job id from /jobs or launch>");
    }
    if (EndProgram(*id) == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) {
        return ErrorResponse(kStatusNotFound, "no such job");
    }
    return OkResponse();
}

HttpResponse HandleEndAllPrograms() {
    EndAllPrograms();
    return OkResponse();
}

HttpResponse HandlePause(const HttpRequest& request) {
    const std::optional<int> on = QueryInteger(request, kPauseOnParameter);
    if (!on || (*on != 0 && *on != 1)) {
        return ErrorResponse(kStatusBadRequest, "usage: POST /pause?on=1 or POST /pause?on=0");
    }
    SetPaused(*on == 1);
    // 暫停要讓 AI 已經啟動的程式也停下來；恢復時一併解凍
    if (*on == 1) {
        FreezePrograms();
    } else {
        ThawPrograms();
    }
    return OkResponse();
}

// 先把回應送出去再結束：處理常式返回後伺服器才寫回應，所以在另一條執行緒稍等再結束
HttpResponse HandleStop() {
    ThawPrograms();  // 代理程式結束後沒人能解凍，不能把程式留在凍結的狀態
    std::thread([] {
        Sleep(kStopDelayMilliseconds);
        ExitProcess(kExitSuccess);
    }).detach();
    return OkResponse();
}

HttpResponse RouteControlRequest(const HttpRequest& request) {
    if (request.method == kGet && request.path == kScreenshotPath) {
        return HandleScreenshot();
    }
    if (request.method == kPost && request.path == kClickPath) {
        return HandleClick(request);
    }
    if (request.method == kPost && request.path == kMousePath) {
        return HandleMouse(request);
    }
    if (request.method == kPost && request.path == kDragPath) {
        return HandleDrag(request);
    }
    if (request.method == kPost && request.path == kScrollPath) {
        return HandleScroll(request);
    }
    if (request.method == kGet && request.path == kTreePath) {
        return HandleTree(request);
    }
    if (request.method == kPost && request.path == kTypePath) {
        return HandleType(request);
    }
    if (request.method == kPost && request.path == kKeyPath) {
        return HandleKey(request);
    }
    if (request.method == kPost && request.path == kLaunchPath) {
        return HandleLaunch(request);
    }
    if (request.method == kGet && request.path == kJobsPath) {
        return HandleJobs();
    }
    if (request.method == kPost && request.path == kEndJobPath) {
        return HandleEndJob(request);
    }
    if (request.method == kPost && request.path == kLogoutPath) {
        return HandleLogout(request);
    }
    return ErrorResponse(kStatusNotFound, "no such route");
}

}  // namespace

HttpResponse RouteRequest(const HttpRequest& request, const std::string& token) {
    if (!IsAuthorized(request.authorization, token)) {
        return ErrorResponse(kStatusUnauthorized, "missing or wrong token");
    }
    if (request.method == kGet && request.path == kHealthPath) {
        return HandleHealth();
    }
    if (request.method == kGet && request.path == kActivityPath) {
        return HandleActivity();
    }
    // 暫停與結束是使用者踩煞車，不算 AI 的操作，也不受暫停影響（否則暫停了就沒辦法恢復）
    if (request.method == kPost && request.path == kPausePath) {
        return HandlePause(request);
    }
    if (request.method == kPost && request.path == kStopPath) {
        return HandleStop();
    }
    if (request.method == kPost && request.path == kEndAllProgramsPath) {
        return HandleEndAllPrograms();
    }
    // 雙指手勢是使用者在模擬器上操作：不受「暫停 AI」影響，也不記為 AI 操作
    if (request.method == kPost && request.path == kTouchPath) {
        return HandleTouch(request);
    }
    // 暫停中的請求直接拒絕，也不記為操作，光暈與標章不會亮起
    if (IsPaused()) {
        return ErrorResponse(kStatusLocked,
                             "The user paused AI control. Stop, tell the user, and wait; do not try another way around it. "
                             "They resume it from the DesktopSimulator toolbar.");
    }
    // 模擬器每隔一會兒就問 /health 與 /activity，那不是 AI 在操作，不能算進去；其餘路由都算一次操作。
    // 開始與結束各記一次：伺服器一次只處理一個請求，長時間的操作（例如打很長的字）做完時才不會顯得「早就閒置了」
    RecordActivity(request.client);
    HttpResponse response = RouteControlRequest(request);
    RecordActivity(request.client);
    return response;
}

}  // namespace agent
