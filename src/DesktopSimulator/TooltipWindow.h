#pragma once

#include <windows.h>

#include <string>

#include "WindowThunk.h"

namespace simulator {

// 自行繪製的提示視窗。系統的提示控制項無法改變外圈邊框的顏色，所以整個外觀自己畫。
// 不取得焦點，也不攔截滑鼠
class TooltipWindow {
public:
    TooltipWindow() = default;
    ~TooltipWindow();

    TooltipWindow(const TooltipWindow&) = delete;
    TooltipWindow& operator=(const TooltipWindow&) = delete;

    HRESULT Create(HINSTANCE instance, HWND owner);

    // 顯示在 anchor（螢幕座標）旁，右側放不下時改放左側，垂直方向與 anchor 置中
    void ShowBeside(const wchar_t* text, const RECT& anchor, UINT dpi);
    void Hide();

private:
    friend LRESULT CALLBACK ForwardWindowMessage<TooltipWindow>(HWND, UINT, WPARAM, LPARAM);

    static bool RegisterWindowClass(HINSTANCE instance);

    LRESULT HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    void OnPaint();
    void RecreateFont(UINT dpi);
    SIZE MeasureText() const;

    HWND m_window = nullptr;
    HFONT m_font = nullptr;
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;
    std::wstring m_text;
};

}  // namespace simulator
