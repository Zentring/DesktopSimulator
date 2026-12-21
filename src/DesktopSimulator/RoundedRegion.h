#pragma once

#include <windows.h>

#include "ErrorText.h"

namespace simulator {

// 把視窗裁成圓角矩形。成功後區域交給系統管理，失敗才需要自行釋放
inline void ApplyRoundedRegion(HWND window, int width, int height, int cornerDiameter) {
    const HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, cornerDiameter, cornerDiameter);
    if (region == nullptr || SetWindowRgn(window, region, FALSE) == 0) {
        TraceFailure(L"SetWindowRgn(rounded)", LastErrorAsHResult());
        if (region != nullptr) {
            DeleteObject(region);
        }
    }
}

}  // namespace simulator
