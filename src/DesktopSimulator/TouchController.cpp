#include "TouchController.h"

#include <windowsx.h>

#include "AppConstants.h"
#include "ErrorText.h"

namespace simulator {
namespace {

constexpr UINT32 kContactDownFlags = POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;
constexpr UINT32 kContactUpdateFlags = POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;

// 觸控被系統升級成滑鼠訊息時，ExtraInfo 會帶這個簽章
bool IsPromotedFromTouch() {
    return (GetMessageExtraInfo() & kMouseExtraInfoSignatureMask) == kMouseExtraInfoTouchSignature;
}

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

POINTER_TOUCH_INFO MakeContact(UINT32 pointerFlags, POINT position) {
    POINTER_TOUCH_INFO contact{};
    contact.pointerInfo.pointerType = PT_TOUCH;
    contact.pointerInfo.pointerId = kSingleContactPointerId;
    contact.pointerInfo.pointerFlags = pointerFlags;
    contact.pointerInfo.ptPixelLocation = position;
    contact.touchMask = TOUCH_MASK_CONTACTAREA | TOUCH_MASK_ORIENTATION | TOUCH_MASK_PRESSURE;
    contact.rcContact = RECT{position.x - kTouchContactHalfSizePixels, position.y - kTouchContactHalfSizePixels,
                             position.x + kTouchContactHalfSizePixels, position.y + kTouchContactHalfSizePixels};
    contact.orientation = kTouchOrientationDegrees;
    contact.pressure = kTouchPressure;
    return contact;
}

}  // namespace

TouchController::HookState TouchController::s_hook;

TouchController::~TouchController() {
    Detach();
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

HRESULT TouchController::Attach(HWND inputWindow) {
    Detach();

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

    const std::lock_guard<std::mutex> lock(s_hook.mutex);
    // 重新連線時舊視窗可能已被控制項銷毀，視窗程序已隨視窗消失
    if (IsWindow(m_inputWindow)) {
        SetWindowLongPtrW(m_inputWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(s_hook.originalProc));
    }
    // 只解除物件，不清原始程序：已進入視窗程序、尚未轉送的訊息仍要用它
    s_hook.controller = nullptr;
    m_inputWindow = nullptr;
}

bool TouchController::SetEnabled(bool enabled) {
    if (enabled && (!m_injectionReady || m_inputWindow == nullptr)) {
        return false;
    }
    // 先關閉旗標再收尾：之後才進來的 BeginContact 會在鎖內看到已關閉而放棄
    m_enabled = enabled;
    if (!enabled) {
        EndContact();
    }
    return true;
}

void TouchController::SetAutoDisableNotification(HWND window, UINT message) {
    m_notifyWindow = window;
    m_notifyMessage = message;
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

    if (self != nullptr && self->m_enabled) {
        if (message == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT) {
            // 觸控沒有游標，統一顯示準心，不讓 RDP 套用遠端的游標形狀
            SetCursor(LoadCursorW(nullptr, IDC_CROSS));
            return TRUE;
        }
        const bool handled = IsPointerMessage(message)       ? self->HandlePointerMessage(message, wParam)
                             : IsLegacyMouseMessage(message) ? self->HandleLegacyMouseMessage(window, message, lParam)
                                                             : false;
        if (handled) {
            return 0;
        }
    }
    return CallWindowProcW(originalProc, window, message, wParam, lParam);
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

HRESULT TouchController::InjectContact(UINT32 pointerFlags, POINT position) {
    const POINTER_TOUCH_INFO contact = MakeContact(pointerFlags, position);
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
    m_enabled = false;
    if (m_notifyWindow != nullptr) {
        PostMessageW(m_notifyWindow, m_notifyMessage, 0, 0);
    }
}

void TouchController::BeginContact(POINT position) {
    const std::lock_guard<std::mutex> lock(m_contactMutex);
    // 輸入執行緒可能在關閉之前就讀到「已啟用」，進鎖後再確認一次
    if (!m_enabled) {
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
