#pragma once

#include <windows.h>

#include <optional>

#include "Theme.h"

namespace simulator {

inline bool Contains(const RECT& bounds, POINT position) {
    return PtInRect(&bounds, position) != FALSE;
}

// border 為空值時不畫邊框
inline void FillRoundedRectangle(HDC deviceContext, const RECT& bounds, int corner, COLORREF fill,
                                 std::optional<COLORREF> border = std::nullopt) {
    const HBRUSH brush = CreateSolidBrush(fill);
    const HPEN pen = border ? CreatePen(PS_SOLID, 1, *border) : static_cast<HPEN>(GetStockObject(NULL_PEN));
    const HGDIOBJ previousBrush = SelectObject(deviceContext, brush);
    const HGDIOBJ previousPen = SelectObject(deviceContext, pen);
    RoundRect(deviceContext, bounds.left, bounds.top, bounds.right, bounds.bottom, corner, corner);
    SelectObject(deviceContext, previousPen);
    SelectObject(deviceContext, previousBrush);
    if (border) {
        DeleteObject(pen);
    }
    DeleteObject(brush);
}

inline void DrawFocusRing(HDC deviceContext, const RECT& buttonBounds, int ringWidth, int corner) {
    const HPEN pen = CreatePen(PS_SOLID, ringWidth, kDialogFocusRingColor);
    const HGDIOBJ previousPen = SelectObject(deviceContext, pen);
    const HGDIOBJ previousBrush = SelectObject(deviceContext, GetStockObject(NULL_BRUSH));
    RECT ring = buttonBounds;
    InflateRect(&ring, ringWidth, ringWidth);
    RoundRect(deviceContext, ring.left, ring.top, ring.right, ring.bottom, corner, corner);
    SelectObject(deviceContext, previousBrush);
    SelectObject(deviceContext, previousPen);
    DeleteObject(pen);
}

}  // namespace simulator
