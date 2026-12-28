#include "MainWindow.h"

#include "CustomResolution.h"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <format>

#include "AgentBrake.h"
#include "AiAgentSetup.h"
#include "Dialog.h"
#include "AiSettings.h"
#include "SessionGuard.h"
#include "SettingsContent.h"
#include "StartupAppsSuppression.h"
#include "StartupAppsWatchdog.h"
#include "AppConstants.h"
#include "ChildSessionSetup.h"
#include "EmbeddedTools.h"
#include "ReloginOffer.h"
#include "DoubleBuffer.h"
#include "Dpi.h"
#include "ErrorText.h"
#include "Prerequisites.h"
#include "Resource.h"
#include "ScreenCapture.h"
#include "Theme.h"
#include "UiFont.h"
#include "Localization.h"

namespace simulator {
namespace {

// 沒有標題列與邊框；WS_MINIMIZEBOX 讓工作列按鈕可以切換最小化。
// 用戶區由子控制項（RDP）覆蓋，繪製時要排除，避免閃爍
constexpr DWORD kMainWindowStyle = WS_POPUP | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
constexpr DWORD kMainWindowExStyle = WS_EX_APPWINDOW;

// 建立時的暫用尺寸，之後由 SizeWindowForSession 決定實際大小與位置
constexpr int kInitialWindowSize = 100;

// 觸控注入失敗而自動退回滑鼠模式時，由控制項執行緒通知 UI 執行緒更新按鈕
constexpr UINT kTouchAutoDisabledMessage = WM_APP + 1;
constexpr UINT kActivityChangedMessage = WM_APP + 2;
constexpr UINT kGestureChangedMessage = WM_APP + 4;
constexpr UINT kUpdateCheckedMessage = WM_APP + 5;

// 依需要的尺寸從資源挑出最合適的那一張；載入失敗時回傳空值，系統會改用預設圖示
HICON LoadAppIcon(HINSTANCE instance, int width, int height) {
    const HANDLE icon = LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, width, height, LR_DEFAULTCOLOR);
    if (icon == nullptr) {
        TraceFailure(L"LoadImage(app icon)", LastErrorAsHResult());
    }
    return static_cast<HICON>(icon);
}

const wchar_t* DescribePrerequisite(PrerequisiteStatus status) {
    switch (status) {
        case PrerequisiteStatus::RemoteDesktopDisabled:
            return Text(TextId::StatusRemoteDesktopDisabled);
        case PrerequisiteStatus::ChildSessionsDisabled:
            return Text(TextId::StatusChildSessionsDisabled);
        case PrerequisiteStatus::CheckFailed:
        case PrerequisiteStatus::Satisfied:
            break;
    }
    return Text(TextId::StatusPrerequisiteCheckFailed);
}

std::wstring AppendDetail(std::wstring status, const std::wstring& detail) {
    if (!detail.empty()) {
        status += Text(TextId::StatusDetailSeparator);
        status += detail;
    }
    return status;
}

POINT PointFromLParam(LPARAM lParam) {
    return POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
}

bool Contains(const RECT& bounds, POINT position) {
    return PtInRect(&bounds, position) != FALSE;
}

RECT WorkAreaOf(HWND window) {
    MONITORINFO monitorInfo{};
    monitorInfo.cbSize = sizeof(monitorInfo);
    if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitorInfo)) {
        TraceFailure(L"GetMonitorInfo", LastErrorAsHResult());
        return RECT{};
    }
    return monitorInfo.rcWork;
}

// 螢幕大於工作區時等比例縮小，由 RDP 的 SmartSizing 負責縮放畫面
double FitScale(const SIZE& session, int availableWidth, int availableHeight) {
    const double widthScale = static_cast<double>(availableWidth) / session.cx;
    const double heightScale = static_cast<double>(availableHeight) / session.cy;
    return std::clamp(std::min(widthScale, heightScale), kMinFitScale, 1.0);
}

// 把 position 限制在 [minimum, maximum]；範圍反過來（空間不夠）時取 minimum
int ClampPosition(int position, int minimum, int maximum) {
    return std::clamp(position, minimum, std::max(minimum, maximum));
}

}  // namespace

MainWindow::~MainWindow() {
    ReleaseStatusFont();
}

HRESULT MainWindow::Create(HINSTANCE instance, int showCommand) {
    if (!RegisterWindowClass(instance)) {
        return Traced(LastErrorAsHResult(), L"RegisterClassEx");
    }

    const HWND createdWindow = CreateWindowExW(kMainWindowExStyle, kMainWindowClassName, kMainWindowTitle,
                                               kMainWindowStyle, 0, 0, kInitialWindowSize, kInitialWindowSize, nullptr,
                                               nullptr, instance, this);
    if (createdWindow == nullptr) {
        m_window = nullptr;
        return Traced(LastErrorAsHResult(), L"CreateWindowEx");
    }

    SizeWindowForSession();
    ShowWindow(m_window, showCommand);
    m_toolbarWindow.Show();
    UpdateWindow(m_window);
    StartSession();
    return S_OK;
}

