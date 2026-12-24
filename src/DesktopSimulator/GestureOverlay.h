#pragma once

#include <windows.h>

#include <array>

namespace simulator {

// 雙指手勢的兩個靶心：點擊穿透、不搶焦點的小視窗，擁有者是主視窗。不在遠端畫面裡，截圖看不到
class GestureOverlay {
public:
    GestureOverlay() = default;
    ~GestureOverlay();

    GestureOverlay(const GestureOverlay&) = delete;
    GestureOverlay& operator=(const GestureOverlay&) = delete;

    HRESULT Create(HINSTANCE instance, HWND owner);

    // 以兩個螢幕座標為中心顯示靶心
    void Show(POINT first, POINT second, UINT dpi);
    void Hide();

private:
    void DrawTarget(HWND window, POINT center, int size) const;

    std::array<HWND, 2> m_targets{};
};

}  // namespace simulator
