#include "TouchTarget.h"

#include <objidl.h>
#include <ole2.h>
#include <propidl.h>

#include <gdiplus.h>

#include "AppConstants.h"
#include "ErrorText.h"
#include "IconPainter.h"
#include "Theme.h"

namespace simulator {
namespace {

// 深色底圓加亮色圓點，在任何桌面背景上都看得見
void PaintTarget(void* bits, int size) {
    Gdiplus::Bitmap canvas(size, size, size * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
    Gdiplus::Graphics graphics(&canvas);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
    const Gdiplus::RectF bounds(0, 0, static_cast<Gdiplus::REAL>(size), static_cast<Gdiplus::REAL>(size));
    const Gdiplus::SolidBrush backdrop(Gdiplus::Color(kGestureTargetBackdropAlpha, 0, 0, 0));
    graphics.FillEllipse(&backdrop, bounds);
    Gdiplus::Color glyph;
    glyph.SetFromCOLORREF(kGlyphColor);
    DrawIcon(graphics, Icon::Touch, bounds, glyph);
}

}  // namespace

HBITMAP CreateTouchTargetBitmap(int size) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap == nullptr) {
        TraceFailure(L"CreateDIBSection(touch target)", LastErrorAsHResult());
        return nullptr;
    }
    PaintTarget(bits, size);
    return bitmap;
}

HCURSOR CreateTouchTargetCursor(int size) {
    const HBITMAP color = CreateTouchTargetBitmap(size);
    // 有逐像素透明度時遮罩不影響外觀，但 CreateIconIndirect 仍要求提供
    const HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
    HCURSOR cursor = nullptr;
    if (color != nullptr && mask != nullptr) {
        ICONINFO info{};
        info.fIcon = FALSE;
        info.xHotspot = static_cast<DWORD>(size / 2);
        info.yHotspot = static_cast<DWORD>(size / 2);
        info.hbmMask = mask;
        info.hbmColor = color;
        cursor = CreateIconIndirect(&info);
        if (cursor == nullptr) {
            TraceFailure(L"CreateIconIndirect(touch target)", LastErrorAsHResult());
        }
    }
    if (color != nullptr) {
        DeleteObject(color);
    }
    if (mask != nullptr) {
        DeleteObject(mask);
    }
    return cursor;
}

}  // namespace simulator