bool MainWindow::RegisterWindowClass(HINSTANCE instance) {
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &ForwardWindowMessage<MainWindow>;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hIcon = LoadAppIcon(instance, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
    windowClass.hIconSm = LoadAppIcon(instance, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));
    windowClass.lpszClassName = kMainWindowClassName;
    return RegisterClassExW(&windowClass) != 0;
}

LRESULT MainWindow::HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            return OnCreate();
        case WM_NCHITTEST:
            return OnNcHitTest(PointFromLParam(lParam));
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                OnSize();
            }
            return 0;
        case WM_MOVE:
            DockToolbar();
            return 0;
        case kRelaunchPendingMessage:
            m_relaunchPending = true;
            return 0;
        case kGestureChangedMessage:
            ApplyGestureTargets();
            return 0;
        case kActivityChangedMessage:
            ApplyActivity();
            return 0;
        case kUpdateCheckedMessage:
            m_settingsWindow.RefreshIfOpen();
            return 0;
        case kTouchAutoDisabledMessage:
            m_touch.SetMode(TouchMode::Off);
            ShowTouchMode();
            return 0;
        case WM_SETFOCUS:
            // 點外框或從別的程式切回來時，鍵盤都該直接進遠端，不必再點一次畫面
            m_rdpHost.FocusInput();
            return 0;
        case WM_HOTKEY:
            if (wParam == kDisableTouchHotkeyId && m_touch.IsEnabled()) {
                ToggleTouchMode(m_touch.Mode());
            } else if (wParam == kPauseAiHotkeyId) {
                TogglePauseAi();
            }
            return 0;
        case WM_ERASEBKGND:
            // WM_PAINT 整面重畫，不先擦除以免閃爍
            return 1;
        case WM_PAINT:
            OnPaint();
            return 0;
        case WM_CAPTURECHANGED:
            m_touch.ReleaseFromFrame();
            return 0;
        case WM_MOUSEMOVE:
            // 滑入時注入的觸控會再升級成滑鼠訊息，不能當成使用者的移動
            if (IsPromotedFromTouch()) {
                return 0;
            }
            OnMouseMove(PointFromLParam(lParam));
            return 0;
        case WM_MOUSELEAVE:
            OnMouseLeave();
            return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            if (!IsPromotedFromTouch()) {
                OnLeftButtonDown(PointFromLParam(lParam));
            }
            return 0;
        case WM_LBUTTONUP:
            if (IsPromotedFromTouch()) {
                return 0;
            }
            OnLeftButtonUp(PointFromLParam(lParam));
            return 0;
        case WM_DPICHANGED:
            OnDpiChanged(*reinterpret_cast<const RECT*>(lParam));
            return 0;
        case WM_TIMER:
            if (wParam == kShutdownGuardTimerId) {
                ProtectSessionFromShutdown();
                UpdateShutdownBlockReason();
                return 0;
            }
            if (wParam == kContactKeepAliveTimerId) {
                m_touch.KeepContactAlive();
                return 0;
            }
            if (wParam == kConnectRetryTimerId) {
                KillTimer(m_window, kConnectRetryTimerId);
                ConnectToSession();
                return 0;
            }
            if (wParam == kStartupRestoreTimerId) {
                RestoreStartupApps();
                return 0;
            }
            return DefWindowProcW(window, message, wParam, lParam);
        case WM_DESTROY:
            OnDestroy();
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

LRESULT MainWindow::OnCreate() {
    RecreateStatusFont();
    // 沒有工具列只是少了按鈕，仍可由工作列關閉；原因已由 Traced 記錄
    m_toolbarWindow.Create(GetModuleHandleW(nullptr), m_window,
                           [this](ToolbarCommand command) { ExecuteCommand(command); });
    m_toolbarWindow.SetToggled(ToolbarCommand::AiAgent, IsAiAgentInstalled());
    // 按鈕亮起代表登入工作已安裝；實際狀態以排程器為準，不另外記一份，設定視窗每次重讀後同步
    m_settingsWindow.SetReloadedHandler([this] { m_toolbarWindow.SetToggled(ToolbarCommand::AiAgent, IsAiAgentInstalled()); });
    // 沒有提示只是看不出誰在操作，不影響其餘功能；原因已由 Traced 記錄
    m_activityOverlay.Create(GetModuleHandleW(nullptr), m_window);
    m_activityMonitor.Start(m_window, kActivityChangedMessage);
    // 沒有計時器只是少了關機防護；原因已由 Traced 記錄
    Traced(SetTimer(m_window, kShutdownGuardTimerId, kShutdownGuardIntervalMilliseconds, nullptr) != 0 ? S_OK : LastErrorAsHResult(),
           L"SetTimer(shutdown guard)");
    // 沒有清單只是無法切換解析度；原因已由 Traced 記錄
    m_resolutionList.Create(GetModuleHandleW(nullptr), m_window);
    m_zoomList.Create(GetModuleHandleW(nullptr), m_window);
    // 失敗只代表觸控不可用，不影響其餘功能；原因已由 Traced 記錄
    m_touch.PrepareInjection();
    m_touch.SetAutoDisableNotification(m_window, kTouchAutoDisabledMessage);
    m_touch.SetGestureNotification(m_window, kGestureChangedMessage);
    m_gestureOverlay.Create(GetModuleHandleW(nullptr), m_window);
    if (!RegisterHotKey(m_window, kDisableTouchHotkeyId, kDisableTouchHotkeyModifiers, kDisableTouchHotkeyKey)) {
        // 別的程式佔用了這組按鍵；沒有逃生熱鍵時仍可用工具列按鈕關閉觸控
        TraceFailure(L"RegisterHotKey", LastErrorAsHResult());
    }
    if (!RegisterHotKey(m_window, kPauseAiHotkeyId, kPauseAiHotkeyModifiers, kPauseAiHotkeyKey)) {
        TraceFailure(L"RegisterHotKey(pause AI)", LastErrorAsHResult());
    }
    const HRESULT result = m_rdpHost.Create(m_window, *this);
    if (FAILED(result)) {
        m_statusText = FormatText(TextId::StatusInitFailedFormat, FormatHResult(result));
    }
    return 0;
}

