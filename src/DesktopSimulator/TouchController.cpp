#include "TouchController.h"

#include <windowsx.h>

#include <algorithm>

#include "AppConstants.h"
#include "Dpi.h"
#include "ErrorText.h"
#include "TouchContact.h"
#include "TouchTarget.h"

namespace simulator {
namespace {

bool IsMousePointer(WPARAM wParam) {
    POINTER_INPUT_TYPE type = PT_POINTER;
    return GetPointerType(GET_POINTERID_WPARAM(wParam), &type) && type == PT_MOUSE;
}

bool IsPointerMessage(UINT message) {
    return message >= WM_POINTERUPDATE && message <= WM_POINTERHWHEEL;
}

bool IsLegacyMouseMessage(UINT message) {
    return message >= WM_MOUSEFIRST && message <= WM_MOUSELAST;
}

}  // namespace

// 觸控被系統升級成滑鼠訊息時，ExtraInfo 會帶這個簽章
bool IsPromotedFromTouch() {
    return (GetMessageExtraInfo() & kMouseExtraInfoSignatureMask) == kMouseExtraInfoTouchSignature;
}

TouchController::HookState TouchController::s_hook;

TouchController::~TouchController() {
    Detach();
    if (m_cursor != nullptr) {
        DestroyCursor(m_cursor);
    }
}

HRESULT TouchController::PrepareInjection() {
    if (m_injectionReady) {
        return S_OK;
    }
    // 每個處理序只需初始化一次；不顯示系統的接觸點回饋，之後由我們自己繪製
    if (!InitializeTouchInjection(kMaxTouchContacts, TOUCH_FEEDBACK_NONE)) {
        return Traced(LastErrorAsHResult(), L"InitializeTouchInjection");
    }
    m_injectionReady = true;
    return S_OK;
}

HRESULT TouchController::Attach(HWND inputWindow, HWND displayWindow) {
    Detach();
    m_displayWindow = displayWindow;

    // 持鎖換程序：控制項執行緒一進到我們的視窗程序就會等鎖，等到原始程序存好才往下走，
    // 不會看到「已換程序、卻還沒有原始程序可轉送」的空檔
    const std::lock_guard<std::mutex> lock(s_hook.mutex);
    // 視窗在控制項的執行緒上，SetWindowSubclass 只能用在同一執行緒，所以直接換視窗程序
    SetLastError(ERROR_SUCCESS);
    const LONG_PTR previous =
        SetWindowLongPtrW(inputWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&TouchController::InputWindowProc));
    if (previous == 0) {
        return Traced(LastErrorAsHResult(), L"SetWindowLongPtr(GWLP_WNDPROC)");
    }
    s_hook.originalProc = reinterpret_cast<WNDPROC>(previous);
    s_hook.controller = this;
    m_inputWindow = inputWindow;
    return S_OK;
}

void TouchController::Detach() {
    if (m_inputWindow == nullptr) {
        return;
    }
    EndContact();
    ReleaseGesture();
    HideGestureTargets();

    const std::lock_guard<std::mutex> lock(s_hook.mutex);
    // 重新連線時舊視窗可能已被控制項銷毀，視窗程序已隨視窗消失
    if (IsWindow(m_inputWindow)) {
        SetWindowLongPtrW(m_inputWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(s_hook.originalProc));
    }
    // 只解除物件，不清原始程序：已進入視窗程序、尚未轉送的訊息仍要用它
    s_hook.controller = nullptr;
    m_inputWindow = nullptr;
}

bool TouchController::SetMode(TouchMode mode) {
    const bool needsInjection = mode == TouchMode::SingleFinger && !m_injectionReady;
    if (mode != TouchMode::Off && (needsInjection || m_inputWindow == nullptr)) {
        return false;
    }
    // 先換模式再收尾：之後才進來的 BeginContact 會在鎖內看到已換掉而放棄
    m_mode = mode;
    EndContact();
    ReleaseGesture();
    HideGestureTargets();
    if (IsTwoFinger()) {
        const std::lock_guard<std::mutex> lock(m_contactMutex);
        m_gesture.Reset(mode == TouchMode::Rotate ? GestureKind::Rotate : GestureKind::PinchZoom);
    }
    return true;
}

void TouchController::SetAutoDisableNotification(HWND window, UINT message) {
    m_notifyWindow = window;
    m_notifyMessage = message;
    m_sender.Start(window, message);
}

