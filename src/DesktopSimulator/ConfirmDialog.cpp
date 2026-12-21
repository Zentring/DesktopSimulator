#include "ConfirmDialog.h"

#include <windowsx.h>

#include <algorithm>
#include <cstring>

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

constexpr DWORD kDialogStyle = WS_POPUP;

constexpr wchar_t kClipboardLineBreak[] = L"\r\n\r\n";
constexpr UINT kTextFormat = DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX;

bool Contains(const RECT& bounds, POINT position) {
    return PtInRect(&bounds, position) != FALSE;
}

int WidthOf(const RECT& bounds) {
    return bounds.right - bounds.left;
}

// border 為空值時不畫邊框
void FillRoundedRectangle(HDC deviceContext, const RECT& bounds, int corner, COLORREF fill,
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

void DrawFocusRing(HDC deviceContext, const RECT& buttonBounds, int ringWidth, int corner) {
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

// 剪貼簿拿到的是 UNICODE 文字的全域記憶體，所有權在 SetClipboardData 成功後交給系統
bool PutTextOnClipboard(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) {
        TraceFailure(L"OpenClipboard", LastErrorAsHResult());
        return false;
    }
    bool stored = false;
    const std::size_t byteCount = (text.size() + 1) * sizeof(wchar_t);
    const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, byteCount);
    if (memory == nullptr) {
        TraceFailure(L"GlobalAlloc(clipboard)", LastErrorAsHResult());
    } else if (void* locked = GlobalLock(memory)) {
        memcpy(locked, text.c_str(), byteCount);
        GlobalUnlock(memory);
        EmptyClipboard();
        stored = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
        if (!stored) {
            TraceFailure(L"SetClipboardData", LastErrorAsHResult());
            GlobalFree(memory);
        }
    } else {
        TraceFailure(L"GlobalLock(clipboard)", LastErrorAsHResult());
        GlobalFree(memory);
    }
    CloseClipboard();
    return stored;
}

}  // namespace

bool ShowConfirmDialog(HWND owner, const ConfirmDialogContent& content) {
    ConfirmDialog dialog;
    bool confirmed = false;
    // 對話框建立失敗時視為未確認：呼叫端的動作會改變系統設定，不能在使用者沒看到的情況下進行
    return SUCCEEDED(dialog.Run(owner, content, confirmed)) && confirmed;
}

ConfirmDialog::~ConfirmDialog() {
    for (const HFONT font : {m_headingFont, m_bodyFont}) {
        if (font != nullptr) {
            DeleteObject(font);
        }
    }
}