// 外框以外都是裝置的邊框，按住就能拖曳視窗；Windows 實體鍵與螢幕要自己收滑鼠
LRESULT MainWindow::OnNcHitTest(POINT screenPosition) const {
    POINT position = screenPosition;
    ScreenToClient(m_window, &position);
    const SkinLayout layout = ComputeLayout();
    // 觸控模式下外框不拖動視窗，按住外框是從邊緣滑入的起點
    if (m_touch.IsEnabled() || Contains(layout.windowsButton, position) || Contains(layout.screen, position)) {
        return HTCLIENT;
    }
    return HTCAPTION;
}

SkinLayout MainWindow::ComputeLayout() const {
    RECT client{};
    if (!GetClientRect(m_window, &client)) {
        TraceFailure(L"GetClientRect", LastErrorAsHResult());
    }
    return ComputeSkinLayout(client, DpiOfWindow(m_window), m_profile.CurrentOrientation());
}

void MainWindow::OnSize() {
    m_rdpHost.MoveTo(ComputeLayout().screen);
    ApplyWindowShape();
    DockToolbar();
    InvalidateRect(m_window, nullptr, FALSE);
}

// 視窗外形裁成圓角，沒有外框的視窗才不會露出方角
void MainWindow::ApplyWindowShape() {
    RECT client{};
    GetClientRect(m_window, &client);
    const HRGN region = CreateSkinRegion(client, DpiOfWindow(m_window));
    // 設定成功後區域歸系統所有，不可再刪除
    if (region == nullptr || SetWindowRgn(m_window, region, TRUE) == 0) {
        TraceFailure(L"SetWindowRgn", LastErrorAsHResult());
        if (region != nullptr) {
            DeleteObject(region);
        }
    }
}

void MainWindow::DockToolbar() {
    RECT bounds{};
    if (!GetWindowRect(m_window, &bounds)) {
        TraceFailure(L"GetWindowRect", LastErrorAsHResult());
        return;
    }
    m_toolbarWindow.DockTo(bounds, DpiOfWindow(m_window));
    PlaceActivityOverlay();
}

// 光暈與標章蓋在螢幕區上，所以要用螢幕座標
void MainWindow::PlaceActivityOverlay() {
    RECT screen = ComputeLayout().screen;
    POINT topLeft{screen.left, screen.top};
    POINT bottomRight{screen.right, screen.bottom};
    if (!ClientToScreen(m_window, &topLeft) || !ClientToScreen(m_window, &bottomRight)) {
        TraceFailure(L"ClientToScreen(activity overlay)", LastErrorAsHResult());
        return;
    }
    m_activityOverlay.Place(RECT{topLeft.x, topLeft.y, bottomRight.x, bottomRight.y}, DpiOfWindow(m_window));
}

// 設定可以隨時關掉提示，所以每次狀態改變時才讀一次設定
void MainWindow::ApplyActivity() {
    const ActivityState state = m_activityMonitor.Latest();
    // 代理程式上線或離線時，設定視窗裡的狀態列也要跟著變
    m_settingsWindow.RefreshIfOpen();
    m_toolbarWindow.SetToggled(ToolbarCommand::PauseAi, state.paused);
    if (state.active && ai_settings::ReadActivityOverlayEnabled()) {
        m_activityOverlay.Show(state.client);
    } else {
        m_activityOverlay.Hide();
    }
    OfferAgentUpdateIfOutdated(state);
}

// 模擬器更新後會自動換掉解出的工具，但 Child Session 裡已經在跑的代理程式是舊的，要重新登入才會換。
// AI 正在操作時不問：登出會中斷它手上的工作。要等登入完成才問：啟動當下畫面還在連線，
// 這時跳對話框使用者看不出在問什麼，也可能還找不到 Child Session。
// 只有對話框真的顯示過才算問過；沒問成（例如那一刻查不到 Child Session）下次狀態變動或登入完成時再試
void MainWindow::OfferAgentUpdateIfOutdated(const ActivityState& state) {
    const bool agentRunning = state.runningSession.has_value();
    if (m_agentUpdateOffered || !agentRunning || state.active || !m_rdpHost.IsConnected() || !m_loginComplete ||
        state.agentBuild == EmbeddedAgentBuildId()) {
        return;
    }
    m_agentUpdateOffered = OfferRelogin(m_window, TextId::AgentOutdatedBody);
}

