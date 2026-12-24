#pragma once

#include <windows.h>

#include <atomic>
#include <mutex>
#include <optional>

#include "GestureSender.h"
#include "TwoFingerGesture.h"

namespace simulator {

enum class TouchMode { Off, SingleFinger, PinchZoom, Rotate };

// 目前處理中的滑鼠訊息是系統由觸控升級來的（包含我們自己注入的觸控）
bool IsPromotedFromTouch();

// 取代 RDP 控制項內部輸入視窗（IHWindowClass，微軟的模擬器也是這樣做）的視窗程序，
// 把滑鼠轉成單指觸控注入（雙指手勢則交給 Child Session 內的代理程式）；真正的觸控與我們注入的觸控原樣放行，
// 由 RDP 控制項以 MS-RDPEI 轉送進 Child Session。
// 這個視窗屬於控制項自己的執行緒，視窗程序因此不在 UI 執行緒上執行。
class TouchController {
public:
    TouchController() = default;
    ~TouchController();

    TouchController(const TouchController&) = delete;
    TouchController& operator=(const TouchController&) = delete;

    // 建立虛擬觸控裝置。RDP 用戶端在連線時才偵測觸控裝置，所以必須早於連線呼叫
    HRESULT PrepareInjection();

    // 輸入視窗要連線後才存在；重新連線會建立新視窗，需再次呼叫
    HRESULT Attach(HWND inputWindow, HWND displayWindow);
    void Detach();

    // 啟用需要輸入視窗已掛接（單指另需注入已就緒），否則滑鼠會被吞掉卻沒有觸控；
    // 回傳 false 代表沒有改變狀態
    bool SetMode(TouchMode mode);
    TouchMode Mode() const { return m_mode; }
    bool IsEnabled() const { return m_mode != TouchMode::Off; }

    // 單指按住不動時由呼叫端定期呼叫，否則接觸點會被系統取消；沒有按著時不做事
    void KeepContactAlive();

    // 從外框滑入畫面，模擬實體裝置的邊緣手勢。座標是螢幕座標，只有單指模式有作用。
    // 游標進到畫面前不產生觸控；進入時在最靠近的邊緣像素按下，之後超出畫面的部分都停在邊緣
    void PressOnFrame(POINT position);
    void DragFromFrame(POINT position, const RECT& screen);
    void ReleaseFromFrame();

    // 目前模式下觸控點的游標
    HCURSOR TouchCursor(HWND window);

    // 雙指座標要換算成工作階段像素；解析度或方向改變時呼叫
    void SetSessionSize(SIZE session);

    // 雙指手勢的靶心位置改變時，以 PostMessage 通知 UI 執行緒，再用 GestureTargets 讀取（螢幕座標）
    void SetGestureNotification(HWND window, UINT message);
    std::optional<FingerPair> GestureTargets();

    // 注入失敗而自動退回滑鼠模式時，以 PostMessage 通知 UI 執行緒更新按鈕
    void SetAutoDisableNotification(HWND window, UINT message);

private:
    // 視窗程序在控制項的執行緒上，與 UI 執行緒的掛接、解除共用這份資料
    struct HookState {
        std::mutex mutex;
        TouchController* controller = nullptr;
        // 解除後仍保留，讓已經進入視窗程序的訊息還有原始程序可轉送
        WNDPROC originalProc = nullptr;
    };

    static LRESULT CALLBACK InputWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    // 回傳 true 代表訊息已處理，不再交給 RDP 控制項
    bool HandlePointerMessage(UINT message, WPARAM wParam);
    bool HandleLegacyMouseMessage(HWND window, UINT message, LPARAM lParam);
    bool HandleGestureMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    bool IsTwoFinger() const { return m_mode == TouchMode::PinchZoom || m_mode == TouchMode::Rotate; }
    void UpdateGesture(POINT screenPosition);
    void TurnGesture(WPARAM wParam);
    void PressGesture(POINT screenPosition);
    void ReleaseGesture();
    void HideGestureTargets();
    // 需持有 m_contactMutex
    FingerPair CurrentFingers() const;
    void NotifyGestureChanged() const;

    void BeginContact(POINT position);
    void UpdateContact(POINT position);
    void EndContact();
    // 需持有 m_contactMutex
    void DisableAfterInjectionFailure();
    HRESULT InjectContact(UINT32 pointerFlags, POINT position);

    HWND m_inputWindow = nullptr;
    std::atomic<TouchMode> m_mode{TouchMode::Off};
    bool m_injectionReady = false;
    HWND m_notifyWindow = nullptr;
    UINT m_notifyMessage = 0;

    HWND m_displayWindow = nullptr;
    HWND m_gestureWindow = nullptr;
    UINT m_gestureMessage = 0;
    // 以下雙指狀態同樣由 m_contactMutex 保護
    TwoFingerGesture m_gesture;
    SIZE m_sessionSize{};
    bool m_targetsVisible = false;
    GestureSender m_sender;
    // 外框滑入的狀態，只在 UI 執行緒上使用；有值代表按在外框上還沒放開
    std::optional<POINT> m_framePosition;
    bool m_frameSwipeStarted = false;

    // 控制項執行緒（畫面上）與 UI 執行緒（外框上）都會取游標
    std::mutex m_cursorMutex;
    HCURSOR m_cursor = nullptr;
    int m_cursorSize = 0;

    // UI 執行緒（切換開關）與控制項執行緒（輸入訊息）都會動到接觸狀態
    std::mutex m_contactMutex;
    bool m_contactDown = false;
    POINT m_lastPosition{};

    // 同一時間只會有一個 RDP 控制項，視窗程序需要靠它找回物件
    static HookState s_hook;
};

}  // namespace simulator