LRESULT CALLBACK TouchController::InputWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    TouchController* self = nullptr;
    WNDPROC originalProc = nullptr;
    {
        const std::lock_guard<std::mutex> lock(s_hook.mutex);
        self = s_hook.controller;
        originalProc = s_hook.originalProc;
    }
    if (originalProc == nullptr) {
        // 正常流程不會發生：掛接完成前這裡會等鎖
        return DefWindowProcW(window, message, wParam, lParam);
    }

    if (self != nullptr && self->IsEnabled()) {
        if (message == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT) {
            // 不讓 RDP 套用遠端的游標形狀：單指以圓點當游標，雙指的圓點由靶心視窗畫，游標藏起來
            SetCursor(self->TouchCursor(window));
            return TRUE;
        }
        bool handled = false;
        if (self->IsTwoFinger()) {
            handled = self->HandleGestureMessage(window, message, wParam, lParam);
        } else if (IsPointerMessage(message)) {
            handled = self->HandlePointerMessage(message, wParam);
        } else if (IsLegacyMouseMessage(message)) {
            handled = self->HandleLegacyMouseMessage(window, message, lParam);
        }
        if (handled) {
            return 0;
        }
    }
    return CallWindowProcW(originalProc, window, message, wParam, lParam);
}

void TouchController::PressOnFrame(POINT position) {
    if (m_mode == TouchMode::SingleFinger) {
        m_framePosition = position;
        m_frameSwipeStarted = false;
    }
}

void TouchController::DragFromFrame(POINT position, const RECT& screen) {
    if (!m_framePosition) {
        return;
    }
    const auto clampToScreen = [&screen](POINT point) {
        return POINT{std::clamp(point.x, screen.left, screen.right - 1), std::clamp(point.y, screen.top, screen.bottom - 1)};
    };
    if (!m_frameSwipeStarted && PtInRect(&screen, position)) {
        // 邊緣手勢要從最外緣開始才會被辨識，所以先按在進入前那一點的邊緣投影上
        BeginContact(clampToScreen(*m_framePosition));
        m_frameSwipeStarted = true;
    }
    if (m_frameSwipeStarted) {
        UpdateContact(clampToScreen(position));
    }
    m_framePosition = position;
}

void TouchController::ReleaseFromFrame() {
    if (m_frameSwipeStarted) {
        EndContact();
    }
    m_framePosition.reset();
    m_frameSwipeStarted = false;
}

HCURSOR TouchController::TouchCursor(HWND window) {
    if (IsTwoFinger()) {
        return nullptr;
    }
    const std::lock_guard<std::mutex> lock(m_cursorMutex);
    const int size = ScaleDips(kGestureTargetDips, DpiOfWindow(window));
    if (size != m_cursorSize) {
        if (m_cursor != nullptr) {
            DestroyCursor(m_cursor);
        }
        m_cursor = CreateTouchTargetCursor(size);
        m_cursorSize = size;
    }
    // 畫不出圓點時仍要看得到游標
    return m_cursor != nullptr ? m_cursor : LoadCursorW(nullptr, IDC_ARROW);
}

bool TouchController::HandlePointerMessage(UINT message, WPARAM wParam) {
    // 觸控與觸控筆（包含我們自己注入的）直接放行給 RDP
    if (!IsMousePointer(wParam)) {
        return false;
    }

    // 進入、離開與滾輪沒有對應的單指觸控動作，直接吞掉，遠端才不會收到滑鼠事件
    if (message == WM_POINTERENTER || message == WM_POINTERLEAVE || message == WM_POINTERWHEEL ||
        message == WM_POINTERHWHEEL) {
        return true;
    }
    const bool isContactMessage =
        message == WM_POINTERDOWN || message == WM_POINTERUPDATE || message == WM_POINTERUP;
    if (!isContactMessage) {
        // 啟用、擷取變更等其餘訊息交給預設處理
        return false;
    }

    POINTER_INFO info{};
    if (!GetPointerInfo(GET_POINTERID_WPARAM(wParam), &info)) {
        // 讀不到位置就不要吞掉，避免滑鼠完全失靈
        TraceFailure(L"GetPointerInfo", LastErrorAsHResult());
        return false;
    }

    switch (message) {
        case WM_POINTERDOWN:
            if (info.pointerFlags & POINTER_FLAG_FIRSTBUTTON) {
                BeginContact(info.ptPixelLocation);
            }
            break;
        case WM_POINTERUPDATE:
            UpdateContact(info.ptPixelLocation);
            break;
        default:
            EndContact();
            break;
    }
    // 吞掉，系統才不會把它升級成滑鼠訊息送給遠端
    return true;
}