void MainWindow::OnPaint() {
    PaintDoubleBuffered(m_window, [this](HDC deviceContext, const RECT& client) {
        const SkinLayout layout = ComputeLayout();
        PaintSkin(deviceContext, client, layout, DpiOfWindow(m_window), m_windowsButton);
        PaintStatus(deviceContext, layout.screen);
    });
}

void MainWindow::PaintStatus(HDC deviceContext, const RECT& screen) const {
    const HGDIOBJ font = m_statusFont != nullptr ? m_statusFont : GetStockObject(DEFAULT_GUI_FONT);
    const HGDIOBJ previousFont = SelectObject(deviceContext, font);
    SetBkMode(deviceContext, TRANSPARENT);
    SetTextColor(deviceContext, kStatusTextColor);
    const int margin = ScaleDips(kStatusHorizontalMarginDips, DpiOfWindow(m_window));
    RECT textBounds = screen;
    textBounds.left += margin;
    textBounds.right -= margin;
    // DT_VCENTER 只對單行有效，多行要先量出高度再自己置中
    const UINT format = DT_CENTER | DT_WORDBREAK | DT_NOPREFIX;
    RECT measured = textBounds;
    DrawTextW(deviceContext, m_statusText.c_str(), static_cast<int>(m_statusText.size()), &measured,
              format | DT_CALCRECT);
    const int textHeight = measured.bottom - measured.top;
    textBounds.top += std::max(0L, (textBounds.bottom - textBounds.top - textHeight) / 2);
    DrawTextW(deviceContext, m_statusText.c_str(), static_cast<int>(m_statusText.size()), &textBounds, format);
    SelectObject(deviceContext, previousFont);
}

void MainWindow::OnDpiChanged(const RECT& suggestedBounds) {
    RecreateStatusFont();
    SetWindowPos(m_window, nullptr, suggestedBounds.left, suggestedBounds.top,
                 suggestedBounds.right - suggestedBounds.left, suggestedBounds.bottom - suggestedBounds.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    // 系統建議的大小只是依比例換算，實際尺寸仍要依工作階段解析度與工作區重算
    SizeWindowForSession();
}

void MainWindow::ProtectSessionFromShutdown() {
    if (!ai_settings::ReadSessionShutdownBlocked()) {
        return;
    }
    const std::optional<session_guard::ChildSessionInfo> session = session_guard::FindChildSession();
    if (session && session->signedIn) {
        m_shutdownGuard.Apply(session->id);
    }
}

// 提升權限的行程與 SYSTEM 行程動不了權杖，擋不住它們發起的關機。補一道網：登記阻擋原因後，不管誰發起關機，
// 主機這邊都會停在「有程式還在使用中」的畫面，可以取消。使用者自己關主機時也會看到這個畫面
void MainWindow::UpdateShutdownBlockReason() {
    const bool wanted = m_loginComplete && ai_settings::ReadSessionShutdownBlocked();
    if (wanted == m_shutdownBlockActive) {
        return;
    }
    const BOOL changed = wanted ? ShutdownBlockReasonCreate(m_window, Text(TextId::ShutdownBlockReason))
                                : ShutdownBlockReasonDestroy(m_window);
    if (changed) {
        m_shutdownBlockActive = wanted;
    } else {
        Traced(LastErrorAsHResult(), L"ShutdownBlockReason");
    }
}

void MainWindow::OnDestroy() {
    KillTimer(m_window, kShutdownGuardTimerId);
    KillTimer(m_window, kConnectRetryTimerId);
    m_loginComplete = false;
    UpdateShutdownBlockReason();
    RestoreStartupApps();
    m_activityMonitor.Stop();
    UnregisterHotKey(m_window, kDisableTouchHotkeyId);
    UnregisterHotKey(m_window, kPauseAiHotkeyId);
    // ActiveX 必須在訊息迴圈結束、OLE 反初始化之前釋放
    m_rdpHost.Destroy();
    PostQuitMessage(0);
}

void MainWindow::InvalidateWindowsButton() {
    const SkinLayout layout = ComputeLayout();
    InvalidateRect(m_window, &layout.windowsButton, FALSE);
}

void MainWindow::DragFromFrame(POINT position) {
    RECT screen = ComputeLayout().screen;
    MapWindowPoints(m_window, nullptr, reinterpret_cast<POINT*>(&screen), 2);
    ClientToScreen(m_window, &position);
    m_touch.DragFromFrame(position, screen);
}

void MainWindow::OnMouseMove(POINT position) {
    DragFromFrame(position);
    if (!m_trackingMouseLeave) {
        TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, m_window, 0};
        m_trackingMouseLeave = TrackMouseEvent(&tracking) != FALSE;
    }
    const bool hot = Contains(ComputeLayout().windowsButton, position);
    if (hot != m_windowsButton.hot) {
        m_windowsButton.hot = hot;
        InvalidateWindowsButton();
    }
}

