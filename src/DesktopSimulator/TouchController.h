#pragma once

#include <windows.h>

#include <atomic>
#include <mutex>

namespace simulator {

// 取代 RDP 控制項內部輸入視窗（IHWindowClass，微軟的模擬器也是這樣做）的視窗程序，
// 把滑鼠轉成單指觸控注入；真正的觸控與我們注入的觸控原樣放行，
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
    HRESULT Attach(HWND inputWindow);
    void Detach();

    // 啟用需要注入已就緒且輸入視窗已掛接，否則滑鼠會被吞掉卻沒有觸控；
    // 回傳 false 代表沒有改變狀態
    bool SetEnabled(bool enabled);
    bool IsEnabled() const { return m_enabled; }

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

    void BeginContact(POINT position);
    void UpdateContact(POINT position);
    void EndContact();
    // 需持有 m_contactMutex
    void DisableAfterInjectionFailure();
    HRESULT InjectContact(UINT32 pointerFlags, POINT position);

    HWND m_inputWindow = nullptr;
    std::atomic<bool> m_enabled{false};
    bool m_injectionReady = false;
    HWND m_notifyWindow = nullptr;
    UINT m_notifyMessage = 0;

    // UI 執行緒（切換開關）與控制項執行緒（輸入訊息）都會動到接觸狀態
    std::mutex m_contactMutex;
    bool m_contactDown = false;
    POINT m_lastPosition{};

    // 同一時間只會有一個 RDP 控制項，視窗程序需要靠它找回物件
    static HookState s_hook;
};

}  // namespace simulator
