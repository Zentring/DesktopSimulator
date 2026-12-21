#pragma once

#include <windows.h>

namespace simulator {

// 把視窗用戶區目前顯示的內容縮放成 outputSize，存成 PNG 放到桌面，檔名帶時間。
// 用 PrintWindow 讓系統取得合成後的內容，視窗被其他視窗遮住時也不會截到遮蓋物
HRESULT SaveWindowToDesktop(HWND source, SIZE outputSize);

}  // namespace simulator