void MainWindow::OnMouseLeave() {
    m_trackingMouseLeave = false;
    if (m_windowsButton.hot) {
        m_windowsButton.hot = false;
        InvalidateWindowsButton();
    }
}

void MainWindow::OnLeftButtonDown(POINT position) {
    const SkinLayout layout = ComputeLayout();
    if (!Contains(layout.windowsButton, position)) {
        if (m_touch.Mode() == TouchMode::SingleFinger && !Contains(layout.screen, position)) {
            POINT screenPosition = position;
            ClientToScreen(m_window, &screenPosition);
            SetCapture(m_window);
            // 擷取中畫面不會再收到 WM_SETCURSOR，這裡先換成圓點
            SetCursor(m_touch.TouchCursor(m_window));
            m_touch.PressOnFrame(screenPosition);
        }
        return;
    }
    m_windowsButton.pressed = true;
    SetCapture(m_window);
    InvalidateWindowsButton();
}

void MainWindow::OnLeftButtonUp(POINT position) {
    if (!m_windowsButton.pressed) {
        // 放掉擷取會觸發 WM_CAPTURECHANGED，在那裡結束滑入
        if (GetCapture() == m_window) {
            ReleaseCapture();
        }
        return;
    }
    m_windowsButton.pressed = false;
    if (GetCapture() == m_window) {
        ReleaseCapture();
    }
    InvalidateWindowsButton();
    if (Contains(ComputeLayout().windowsButton, position)) {
        // 按鍵只會送給有焦點的控制項，所以先把焦點交過去。
        // 失敗原因已由 Traced 記錄；按鍵沒送達時畫面本身就看得出來
        m_rdpHost.FocusInput();
        m_rdpHost.PressWindowsKey();
    }
}

void MainWindow::ExecuteCommand(ToolbarCommand command) {
    switch (command) {
        case ToolbarCommand::Close:
            // 走一般的關閉流程，讓 ActiveX 在訊息迴圈結束前正常釋放
            PostMessageW(m_window, WM_CLOSE, 0, 0);
            break;
        case ToolbarCommand::Minimize:
            ShowWindow(m_window, SW_MINIMIZE);
            break;
        case ToolbarCommand::Topmost:
            ToggleTopmost();
            break;
        case ToolbarCommand::Touch:
            ToggleTouchMode(TouchMode::SingleFinger);
            break;
        case ToolbarCommand::PinchZoom:
            ToggleTouchMode(TouchMode::PinchZoom);
            break;
        case ToolbarCommand::RotateGesture:
            ToggleTouchMode(TouchMode::Rotate);
            break;
        case ToolbarCommand::RotateClockwise:
            ChangeProfile([](DisplayProfile& profile) { profile.RotateClockwise(); });
            break;
        case ToolbarCommand::RotateCounterClockwise:
            ChangeProfile([](DisplayProfile& profile) { profile.RotateCounterClockwise(); });
            break;
        case ToolbarCommand::Resolution:
            ChooseResolution();
            break;
        case ToolbarCommand::Zoom:
            ChooseZoom();
            break;
        case ToolbarCommand::Screenshot:
            CaptureScreenshot();
            break;
        case ToolbarCommand::PauseAi:
            TogglePauseAi();
            break;
        case ToolbarCommand::AiAgent:
        case ToolbarCommand::Settings:
            ShowSettings();
            break;
    }
}

// 按鈕的亮起以代理程式回報的狀態為準（見 ApplyActivity），所以這裡只送出要求；
// 代理程式沒在跑時沒有東西可暫停，不送
void MainWindow::TogglePauseAi() {
    const ActivityState state = m_activityMonitor.Latest();
    if (state.runningSession) {
        RequestAgentPause(!state.paused);
    }
}

void MainWindow::ToggleTopmost() {
    const bool enable = !m_topmost;
    if (!SetWindowPos(m_window, enable ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                      SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE)) {
        TraceFailure(L"SetWindowPos(topmost)", LastErrorAsHResult());
        return;
    }
    m_topmost = enable;
    // 工具列是擁有者視窗之外的獨立視窗，要一起切換才不會被其他視窗蓋住
    m_toolbarWindow.SetTopmost(enable);
    m_toolbarWindow.SetToggled(ToolbarCommand::Topmost, enable);
}

void MainWindow::CaptureScreenshot() {
    // 沒有連線時沒有畫面可截；成功時檔案出現在桌面即是結果，不另外提示，失敗才說明
    if (!m_rdpHost.IsConnected()) {
        return;
    }
    const HRESULT result = SaveWindowToDesktop(m_rdpHost.WindowHandle(), m_profile.SessionSize());
    if (FAILED(result)) {
        const std::wstring text = FormatText(TextId::ScreenshotFailedFormat, FormatHResult(result));
        MessageBoxW(m_window, text.c_str(), kMainWindowTitle, MB_OK | MB_ICONWARNING);
    }
}

