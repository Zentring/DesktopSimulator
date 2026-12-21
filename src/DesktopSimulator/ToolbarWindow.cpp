#include "ToolbarWindow.h"

#include <windowsx.h>

#include <algorithm>

#include "AppConstants.h"
#include "DoubleBuffer.h"
#include "Dpi.h"
#include "ErrorText.h"
#include "Theme.h"

namespace simulator {
namespace {

constexpr DWORD kToolbarStyle = WS_POPUP | WS_CLIPCHILDREN;
// 不出現在工作列，也不在點擊時搶走焦點
constexpr DWORD kToolbarExStyle = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;

POINT PointFromLParam(LPARAM lParam) {
    return POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
}

RECT WorkAreaNear(const RECT& bounds) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(MonitorFromRect(&bounds, MONITOR_DEFAULTTONEAREST), &info)) {
        TraceFailure(L"GetMonitorInfo", LastErrorAsHResult());
        return bounds;
    }
    return info.rcWork;
}

}  // namespace

HRESULT ToolbarWindow::Create(HINSTANCE instance, HWND owner, CommandHandler handler) {
    if (!RegisterWindowClass(instance)) {
        return Traced(LastErrorAsHResult(), L"RegisterClassEx(toolbar)");
    }
    m_handler = std::move(handler);

    // 先以最小尺寸建立，實際大小與位置由 DockTo 決定
    const HWND created = CreateWindowExW(kToolbarExStyle, kToolbarWindowClassName, nullptr, kToolbarStyle, 0, 0, 1, 1,
                                         owner, nullptr, instance, this);
    if (created == nullptr) {
        m_window = nullptr;
        return Traced(LastErrorAsHResult(), L"CreateWindowEx(toolbar)");
    }
    m_buttons.Create(m_window);
    return S_OK;
}

bool ToolbarWindow::RegisterWindowClass(HINSTANCE instance) {
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &ForwardWindowMessage<ToolbarWindow>;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kToolbarWindowClassName;
    return RegisterClassExW(&windowClass) != 0;
}

void ToolbarWindow::Show() {
    if (m_window != nullptr) {
        ShowWindow(m_window, SW_SHOWNOACTIVATE);
    }
}

int ToolbarWindow::ReservedWidth(UINT dpi) {
    return ScaleDips(kToolbarWidthDips + kToolbarDockGapDips, dpi);
}

void ToolbarWindow::DockTo(const RECT& skinBounds, UINT dpi) {
    if (m_window == nullptr) {
        return;
    }
    m_dpi = dpi;

    const int width = ScaleDips(kToolbarWidthDips, dpi);
    const int padding = ScaleDips(kToolbarPaddingDips, dpi);
    const int height = Toolbar::PreferredHeight(dpi) + 2 * padding;
    const int gap = ScaleDips(kToolbarDockGapDips, dpi);
    const RECT workArea = WorkAreaNear(skinBounds);

    int left = skinBounds.right + gap;
    if (left + width > workArea.right) {
        left = std::max(skinBounds.left - gap - width, workArea.left);
    }
    const int top = std::clamp(skinBounds.top, workArea.top, std::max(workArea.top, workArea.bottom - height));
    SetWindowPos(m_window, nullptr, left, top, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void ToolbarWindow::SetToggled(ToolbarCommand command, bool toggled) {
    m_buttons.SetToggled(command, toggled);
}

void ToolbarWindow::SetTopmost(bool topmost) {
    if (m_window == nullptr) {
        return;
    }
    if (!SetWindowPos(m_window, topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                      SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE)) {
        TraceFailure(L"SetWindowPos(toolbar topmost)", LastErrorAsHResult());
    }
}

RECT ToolbarWindow::ScreenBoundsOf(ToolbarCommand command) const {
    RECT bounds = m_buttons.BoundsOf(command);
    POINT topLeft{bounds.left, bounds.top};
    POINT bottomRight{bounds.right, bounds.bottom};
    ClientToScreen(m_window, &topLeft);
    ClientToScreen(m_window, &bottomRight);
    return RECT{topLeft.x, topLeft.y, bottomRight.x, bottomRight.y};
}

LRESULT ToolbarWindow::HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_SIZE:
            OnSize();
            return 0;
        case WM_ERASEBKGND:
            // WM_PAINT 整面重畫，不先擦除以免閃爍
            return 1;
        case WM_PAINT:
            OnPaint();
            return 0;
        case WM_MOUSEMOVE:
            m_buttons.OnMouseMove(PointFromLParam(lParam));
            return 0;
        case WM_MOUSELEAVE:
            m_buttons.OnMouseLeave();
            return 0;
        case WM_LBUTTONDOWN:
            OnLeftButtonDown(PointFromLParam(lParam));
            return 0;
        case WM_LBUTTONUP:
            OnLeftButtonUp(PointFromLParam(lParam));
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

void ToolbarWindow::OnSize() {
    RECT client{};
    GetClientRect(m_window, &client);
    const int padding = ScaleDips(kToolbarPaddingDips, m_dpi);
    m_buttons.Layout(RECT{client.left, client.top + padding, client.right, client.bottom - padding}, m_dpi);

    // 視窗外形的圓角；區域交給系統管理，不需自行釋放
    const int corner = ScaleDips(kToolbarCornerDiameterDips, m_dpi);
    const HRGN region = CreateRoundRectRgn(0, 0, client.right + 1, client.bottom + 1, corner, corner);
    if (region == nullptr || SetWindowRgn(m_window, region, TRUE) == 0) {
        TraceFailure(L"SetWindowRgn(toolbar)", LastErrorAsHResult());
        if (region != nullptr) {
            DeleteObject(region);
        }
    }
    InvalidateRect(m_window, nullptr, FALSE);
}

void ToolbarWindow::OnPaint() {
    PaintDoubleBuffered(m_window, [this](HDC deviceContext, const RECT& client) {
        const int corner = ScaleDips(kToolbarCornerDiameterDips, m_dpi);
        const HBRUSH background = CreateSolidBrush(kToolbarBackgroundColor);
        const HPEN border = CreatePen(PS_SOLID, 1, kToolbarBorderColor);
        const HGDIOBJ previousBrush = SelectObject(deviceContext, background);
        const HGDIOBJ previousPen = SelectObject(deviceContext, border);
        RoundRect(deviceContext, client.left, client.top, client.right, client.bottom, corner, corner);
        SelectObject(deviceContext, previousPen);
        SelectObject(deviceContext, previousBrush);
        DeleteObject(border);
        DeleteObject(background);

        m_buttons.Paint(deviceContext);
    });
}

void ToolbarWindow::OnLeftButtonDown(POINT position) {
    if (m_buttons.OnButtonDown(position)) {
        SetCapture(m_window);
    }
}

void ToolbarWindow::OnLeftButtonUp(POINT position) {
    if (GetCapture() == m_window) {
        ReleaseCapture();
    }
    const std::optional<ToolbarCommand> command = m_buttons.OnButtonUp(position);
    if (command && m_handler) {
        m_handler(*command);
    }
}

}  // namespace simulator
