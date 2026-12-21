#include "TooltipWindow.h"

#include <algorithm>

#include "AppConstants.h"
#include "DoubleBuffer.h"
#include "Dpi.h"
#include "ErrorText.h"
#include "RoundedRegion.h"
#include "Theme.h"
#include "UiFont.h"
#include "WorkArea.h"

namespace simulator {
namespace {

constexpr DWORD kTooltipStyle = WS_POPUP;
// 置頂才不會被外框蓋住；不出現在工作列，也不搶焦點
constexpr DWORD kTooltipExStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;

}  // namespace

TooltipWindow::~TooltipWindow() {
    if (m_font != nullptr) {
        DeleteObject(m_font);
    }
}

HRESULT TooltipWindow::Create(HINSTANCE instance, HWND owner) {
    if (!RegisterWindowClass(instance)) {
        return Traced(LastErrorAsHResult(), L"RegisterClassEx(tooltip)");
    }
    const HWND created = CreateWindowExW(kTooltipExStyle, kTooltipWindowClassName, nullptr, kTooltipStyle, 0, 0, 1, 1,
                                         owner, nullptr, instance, this);
    if (created == nullptr) {
        m_window = nullptr;
        return Traced(LastErrorAsHResult(), L"CreateWindowEx(tooltip)");
    }
    return S_OK;
}

bool TooltipWindow::RegisterWindowClass(HINSTANCE instance) {
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &ForwardWindowMessage<TooltipWindow>;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kTooltipWindowClassName;
    // 同一個類別只註冊一次；重複註冊（例如重建視窗）視為成功
    return RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

void TooltipWindow::RecreateFont(UINT dpi) {
    if (m_font != nullptr) {
        DeleteObject(m_font);
    }
    m_font = CreateMessageFont(dpi);
}

SIZE TooltipWindow::MeasureText() const {
    const HDC deviceContext = GetDC(m_window);
    const HGDIOBJ previousFont = SelectObject(deviceContext, m_font);
    RECT textBounds{};
    DrawTextW(deviceContext, m_text.c_str(), -1, &textBounds, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(deviceContext, previousFont);
    ReleaseDC(m_window, deviceContext);
    return SIZE{textBounds.right - textBounds.left, textBounds.bottom - textBounds.top};
}

void TooltipWindow::ShowBeside(const wchar_t* text, const RECT& anchor, UINT dpi) {
    if (m_window == nullptr) {
        return;
    }
    if (dpi != m_dpi || m_font == nullptr) {
        RecreateFont(dpi);
    }
    m_dpi = dpi;
    m_text = text;

    const SIZE textSize = MeasureText();
    const int width = textSize.cx + 2 * ScaleDips(kTooltipPaddingXDips, dpi);
    const int height = textSize.cy + 2 * ScaleDips(kTooltipPaddingYDips, dpi);
    const SIZE size{width, height};
    const POINT origin = PlaceBeside(anchor, size, ScaleDips(kTooltipAnchorGapDips, dpi));
    SetWindowPos(m_window, HWND_TOPMOST, origin.x, origin.y, width, height, SWP_NOACTIVATE);
    ApplyRoundedRegion(m_window, width, height, ScaleDips(kTooltipCornerDiameterDips, dpi));
    InvalidateRect(m_window, nullptr, FALSE);
    ShowWindow(m_window, SW_SHOWNOACTIVATE);
}

void TooltipWindow::Hide() {
    if (m_window != nullptr) {
        ShowWindow(m_window, SW_HIDE);
    }
}

LRESULT TooltipWindow::HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            OnPaint();
            return 0;
        case WM_NCHITTEST:
            // 滑鼠穿透，不會因為提示出現而打斷按鈕上的懸停
            return HTTRANSPARENT;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

void TooltipWindow::OnPaint() {
    PaintDoubleBuffered(m_window, [this](HDC deviceContext, const RECT& client) {
        const int corner = ScaleDips(kTooltipCornerDiameterDips, m_dpi);
        const HBRUSH background = CreateSolidBrush(kTooltipBackgroundColor);
        const HPEN border = CreatePen(PS_SOLID, 1, kTooltipBorderColor);
        const HGDIOBJ previousBrush = SelectObject(deviceContext, background);
        const HGDIOBJ previousPen = SelectObject(deviceContext, border);
        RoundRect(deviceContext, client.left, client.top, client.right, client.bottom, corner, corner);
        SelectObject(deviceContext, previousPen);
        SelectObject(deviceContext, previousBrush);
        DeleteObject(border);
        DeleteObject(background);

        const HGDIOBJ previousFont = SelectObject(deviceContext, m_font);
        SetBkMode(deviceContext, TRANSPARENT);
        SetTextColor(deviceContext, kTooltipTextColor);
        RECT textBounds = client;
        DrawTextW(deviceContext, m_text.c_str(), -1, &textBounds,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(deviceContext, previousFont);
    });
}

}  // namespace simulator