// 「AI 操控」與齒輪開同一個設定視窗：目前設定只有 AI 操控一類，之後有別的類別再分頁
void MainWindow::ShowSettings() {
    const HRESULT result = m_settingsWindow.Show(m_window, std::wstring(Text(TextId::TooltipSettings)),
                                                 [this] {
                                                     return BuildSettingsSections(m_window, m_activityMonitor.Latest(), m_updateChecker.Latest(),
                                                                                  [this] { m_updateChecker.Check(m_window, kUpdateCheckedMessage); });
                                                 });
    if (FAILED(result)) {
        TraceFailure(L"SettingsWindow::Show", result);
    }
}

void MainWindow::AttachTouchToSession() {
    const HWND inputWindow = m_rdpHost.FindInputWindow();
    if (inputWindow == nullptr) {
        // 觸控不可用，不影響其餘功能
        TraceFailure(L"FindInputWindow", E_FAIL);
        return;
    }
    // 失敗原因已由 Traced 記錄
    m_touch.SetSessionSize(m_profile.SessionSize());
    m_touch.Attach(inputWindow, m_rdpHost.WindowHandle());
}

void MainWindow::ToggleTouchMode(TouchMode mode) {
    const bool enable = m_touch.Mode() != mode;
    const bool isTwoFinger = mode == TouchMode::PinchZoom || mode == TouchMode::Rotate;
    // 雙指手勢由 Child Session 內的代理程式送出，沒在跑就先處理它
    if (enable && isTwoFinger && m_loginComplete && !m_activityMonitor.Latest().runningSession) {
        OfferGestureSetup();
        return;
    }
    // 尚未連線或注入不可用時維持原狀，按鈕也不亮起
    if (!m_touch.SetMode(enable ? mode : TouchMode::Off)) {
        return;
    }
    ShowTouchMode();
    if (enable && isTwoFinger) {
        // 滾輪要送到遠端畫面
        m_rdpHost.FocusInput();
    }
}

void MainWindow::ShowTouchMode() {
    const TouchMode mode = m_touch.Mode();
    m_toolbarWindow.SetToggled(ToolbarCommand::Touch, mode == TouchMode::SingleFinger);
    m_toolbarWindow.SetToggled(ToolbarCommand::PinchZoom, mode == TouchMode::PinchZoom);
    m_toolbarWindow.SetToggled(ToolbarCommand::RotateGesture, mode == TouchMode::Rotate);
    // 雙指的保活由 GestureSender 自己做，這裡只管單指
    if (mode != TouchMode::SingleFinger) {
        KillTimer(m_window, kContactKeepAliveTimerId);
    } else if (SetTimer(m_window, kContactKeepAliveTimerId, kContactKeepAliveMilliseconds, nullptr) == 0) {
        TraceFailure(L"SetTimer(contact keep alive)", LastErrorAsHResult());
    }
}

void MainWindow::ApplyGestureTargets() {
    const std::optional<FingerPair> targets = m_touch.GestureTargets();
    if (targets) {
        m_gestureOverlay.Show(targets->first, targets->second, DpiOfWindow(m_window));
    } else {
        m_gestureOverlay.Hide();
    }
}

void MainWindow::OfferGestureSetup() {
    if (!IsAiAgentInstalled()) {
        const ConfirmDialogContent question{Text(TextId::GestureSetupHeading), Text(TextId::GestureSetupBody),
                                            Text(TextId::AiAgentActionInstall), Text(TextId::DialogCancel)};
        if (!ShowConfirmDialog(m_window, question)) {
            return;
        }
        const HRESULT result = InstallAiAgent();
        if (FAILED(result)) {
            const std::wstring text = FormatText(TextId::AiAgentFailedFormat, FormatHResult(result));
            MessageBoxW(m_window, text.c_str(), kMainWindowTitle, MB_OK | MB_ICONWARNING);
            return;
        }
        m_toolbarWindow.SetToggled(ToolbarCommand::AiAgent, true);
    }
    OfferRelogin(m_window, TextId::ReloginBody);
}

void MainWindow::ChooseResolution() {
    std::vector<ListItem> items;
    for (std::size_t index = 0; index < kDisplayPresets.size(); ++index) {
        items.push_back(ListItem{DescribePreset(kDisplayPresets[index]), index == m_profile.PresetIndex()});
    }
    // 清單尾端：上次的自訂值（有的話），再來是開對話框的項目
    const std::optional<DisplayPreset> custom = LoadCustomPreset();
    if (custom) {
        items.push_back(ListItem{DescribePreset(*custom), !m_profile.PresetIndex().has_value()});
    }
    items.push_back(ListItem{Text(TextId::CustomResolutionItem), false});

    const RECT buttonBounds = m_toolbarWindow.ScreenBoundsOf(ToolbarCommand::Resolution);
    m_resolutionList.Show(std::move(items), buttonBounds, DpiOfWindow(m_window), [this, custom](std::size_t itemIndex) {
        if (itemIndex < kDisplayPresets.size()) {
            ChangeProfile([itemIndex](DisplayProfile& profile) { profile.SelectPreset(itemIndex); });
        } else if (custom && itemIndex == kDisplayPresets.size()) {
            ChangeToCustom(*custom);
        } else if (const auto entered = PromptCustomPreset(m_window, custom.value_or(m_profile.Preset()))) {
            ChangeToCustom(*entered);
        }
    });
}

