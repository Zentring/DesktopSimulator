#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include <objidl.h>
#include <ole2.h>
#include <propidl.h>

#include <gdiplus.h>

#include "ClientBrand.h"
#include "WindowThunk.h"

namespace simulator {

// 模擬器螢幕區上方的「誰在操作」提示：沿四邊的光暈加上頂端的標章（標誌＋名稱）。
// 兩個都是點擊穿透、不搶焦點的視窗，擁有者是主視窗，所以跟著它最小化。
// 不放進螢幕裡面（代理程式的截圖看不到），也不改變遠端桌面
class ActivityOverlay {
public:
    ActivityOverlay() = default;
    ~ActivityOverlay();

    ActivityOverlay(const ActivityOverlay&) = delete;
    ActivityOverlay& operator=(const ActivityOverlay&) = delete;

    HRESULT Create(HINSTANCE instance, HWND owner);

    // 螢幕區在螢幕座標上的位置；主視窗移動或縮放時呼叫
    void Place(const RECT& screenBounds, UINT dpi);

    // 顯示或淡出。clientName 是用戶端自報的名稱，原文顯示
    void Show(const std::string& clientName);
    void Hide();

private:
    friend LRESULT CALLBACK ForwardWindowMessage<ActivityOverlay>(HWND, UINT, WPARAM, LPARAM);

    static bool RegisterWindowClasses(HINSTANCE instance);
    static LRESULT CALLBACK BadgeWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    LRESULT HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    void OnTimer();
    void RebuildGlowBitmap();
    void RebuildBadge();
    void RefreshLayout();
    void ApplyOpacity();
    void UpdateBadgeWindow();
    void DrawBadgeLogo(Gdiplus::Graphics& graphics, int left, Gdiplus::REAL top, int size);
    int CurrentAlpha() const;

    HWND m_owner = nullptr;
    HWND m_window = nullptr;  // 光暈（WindowThunk 要求這個名字）
    HWND m_badge = nullptr;
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;
    RECT m_bounds{};
    std::wstring m_name;
    ClientBrand m_brand;
    HBITMAP m_logo = nullptr;
    HBITMAP m_glowBitmap = nullptr;
    HFONT m_font = nullptr;
    HBITMAP m_badgeBitmap = nullptr;  // 逐像素透明、已預乘的標章影像
    SIZE m_badgeSize{};
    ULONG_PTR m_gdiplusToken = 0;

    bool m_wanted = false;
    double m_fade = 0.0;  // 0（看不見）到 1（完全顯示）
    ULONGLONG m_lastFrame = 0;
    bool m_timerRunning = false;
};

}  // namespace simulator
