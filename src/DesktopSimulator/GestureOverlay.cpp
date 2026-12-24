#include "GestureOverlay.h"

#include "AppConstants.h"
#include "Dpi.h"
#include "ErrorText.h"
#include "TouchTarget.h"

namespace simulator {
namespace {

constexpr DWORD kTargetExStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;

}  // namespace

GestureOverlay::~GestureOverlay() {
    for (const HWND window : m_targets) {
        if (window != nullptr) {
            DestroyWindow(window);
        }
    }
}

HRESULT GestureOverlay::Create(HINSTANCE instance, HWND owner) {
    for (HWND& window : m_targets) {
        // 內容全由 UpdateLayeredWindow 提供，系統的 STATIC 類別就夠用
        window = CreateWindowExW(kTargetExStyle, L"STATIC", nullptr, WS_POPUP, 0, 0, 1, 1, owner, nullptr, instance,
                                 nullptr);
        if (window == nullptr) {
            return Traced(LastErrorAsHResult(), L"CreateWindowEx(gesture target)");
        }
    }
    return S_OK;
}

void GestureOverlay::Show(POINT first, POINT second, UINT dpi) {
    const int size = ScaleDips(kGestureTargetDips, dpi);
    DrawTarget(m_targets[0], first, size);
    DrawTarget(m_targets[1], second, size);
}

void GestureOverlay::Hide() {
    for (const HWND window : m_targets) {
        if (window != nullptr) {
            ShowWindow(window, SW_HIDE);
        }
    }
}

void GestureOverlay::DrawTarget(HWND window, POINT center, int size) const {
    if (window == nullptr) {
        return;
    }
    const HBITMAP bitmap = CreateTouchTargetBitmap(size);
    if (bitmap == nullptr) {
        return;
    }

    const HDC screen = GetDC(nullptr);
    const HDC memory = CreateCompatibleDC(screen);
    const HGDIOBJ previous = SelectObject(memory, bitmap);
    POINT origin{center.x - size / 2, center.y - size / 2};
    SIZE extent{size, size};
    POINT source{0, 0};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(window, screen, &origin, &extent, memory, &source, 0, &blend, ULW_ALPHA)) {
        TraceFailure(L"UpdateLayeredWindow(gesture target)", LastErrorAsHResult());
    }
    SelectObject(memory, previous);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    DeleteObject(bitmap);
    ShowWindow(window, SW_SHOWNOACTIVATE);
}

}  // namespace simulator