void MainWindow::ChangeToCustom(const DisplayPreset& preset) {
    ChangeProfile([&preset](DisplayProfile& profile) { profile.SelectCustom(preset); });
}

void MainWindow::ChooseZoom() {
    std::vector<ListItem> items;
    items.push_back(ListItem{Text(TextId::ZoomFit), !m_zoom.has_value()});
    for (const double level : kZoomLevels) {
        items.push_back(ListItem{std::format(L"{}%", std::lround(level * 100)), m_zoom == level});
    }

    const RECT buttonBounds = m_toolbarWindow.ScreenBoundsOf(ToolbarCommand::Zoom);
    m_zoomList.Show(std::move(items), buttonBounds, DpiOfWindow(m_window), [this](std::size_t itemIndex) {
        // 第 0 項是「符合螢幕」，其後依序對應 kZoomLevels
        m_zoom = itemIndex == 0 ? std::nullopt : std::optional<double>(kZoomLevels[itemIndex - 1]);
        SizeWindowForSession();
    });
}

// 先讓遠端套用新設定，成功才改變外框；失敗就維持原設定，外框與遠端才不會對不上
void MainWindow::ChangeProfile(const std::function<void(DisplayProfile&)>& change) {
    const DisplayProfile previous = m_profile;
    change(m_profile);

    if (m_rdpHost.IsConnected()) {
        const HRESULT result = m_rdpHost.UpdateDisplay(m_profile.ToSessionDisplay());
        if (FAILED(result)) {
            m_profile = previous;
            const std::wstring text = FormatText(TextId::ResolutionChangeFailedFormat, FormatHResult(result));
            MessageBoxW(m_window, text.c_str(), kMainWindowTitle, MB_OK | MB_ICONWARNING);
            return;
        }
    }
    m_touch.SetSessionSize(m_profile.SessionSize());
    SizeWindowForSession();
    // 旋轉會改變 Windows 實體鍵與前鏡頭所在的邊
    InvalidateRect(m_window, nullptr, FALSE);
}

