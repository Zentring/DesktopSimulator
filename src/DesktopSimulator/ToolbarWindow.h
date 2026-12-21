#pragma once

#include <windows.h>

#include <functional>

#include "Toolbar.h"
#include "WindowThunk.h"

namespace simulator {

// 貼在裝置外框旁的獨立工具列視窗。擁有者是主視窗，所以跟著主視窗最小化、不佔工作列；
// 點擊不會取得焦點，遠端的鍵盤輸入不會因為按了工具列而中斷
class ToolbarWindow {
public:
    using CommandHandler = std::function<void(ToolbarCommand)>;

    ToolbarWindow() = default;

    ToolbarWindow(const ToolbarWindow&) = delete;
    ToolbarWindow& operator=(const ToolbarWindow&) = delete;

    HRESULT Create(HINSTANCE instance, HWND owner, CommandHandler handler);
    void Show();

    // 依外框的螢幕位置與 DPI 調整大小並貼齊，右側放不下時改貼左側
    void DockTo(const RECT& skinBounds, UINT dpi);

    void SetToggled(ToolbarCommand command, bool toggled);
    void SetTopmost(bool topmost);

    // 按鈕在螢幕座標的範圍，用來對齊彈出選單
    RECT ScreenBoundsOf(ToolbarCommand command) const;

    // 工具列右側需要保留的寬度（含與外框的間距），供呼叫端預留空間
    static int ReservedWidth(UINT dpi);

private:
    friend LRESULT CALLBACK ForwardWindowMessage<ToolbarWindow>(HWND, UINT, WPARAM, LPARAM);

    static bool RegisterWindowClass(HINSTANCE instance);

    LRESULT HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    void OnSize();
    void OnPaint();
    void OnLeftButtonDown(POINT position);
    void OnLeftButtonUp(POINT position);

    HWND m_window = nullptr;
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;
    Toolbar m_buttons;
    CommandHandler m_handler;
};

}  // namespace simulator
