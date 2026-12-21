#pragma once

#include <windows.h>

#include <algorithm>

#include "ErrorText.h"

namespace simulator {

// 指定範圍所在螢幕的工作區（不含工作列）；查詢失敗時退回該範圍本身
inline RECT WorkAreaNear(const RECT& bounds) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(MonitorFromRect(&bounds, MONITOR_DEFAULTTONEAREST), &info)) {
        TraceFailure(L"GetMonitorInfo", LastErrorAsHResult());
        return bounds;
    }
    return info.rcWork;
}

// 彈出視窗貼在 anchor 旁的左上角位置：優先放右側，放不下改放左側，垂直方向與 anchor 置中，
// 並限制在螢幕工作區內
inline POINT PlaceBeside(const RECT& anchor, SIZE size, int gap) {
    const RECT workArea = WorkAreaNear(anchor);

    LONG left = anchor.right + gap;
    if (left + size.cx > workArea.right) {
        left = std::max<LONG>(anchor.left - gap - size.cx, workArea.left);
    }
    const LONG anchorCenter = (anchor.top + anchor.bottom) / 2;
    const LONG lowestTop = std::max<LONG>(workArea.top, workArea.bottom - size.cy);
    const LONG top = std::clamp<LONG>(anchorCenter - size.cy / 2, workArea.top, lowestTop);
    return POINT{left, top};
}

// 讓 size 大小的視窗置中於 around，並限制在 around 所在螢幕的工作區內
inline POINT CenterInWorkArea(const RECT& around, SIZE size) {
    const RECT workArea = WorkAreaNear(around);
    const LONG rightmost = std::max<LONG>(workArea.left, workArea.right - size.cx);
    const LONG lowest = std::max<LONG>(workArea.top, workArea.bottom - size.cy);
    return POINT{std::clamp<LONG>((around.left + around.right - size.cx) / 2, workArea.left, rightmost),
                 std::clamp<LONG>((around.top + around.bottom - size.cy) / 2, workArea.top, lowest)};
}

}  // namespace simulator