bool TouchController::HandleLegacyMouseMessage(HWND window, UINT message, LPARAM lParam) {
    // 觸控結束時系統會把邏輯游標搬到觸控點，並送一個由觸控升級來的滑鼠訊息。
    // 觸控本身走 WM_POINTER，不需要它；放行的話 RDP 會當成真滑鼠轉給遠端
    if (IsPromotedFromTouch()) {
        return true;
    }

    POINT position{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    ClientToScreen(window, &position);
    switch (message) {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            // 快速的第二下點擊系統送的是雙擊訊息，必須和按下同樣處理
            SetCapture(window);
            BeginContact(position);
            break;
        case WM_MOUSEMOVE:
            UpdateContact(position);
            break;
        case WM_LBUTTONUP:
            EndContact();
            if (GetCapture() == window) {
                ReleaseCapture();
            }
            break;
        default:
            // 右鍵、中鍵、滾輪等沒有單指觸控對應，吞掉以免漏進遠端
            break;
    }
    return true;
}

bool TouchController::HandleGestureMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (IsPointerMessage(message)) {
        // 實體觸控照常交給 RDP
        if (!IsMousePointer(wParam)) {
            return false;
        }
        POINTER_INFO info{};
        if (!GetPointerInfo(GET_POINTERID_WPARAM(wParam), &info)) {
            TraceFailure(L"GetPointerInfo", LastErrorAsHResult());
            return false;
        }
        switch (message) {
            case WM_POINTERDOWN:
                if (info.pointerFlags & POINTER_FLAG_FIRSTBUTTON) {
                    // 滾輪訊息送給焦點視窗（Windows 8.1），吞掉按下後要自己取得焦點
                    SetFocus(window);
                    PressGesture(info.ptPixelLocation);
                }
                return true;
            case WM_POINTERUPDATE:
                UpdateGesture(info.ptPixelLocation);
                return true;
            case WM_POINTERUP:
                ReleaseGesture();
                return true;
            case WM_POINTERWHEEL:
                TurnGesture(wParam);
                return true;
            case WM_POINTERLEAVE:
                HideGestureTargets();
                return true;
            case WM_POINTERENTER:
            case WM_POINTERHWHEEL:
                return true;
            default:
                return false;
        }
    }
    if (!IsLegacyMouseMessage(message)) {
        return false;
    }
    if (IsPromotedFromTouch()) {
        return true;
    }
    POINT position{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    ClientToScreen(window, &position);
    switch (message) {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            SetFocus(window);
            SetCapture(window);
            PressGesture(position);
            break;
        case WM_MOUSEMOVE:
            UpdateGesture(position);
            break;
        case WM_LBUTTONUP:
            ReleaseGesture();
            if (GetCapture() == window) {
                ReleaseCapture();
            }
            break;
        case WM_MOUSEWHEEL:
            TurnGesture(wParam);
            break;
        default:
            break;
    }
    return true;
}

void TouchController::SetSessionSize(SIZE session) {
    const std::lock_guard<std::mutex> lock(m_contactMutex);
    m_sessionSize = session;
}

void TouchController::SetGestureNotification(HWND window, UINT message) {
    m_gestureWindow = window;
    m_gestureMessage = message;
}

FingerPair TouchController::CurrentFingers() const {
    return m_gesture.Fingers(m_sessionSize);
}

std::optional<FingerPair> TouchController::GestureTargets() {
    const std::lock_guard<std::mutex> lock(m_contactMutex);
    RECT display{};
    if (!m_targetsVisible || !GetClientRect(m_displayWindow, &display) || m_sessionSize.cx <= 0 ||
        m_sessionSize.cy <= 0) {
        return std::nullopt;
    }
    const auto toScreen = [&](POINT point) {
        POINT screen{MulDiv(point.x, display.right, m_sessionSize.cx), MulDiv(point.y, display.bottom, m_sessionSize.cy)};
        ClientToScreen(m_displayWindow, &screen);
        return screen;
    };
    const FingerPair fingers = CurrentFingers();
    return FingerPair{toScreen(fingers.first), toScreen(fingers.second)};
}

void TouchController::UpdateGesture(POINT screenPosition) {
    {
        const std::lock_guard<std::mutex> lock(m_contactMutex);
        RECT display{};
        POINT position = screenPosition;
        if (!GetClientRect(m_displayWindow, &display) || display.right <= 0 || display.bottom <= 0 ||
            !ScreenToClient(m_displayWindow, &position)) {
            return;
        }
        // 畫面由 SmartSizing 縮放到承載視窗，按比例換回工作階段像素
        m_gesture.MoveTo(POINT{MulDiv(position.x, m_sessionSize.cx, display.right),
                               MulDiv(position.y, m_sessionSize.cy, display.bottom)});
        m_targetsVisible = true;
        m_sender.Move(CurrentFingers());
    }
    NotifyGestureChanged();
}

void TouchController::TurnGesture(WPARAM wParam) {
    {
        const std::lock_guard<std::mutex> lock(m_contactMutex);
        m_gesture.Turn(static_cast<double>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA);
        m_sender.Move(CurrentFingers());
    }
    NotifyGestureChanged();
}

void TouchController::PressGesture(POINT screenPosition) {
    UpdateGesture(screenPosition);
    const std::lock_guard<std::mutex> lock(m_contactMutex);
    if (IsTwoFinger()) {
        m_sender.Press(CurrentFingers());
    }
}

void TouchController::ReleaseGesture() {
    const std::lock_guard<std::mutex> lock(m_contactMutex);
    m_sender.Release();
}

void TouchController::HideGestureTargets() {
    {
        const std::lock_guard<std::mutex> lock(m_contactMutex);
        m_targetsVisible = false;
    }
    NotifyGestureChanged();
}

void TouchController::NotifyGestureChanged() const {
    if (m_gestureWindow != nullptr) {
        PostMessageW(m_gestureWindow, m_gestureMessage, 0, 0);
    }
}

HRESULT TouchController::InjectContact(UINT32 pointerFlags, POINT position) {
    const POINTER_TOUCH_INFO contact = MakeTouchContact(kSingleContactPointerId, pointerFlags, position);
    DWORD error = ERROR_SUCCESS;
    for (int attempt = 0; attempt < kInjectRetryCount; ++attempt) {
        if (InjectTouchInput(1, &contact)) {
            return S_OK;
        }
        error = GetLastError();
        if (error != ERROR_NOT_READY) {
            break;
        }
        // 上一個 frame 還沒處理完，文件要求重送同一個 frame
        Sleep(kInjectRetryDelayMilliseconds);
    }
    return Traced(HRESULT_FROM_WIN32(error), L"InjectTouchInput");
}

void TouchController::DisableAfterInjectionFailure() {
    m_mode = TouchMode::Off;
    if (m_notifyWindow != nullptr) {
        PostMessageW(m_notifyWindow, m_notifyMessage, 0, 0);
    }
}

void TouchController::BeginContact(POINT position) {
    const std::lock_guard<std::mutex> lock(m_contactMutex);
    // 輸入執行緒可能在關閉之前就讀到「已啟用」，進鎖後再確認一次
    if (m_mode != TouchMode::SingleFinger) {
        return;
    }
    const HRESULT result = InjectContact(kContactDownFlags, position);
    m_contactDown = SUCCEEDED(result);
    m_lastPosition = position;
    if (FAILED(result)) {
        // 注入不可用時繼續吞掉滑鼠只會讓使用者點了沒反應，退回滑鼠模式
        DisableAfterInjectionFailure();
    }
}

void TouchController::UpdateContact(POINT position) {
    const std::lock_guard<std::mutex> lock(m_contactMutex);
    if (!m_contactDown) {
        return;
    }
    const HRESULT result = InjectContact(kContactUpdateFlags, position);
    if (SUCCEEDED(result)) {
        m_lastPosition = position;
    } else if (result != HRESULT_FROM_WIN32(ERROR_NOT_READY)) {
        // 其他失敗時系統已取消接觸點，繼續送更新只會得到「參數無效」，直接結束這次觸控
        m_contactDown = false;
    }
}

void TouchController::KeepContactAlive() {
    POINT position{};
    {
        const std::lock_guard<std::mutex> lock(m_contactMutex);
        position = m_lastPosition;
    }
    // 沒有按著時 UpdateContact 自己會略過
    UpdateContact(position);
}

void TouchController::EndContact() {
    const std::lock_guard<std::mutex> lock(m_contactMutex);
    if (!m_contactDown) {
        return;
    }
    // 放開時的座標必須與上一次更新相同，否則注入失敗並取消接觸點
    const HRESULT result = InjectContact(POINTER_FLAG_UP, m_lastPosition);
    // 重試後仍未就緒時接觸點還在系統裡，保留狀態讓下一次放開或更新再試
    if (result != HRESULT_FROM_WIN32(ERROR_NOT_READY)) {
        m_contactDown = false;
    }
}

}  // namespace simulator