bool ConfirmDialog::RegisterWindowClass(HINSTANCE instance) {
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &ForwardWindowMessage<ConfirmDialog>;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kDialogWindowClassName;
    // 同一個類別只註冊一次；重複註冊視為成功
    return RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

void ConfirmDialog::RecreateFonts() {
    m_headingFont = CreateHeadingFont(m_dpi);
    m_bodyFont = CreateMessageFont(m_dpi);
}

int ConfirmDialog::MeasureTextHeight(HFONT font, const std::wstring& text, int width) const {
    const HDC deviceContext = GetDC(m_window);
    const HGDIOBJ previousFont = SelectObject(deviceContext, font);
    RECT bounds{0, 0, width, 0};
    DrawTextW(deviceContext, text.c_str(), -1, &bounds, kTextFormat | DT_CALCRECT);
    SelectObject(deviceContext, previousFont);
    ReleaseDC(m_window, deviceContext);
    return bounds.bottom - bounds.top;
}

int ConfirmDialog::MeasureTextWidth(HFONT font, const std::wstring& text) const {
    const HDC deviceContext = GetDC(m_window);
    const HGDIOBJ previousFont = SelectObject(deviceContext, font);
    RECT bounds{};
    DrawTextW(deviceContext, text.c_str(), -1, &bounds, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
    SelectObject(deviceContext, previousFont);
    ReleaseDC(m_window, deviceContext);
    return bounds.right - bounds.left;
}

// 由上而下排：標題、內文、按鈕列（靠右，確認在左、取消在右）
void ConfirmDialog::LayoutContent() {
    const int padding = ScaleDips(kDialogPaddingDips, m_dpi);
    const int contentWidth = ScaleDips(kDialogWidthDips, m_dpi) - 2 * padding;
    const int headingHeight = MeasureTextHeight(m_headingFont, m_content.heading, contentWidth);
    const int bodyHeight = MeasureTextHeight(m_bodyFont, m_content.body, contentWidth);
    const int headingGap = ScaleDips(kDialogHeadingGapDips, m_dpi);
    const int buttonGap = ScaleDips(kDialogButtonRowGapDips, m_dpi);
    const int buttonHeight = ScaleDips(kDialogButtonHeightDips, m_dpi);
    const int buttonSpacing = ScaleDips(kDialogButtonSpacingDips, m_dpi);

    m_headingBounds = RECT{padding, padding, padding + contentWidth, padding + headingHeight};
    const int bodyTop = m_headingBounds.bottom + headingGap;
    m_bodyBounds = RECT{padding, bodyTop, padding + contentWidth, bodyTop + bodyHeight};

    const auto buttonWidth = [this](const std::wstring& label) {
        const int minimum = ScaleDips(kDialogButtonMinWidthDips, m_dpi);
        return std::max(minimum, MeasureTextWidth(m_bodyFont, label) + 2 * ScaleDips(kDialogButtonPaddingXDips, m_dpi));
    };
    const int buttonTop = m_bodyBounds.bottom + buttonGap;
    const int cancelWidth = buttonWidth(m_content.cancelLabel);
    const int confirmWidth = buttonWidth(m_content.confirmLabel);
    m_cancelBounds = RECT{padding + contentWidth - cancelWidth, buttonTop, padding + contentWidth, buttonTop + buttonHeight};
    m_confirmBounds = RECT{m_cancelBounds.left - buttonSpacing - confirmWidth, buttonTop,
                           m_cancelBounds.left - buttonSpacing, buttonTop + buttonHeight};
}

const RECT& ConfirmDialog::BoundsOf(Button button) const {
    return button == Button::Confirm ? m_confirmBounds : m_cancelBounds;
}

const std::wstring& ConfirmDialog::LabelOf(Button button) const {
    return button == Button::Confirm ? m_content.confirmLabel : m_content.cancelLabel;
}

std::optional<ConfirmDialog::Button> ConfirmDialog::ButtonAt(POINT position) const {
    for (const Button button : {Button::Confirm, Button::Cancel}) {
        if (Contains(BoundsOf(button), position)) {
            return button;
        }
    }
    return std::nullopt;
}

HRESULT ConfirmDialog::Run(HWND owner, const ConfirmDialogContent& content, bool& confirmed) {
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!RegisterWindowClass(instance)) {
        return Traced(LastErrorAsHResult(), L"RegisterClassEx(dialog)");
    }
    m_content = content;
    m_dpi = owner != nullptr ? GetDpiForWindow(owner) : GetDpiForSystem();

    const HWND created = CreateWindowExW(0, kDialogWindowClassName, kMainWindowTitle, kDialogStyle, 0, 0, 1,
                                         1, owner, nullptr, instance, this);
    if (created == nullptr) {
        m_window = nullptr;
        return Traced(LastErrorAsHResult(), L"CreateWindowEx(dialog)");
    }

    RecreateFonts();
    LayoutContent();
    const int padding = ScaleDips(kDialogPaddingDips, m_dpi);
    const SIZE size{ScaleDips(kDialogWidthDips, m_dpi), m_confirmBounds.bottom + padding};

    RECT around{};
    if (owner == nullptr || !GetWindowRect(owner, &around)) {
        around = RECT{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    const POINT origin = CenterInWorkArea(around, size);
    SetWindowPos(m_window, HWND_TOP, origin.x, origin.y, size.cx, size.cy, SWP_NOACTIVATE);
    ApplyRoundedRegion(m_window, size.cx, size.cy, ScaleDips(kDialogCornerDiameterDips, m_dpi));

    // 擁有者停用才是模式對話框；結束時要先恢復，系統才會把啟用交還給它而不是別的程式
    if (owner != nullptr) {
        EnableWindow(owner, FALSE);
    }
    ShowWindow(m_window, SW_SHOW);
    SetForegroundWindow(m_window);
    PumpMessagesUntilFinished();
    if (owner != nullptr) {
        EnableWindow(owner, TRUE);
    }
    DestroyWindow(m_window);

    confirmed = m_confirmed;
    return S_OK;
}

void ConfirmDialog::PumpMessagesUntilFinished() {
    MSG message{};
    while (!m_finished) {
        const BOOL status = GetMessageW(&message, nullptr, 0, 0);
        if (status == 0) {
            // 對話框存活期間收到結束訊息：交還給外層的訊息迴圈，自己先收掉
            PostQuitMessage(static_cast<int>(message.wParam));
            return;
        }
        if (status < 0) {
            TraceFailure(L"GetMessage(dialog)", LastErrorAsHResult());
            return;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

void ConfirmDialog::Finish(bool confirmed) {
    m_confirmed = confirmed;
    m_finished = true;
    // 訊息迴圈可能正卡在 GetMessage，丟一則空訊息讓它醒來檢查旗標
    PostMessageW(m_window, WM_NULL, 0, 0);
}

void ConfirmDialog::FocusNext() {
    m_focused = m_focused == Button::Confirm ? Button::Cancel : Button::Confirm;
    InvalidateRect(m_window, nullptr, FALSE);
}

void ConfirmDialog::CopyContentToClipboard() {
    PutTextOnClipboard(m_window, m_content.heading + kClipboardLineBreak + m_content.body);
}

LRESULT ConfirmDialog::OnHitTest(POINT screenPosition) {
    POINT clientPosition = screenPosition;
    ScreenToClient(m_window, &clientPosition);
    // 沒有標題列，按住按鈕以外的任何地方都能拖曳
    return ButtonAt(clientPosition) ? HTCLIENT : HTCAPTION;
}

void ConfirmDialog::OnMouseMove(POINT position) {
    const std::optional<Button> hovered = ButtonAt(position);
    if (hovered != m_hovered) {
        m_hovered = hovered;
        InvalidateRect(m_window, nullptr, FALSE);
    }
    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, m_window, 0};
    TrackMouseEvent(&track);
}

void ConfirmDialog::OnLeftButtonDown(POINT position) {
    m_pressed = ButtonAt(position);
    if (m_pressed) {
        m_focused = *m_pressed;
        SetCapture(m_window);
        InvalidateRect(m_window, nullptr, FALSE);
    }
}

void ConfirmDialog::OnLeftButtonUp(POINT position) {
    const std::optional<Button> pressed = m_pressed;
    m_pressed.reset();
    if (GetCapture() == m_window) {
        ReleaseCapture();
    }
    InvalidateRect(m_window, nullptr, FALSE);
    // 在同一顆按鈕上放開才算按下；按住後移開再放開視為取消這次點擊
    if (pressed && ButtonAt(position) == pressed) {
        Finish(*pressed == Button::Confirm);
    }
}

void ConfirmDialog::OnKeyDown(WPARAM virtualKey) {
    const bool controlHeld = (GetKeyState(VK_CONTROL) & kKeyDownMask) != 0;
    switch (virtualKey) {
        case VK_ESCAPE:
            Finish(false);
            break;
        case VK_TAB:
        case VK_LEFT:
        case VK_RIGHT:
            FocusNext();
            break;
        case VK_RETURN:
        case VK_SPACE:
            Finish(m_focused == Button::Confirm);
            break;
        case 'C':
        case VK_INSERT:
            if (controlHeld) {
                CopyContentToClipboard();
            }
            break;
        default:
            break;
    }
}

LRESULT ConfirmDialog::HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            OnPaint();
            return 0;
        case WM_NCHITTEST:
            return OnHitTest(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
        case WM_MOUSEMOVE:
            OnMouseMove(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;
        case WM_MOUSELEAVE:
            m_hovered.reset();
            InvalidateRect(m_window, nullptr, FALSE);
            return 0;
        case WM_LBUTTONDOWN:
            OnLeftButtonDown(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;
        case WM_LBUTTONUP:
            OnLeftButtonUp(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;
        case WM_KEYDOWN:
            OnKeyDown(wParam);
            return 0;
        case WM_CLOSE:
            // Alt+F4 視為取消；預設處理會在還沒恢復擁有者之前就銷毀視窗
            Finish(false);
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

void ConfirmDialog::PaintButton(HDC deviceContext, Button button) {
    const bool primary = button == Button::Confirm;
    const bool pressed = m_pressed == button;
    const bool hovered = m_hovered == button;
    const COLORREF fill = primary ? (pressed ? kDialogPrimaryPressedColor : hovered ? kDialogPrimaryHoverColor : kDialogPrimaryColor)
                                  : (pressed ? kButtonPressedColor : hovered ? kButtonHoverColor : kDialogSecondaryColor);
    const RECT& bounds = BoundsOf(button);
    const int corner = ScaleDips(kDialogButtonCornerDips, m_dpi);
    FillRoundedRectangle(deviceContext, bounds, corner, fill);
    if (m_focused == button) {
        DrawFocusRing(deviceContext, bounds, ScaleDips(kDialogFocusRingDips, m_dpi), corner);
    }

    SetTextColor(deviceContext, primary ? kDialogPrimaryTextColor : kGlyphColor);
    RECT textBounds = bounds;
    const HGDIOBJ previousFont = SelectObject(deviceContext, m_bodyFont);
    DrawTextW(deviceContext, LabelOf(button).c_str(), -1, &textBounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(deviceContext, previousFont);
}

void ConfirmDialog::OnPaint() {
    PaintDoubleBuffered(m_window, [this](HDC deviceContext, const RECT& client) {
        const int corner = ScaleDips(kDialogCornerDiameterDips, m_dpi);
        FillRoundedRectangle(deviceContext, RECT{client.left, client.top, client.right, client.bottom}, corner,
                             kToolbarBackgroundColor, kToolbarBorderColor);

        SetBkMode(deviceContext, TRANSPARENT);
        SetTextColor(deviceContext, kGlyphColor);
        HGDIOBJ previousFont = SelectObject(deviceContext, m_headingFont);
        DrawTextW(deviceContext, m_content.heading.c_str(), -1, &m_headingBounds, kTextFormat);
        SetTextColor(deviceContext, kStatusTextColor);
        SelectObject(deviceContext, m_bodyFont);
        DrawTextW(deviceContext, m_content.body.c_str(), -1, &m_bodyBounds, kTextFormat);
        SelectObject(deviceContext, previousFont);

        PaintButton(deviceContext, Button::Confirm);
        PaintButton(deviceContext, Button::Cancel);
    });
}

}  // namespace simulator
