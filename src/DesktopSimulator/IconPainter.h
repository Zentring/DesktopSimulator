#pragma once

#include <windows.h>

#include <objidl.h>
#include <ole2.h>
#include <propidl.h>

#include <gdiplus.h>

namespace simulator {

// 介面上所有圖示。自己用向量畫，不靠任何圖示字型：字型在各版 Windows 不一致
// （Segoe Fluent Icons 只有 Windows 11 有），而且圖示字型日後可能再換
enum class Icon {
    Close,
    Minimize,
    Topmost,
    Touch,
    PinchZoom,
    RotateGesture,
    RotateClockwise,
    RotateCounterClockwise,
    Resolution,
    Zoom,
    Screenshot,
    AiAgent,
    PauseAi,
    Settings,
    Check,
};

// 把圖示畫在 bounds 內（取較短邊的正方形置中），單色，線寬與大小成比例
void DrawIcon(Gdiplus::Graphics& graphics, Icon icon, const Gdiplus::RectF& bounds, Gdiplus::Color color);

// 同上，畫到裝置內容上。GDI+ 在第一次使用時自動啟動
void DrawIcon(HDC deviceContext, Icon icon, const RECT& bounds, COLORREF color);

}  // namespace simulator