// 視窗大小由工作階段解析度加上兩側外框決定，超過工作區（含右側工具列）時等比例縮小。
// 第一次放在工作區正中央，之後以目前的中心為準，旋轉時才像裝置原地轉動
void MainWindow::SizeWindowForSession() {
    const UINT dpi = DpiOfWindow(m_window);
    const SIZE session = m_profile.SessionSize();
    const RECT work = WorkAreaOf(m_window);
    const int toolbarReserve = ToolbarWindow::ReservedWidth(dpi);
    const SIZE chrome = SkinChromeSize(dpi, m_profile.CurrentOrientation());

    // 使用者選的比例不能大過螢幕放得下的上限，否則視窗會超出工作區
    const double scale = std::min(FitScale(session, work.right - work.left - chrome.cx - toolbarReserve,
                                           work.bottom - work.top - chrome.cy),
                                  m_zoom.value_or(1.0));
    const int width = static_cast<int>(session.cx * scale) + chrome.cx;
    const int height = static_cast<int>(session.cy * scale) + chrome.cy;

    RECT current{};
    GetWindowRect(m_window, &current);
    const POINT center = m_hasBeenPlaced
                             ? POINT{(current.left + current.right) / 2, (current.top + current.bottom) / 2}
                             : POINT{(work.left + work.right - toolbarReserve) / 2, (work.top + work.bottom) / 2};
    const int left = ClampPosition(center.x - width / 2, work.left, work.right - toolbarReserve - width);
    const int top = ClampPosition(center.y - height / 2, work.top, work.bottom - height);

    SetWindowPos(m_window, nullptr, left, top, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    m_hasBeenPlaced = true;
}

void MainWindow::StartSession() {
    if (!m_rdpHost.IsCreated()) {
        ShowStatus(m_statusText);
        return;
    }

    const PrerequisiteStatus prerequisites = CheckPrerequisites();
    if (prerequisites == PrerequisiteStatus::ChildSessionsDisabled) {
        if (!EnableChildSessionsWithConsent()) {
            return;
        }
    } else if (prerequisites != PrerequisiteStatus::Satisfied) {
        ShowStatus(DescribePrerequisite(prerequisites));
        return;
    }

    ShowStatus(Text(TextId::StatusConnecting));
    ConnectToSession();
}

void MainWindow::ConnectToSession() {
    SuppressStartupAppsIfNeeded();
    const SIZE session = m_profile.SessionSize();
    const HRESULT result = m_rdpHost.ConnectToChildSession(session.cx, session.cy);
    if (FAILED(result)) {
        RestoreStartupApps();
        ShowStatus(FormatText(TextId::StatusConnectFailedFormat, FormatHResult(result), LastFailedOperation()));
    }
}

void MainWindow::SuppressStartupAppsIfNeeded() {
    if (!ai_settings::ReadStartupAppsBlocked()) {
        return;
    }
    // 已登入的 Child Session 不會再跑一次啟動階段，重新連上去沒有東西要擋
    const std::optional<session_guard::ChildSessionInfo> existing = session_guard::FindChildSession();
    if (existing && existing->signedIn) {
        return;
    }
    if (SUCCEEDED(BeginStartupAppsSuppression())) {
        m_startupAppsSuppressed = true;
        if (!m_startupWatchdogLaunched) {
            // 失敗只是當機時要等下次啟動才補還原；原因已由 Traced 記錄
            m_startupWatchdogLaunched = SUCCEEDED(LaunchStartupAppsWatchdog());
        }
        SetTimer(m_window, kStartupRestoreTimerId, kStartupSuppressionLimitMilliseconds, nullptr);
    }
}

void MainWindow::RestoreStartupApps() {
    if (!m_startupAppsSuppressed) {
        return;
    }
    KillTimer(m_window, kStartupRestoreTimerId);
    EndStartupAppsSuppression();
    m_startupAppsSuppressed = false;
}

// 回傳 true 表示已啟用、可以接著連線；否則已把原因顯示在狀態文字
bool MainWindow::EnableChildSessionsWithConsent() {
    const SetupResult setup = OfferChildSessionSetup(m_window);
    switch (setup.outcome) {
        case SetupOutcome::Enabled:
            return true;
        case SetupOutcome::Failed:
            ShowStatus(FormatText(TextId::ChildSessionSetupFailedFormat, FormatHResult(setup.error)));
            return false;
        case SetupOutcome::Declined:
            break;
    }
    ShowStatus(Text(TextId::StatusChildSessionsDisabled));
    return false;
}

void MainWindow::ShowStatus(std::wstring text) {
    m_statusText = std::move(text);
    m_rdpHost.SetVisible(false);
    InvalidateRect(m_window, nullptr, FALSE);
}

void MainWindow::RecreateStatusFont() {
    ReleaseStatusFont();
    m_statusFont = CreateMessageFont(DpiOfWindow(m_window), kStatusFontScalePercent);
    InvalidateRect(m_window, nullptr, FALSE);
}

void MainWindow::ReleaseStatusFont() {
    if (m_statusFont != nullptr) {
        DeleteObject(m_statusFont);
        m_statusFont = nullptr;
    }
}

void MainWindow::OnConnecting() {
    ShowStatus(Text(TextId::StatusConnecting));
}

void MainWindow::OnConnected() {
    // 登入完成前畫面是黑的，等 OnLoginComplete 再顯示
}

void MainWindow::OnLoginComplete() {
    m_loginComplete = true;
    m_connectRetries = 0;
    UpdateShutdownBlockReason();
    if (m_startupAppsSuppressed) {
        // 登入完成後 explorer 還要幾秒才開始跑啟動項目，等它跑完（或確定被擋掉）再還原
        SetTimer(m_window, kStartupRestoreTimerId, kStartupSettleMilliseconds, nullptr);
    }
    m_statusText.clear();
    m_rdpHost.SetVisible(true);
    // 連線時只能指定寬高，實體尺寸與縮放要登入後才能補上
    m_rdpHost.UpdateDisplay(m_profile.ToSessionDisplay());
    // 控制項的輸入視窗連線後才存在
    AttachTouchToSession();
    OfferAgentUpdateIfOutdated(m_activityMonitor.Latest());
}

void MainWindow::OnDisconnected(long reason) {
    const bool hadLoggedIn = m_loginComplete;
    m_loginComplete = false;
    UpdateShutdownBlockReason();
    RestoreStartupApps();
    m_touch.Detach();
    if (reason == kDisconnectReasonRemoteByUser || m_relaunchPending || m_rdpHost.DisconnectedBecauseOfLogoff()) {
        // Child Session 被登出（使用者自己、管理員、系統或別的程式），或我們為了重新登入而登出，沒有錯誤需要呈現，
        // 模擬器也沒有可用的畫面，直接結束。
        // 事件在 ActiveX 內部觸發，用 WM_CLOSE 非同步關閉，不在事件中拆除控制項
        PostMessageW(m_window, WM_CLOSE, 0, 0);
        return;
    }
    if (!hadLoggedIn && reason == kDisconnectReasonConnectionFailed && m_connectRetries < kConnectRetryLimit) {
        // 服務或 Child Session 剛啟用時第一次連線偶爾會失敗，過幾秒再試通常就好；重試期間維持「連線中」
        ++m_connectRetries;
        ShowStatus(Text(TextId::StatusConnecting));
        SetTimer(m_window, kConnectRetryTimerId, kConnectRetryDelayMilliseconds, nullptr);
        return;
    }
    const std::wstring codes = std::format(L"{}/{}", reason, m_rdpHost.ExtendedDisconnectCode());
    ShowStatus(AppendDetail(FormatText(TextId::StatusDisconnectedFormat, codes),
                            m_rdpHost.DescribeDisconnectReason(reason)));
}

void MainWindow::OnFatalError(long errorCode) {
    ShowStatus(FormatText(TextId::StatusFatalErrorFormat, errorCode));
}

void MainWindow::OnLogonError(long errorCode) {
    if (errorCode == kLogonNotificationContinueLogon) {
        // 進度通知，緊接著就會登入完成；顯示成錯誤只會讓狀態文字閃一下
        return;
    }
    ShowStatus(FormatText(TextId::StatusLogonErrorFormat, errorCode));
}

}  // namespace simulator
