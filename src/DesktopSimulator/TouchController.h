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

    void SetEnabled(bool enabled);
    bool IsEnabled() const { return m_enabled; }

private:
    static LRESULT CALLBACK InputWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    // 回傳 true 代表訊息已處理，不再交給 RDP 控制項
    bool HandlePointerMessage(UINT message, WPARAM wParam);
    bool HandleLegacyMouseMessage(HWND window, UINT message, LPARAM lParam);

    void BeginContact(POINT position);
    void UpdateContact(POINT position);
    void EndContact();

    // 需持有 m_contactMutex
    HRESULT InjectContact(UINT32 pointerFlags, POINT position);

    HWND m_inputWindow = nullptr;
    WNDPROC m_originalProc = nullptr;
    std::atomic<bool> m_enabled{false};
    bool m_injectionReady = false;

    // UI 執行緒（切換開關）與控制項執行緒（輸入訊息）都會動到接觸狀態
    std::mutex m_contactMutex;
    bool m_contactDown = false;
    POINT m_lastPosition{};

    // 同一時間只會有一個 RDP 控制項，視窗程序需要靠它找回物件
    static TouchController* s_attached;
};

}  // namespace simulator
