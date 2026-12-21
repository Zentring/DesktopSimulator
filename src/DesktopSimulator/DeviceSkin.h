#pragma once

#include <windows.h>

#include "DisplayProfile.h"

namespace simulator {

// 裝置外框各部位在視窗用戶區內的位置
struct SkinLayout {
    RECT screen;
    RECT windowsButton;  // 命中範圍，標誌畫在它的中央
    RECT camera;
};

struct WindowsButtonState {
    bool hot = false;
    bool pressed = false;
};

// 外框在寬與高方向各佔的總厚度。放 Windows 實體鍵的那一邊較厚，所以和方向有關
SIZE SkinChromeSize(UINT dpi, Orientation orientation);

// Windows 實體鍵在橫向時位於下緣中央，裝置順時針每轉 90 度就移到下一邊（下、左、上、右）；
// 前鏡頭在它的對邊
SkinLayout ComputeSkinLayout(const RECT& client, UINT dpi, Orientation orientation);

// 圓角外框、前鏡頭、Windows 實體鍵與螢幕底色；狀態文字與遠端畫面由呼叫端處理
void PaintSkin(HDC deviceContext, const RECT& client, const SkinLayout& layout, UINT dpi,
               const WindowsButtonState& buttonState);

// 視窗外形的圓角區域，由呼叫端交給 SetWindowRgn
HRGN CreateSkinRegion(const RECT& client, UINT dpi);

}  // namespace simulator
