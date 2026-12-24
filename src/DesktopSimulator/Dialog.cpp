#include "Dialog.h"

#include <windowsx.h>

#include <algorithm>
#include <cstring>

#include "AppConstants.h"
#include "Clipboard.h"
#include "DoubleBuffer.h"
#include "DrawHelpers.h"
#include "Dpi.h"
#include "ErrorText.h"
#include "RoundedRegion.h"
#include "Theme.h"
#include "UiFont.h"
#include "WorkArea.h"

namespace simulator {
namespace {

constexpr DWORD kDialogStyle = WS_POPUP | WS_CLIPCHILDREN;
constexpr DWORD kFieldStyle = WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL;
constexpr int kFieldTextLimit = 8;

constexpr wchar_t kClipboardParagraphBreak[] = L"\r\n\r\n";
constexpr wchar_t kClipboardLineBreak[] = L"\r\n";
constexpr wchar_t kClipboardRowSeparator[] = L": ";
constexpr UINT kTextFormat = DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX;

}  // namespace

std::optional<std::size_t> ShowDialog(HWND owner, const DialogContent& content) {
    Dialog dialog;
    std::optional<std::size_t> chosen;
    if (FAILED(dialog.Run(owner, content, chosen))) {
        return std::nullopt;
    }
    return chosen;
}

bool ShowConfirmDialog(HWND owner, const ConfirmDialogContent& content) {
    const DialogContent dialog{content.heading,
                               content.body,
                               {},
                               {DialogButton{content.confirmLabel, true, nullptr}, DialogButton{content.cancelLabel, false, nullptr}}};
    return ShowDialog(owner, dialog) == std::optional<std::size_t>(0);
}

Dialog::~Dialog() {
    for (const HFONT font : {m_headingFont, m_bodyFont}) {
        if (font != nullptr) {
            DeleteObject(font);
        }
    }
    if (m_fieldBrush != nullptr) {
        DeleteObject(m_fieldBrush);
    }
}

bool Dialog::RegisterWindowClass(HINSTANCE instance) {
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &ForwardWindowMessage<Dialog>;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kDialogWindowClassName;
    // 同一個類別只註冊一次；重複註冊視為成功
    return RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

void Dialog::RecreateFonts() {
    m_headingFont = CreateHeadingFont(m_dpi);
    m_bodyFont = CreateMessageFont(m_dpi);
}

int Dialog::MeasureTextHeight(HFONT font, const std::wstring& text, int width) const {
    const HDC deviceContext = GetDC(m_window);
    const HGDIOBJ previousFont = SelectObject(deviceContext, font);
    RECT bounds{0, 0, width, 0};
    DrawTextW(deviceContext, text.c_str(), -1, &bounds, kTextFormat | DT_CALCRECT);
    SelectObject(deviceContext, previousFont);
    ReleaseDC(m_window, deviceContext);
    return bounds.bottom - bounds.top;
}

int Dialog::MeasureTextWidth(HFONT font, const std::wstring& text) const {
    const HDC deviceContext = GetDC(m_window);
    const HGDIOBJ previousFont = SelectObject(deviceContext, font);
    RECT bounds{};
    DrawTextW(deviceContext, text.c_str(), -1, &bounds, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
    SelectObject(deviceContext, previousFont);
    ReleaseDC(m_window, deviceContext);
    return bounds.right - bounds.left;
}

// 由上而下排：標題、內文、資料列、按鈕列（靠右）。按鈕太多放不下時加寬對話框，而不是換行
SIZE Dialog::LayoutContent() {
    const int padding = ScaleDips(kDialogPaddingDips, m_dpi);
    const int sectionGap = ScaleDips(kDialogHeadingGapDips, m_dpi);
    const int rowGap = ScaleDips(kDialogRowGapDips, m_dpi);
    const int buttonRowGap = ScaleDips(kDialogButtonRowGapDips, m_dpi);
    const int buttonHeight = ScaleDips(kDialogButtonHeightDips, m_dpi);
    const int buttonSpacing = ScaleDips(kDialogButtonSpacingDips, m_dpi);

    std::vector<int> buttonWidths;
    int buttonsWidth = buttonSpacing * (static_cast<int>(m_content.buttons.size()) - 1);
    for (const DialogButton& button : m_content.buttons) {
        const int minimum = ScaleDips(kDialogButtonMinWidthDips, m_dpi);
        const int width = std::max(minimum, MeasureTextWidth(m_bodyFont, button.label) + 2 * ScaleDips(kDialogButtonPaddingXDips, m_dpi));
        buttonWidths.push_back(width);
        buttonsWidth += width;
    }

    const int dialogWidth = std::max(ScaleDips(kDialogWidthDips, m_dpi), buttonsWidth + 2 * padding);
    const int contentWidth = dialogWidth - 2 * padding;

    int top = padding;
    const int headingHeight = MeasureTextHeight(m_headingFont, m_content.heading, contentWidth);
    m_headingBounds = RECT{padding, top, padding + contentWidth, top + headingHeight};
    top = m_headingBounds.bottom;

    if (!m_content.body.empty()) {
        top += sectionGap;
        const int bodyHeight = MeasureTextHeight(m_bodyFont, m_content.body, contentWidth);
        m_bodyBounds = RECT{padding, top, padding + contentWidth, top + bodyHeight};
        top = m_bodyBounds.bottom;
    }

    m_rowBounds.clear();
    if (!m_content.rows.empty()) {
        top += sectionGap;
        int labelWidth = 0;
        for (const DialogRow& row : m_content.rows) {
            labelWidth = std::max(labelWidth, MeasureTextWidth(m_bodyFont, row.label));
        }
        labelWidth = std::min(labelWidth, contentWidth * kDialogRowLabelMaxPercent / 100);
        const int valueLeft = padding + labelWidth + ScaleDips(kDialogRowLabelGapDips, m_dpi);
        const int valueWidth = padding + contentWidth - valueLeft;
        for (const DialogRow& row : m_content.rows) {
            const int height = std::max(MeasureTextHeight(m_bodyFont, row.label, labelWidth),
                                        MeasureTextHeight(m_bodyFont, row.value, valueWidth));
            m_rowBounds.push_back(RowBounds{RECT{padding, top, padding + labelWidth, top + height},
                                            RECT{valueLeft, top, valueLeft + valueWidth, top + height}});
            top += height + rowGap;
        }
        top -= rowGap;
    }

    m_fieldLabelBounds.clear();
    m_fieldBounds.clear();
    if (!m_content.fields.empty()) {
        top += sectionGap;
        int labelWidth = 0;
        for (const DialogField& field : m_content.fields) {
            labelWidth = std::max(labelWidth, MeasureTextWidth(m_bodyFont, field.label));
        }
        const int boxLeft = padding + labelWidth + ScaleDips(kDialogRowLabelGapDips, m_dpi);
        for (std::size_t index = 0; index < m_content.fields.size(); ++index) {
            m_fieldLabelBounds.push_back(RECT{padding, top, padding + labelWidth, top + buttonHeight});
            m_fieldBounds.push_back(RECT{boxLeft, top, padding + contentWidth, top + buttonHeight});
            top += buttonHeight + rowGap;
        }
        top -= rowGap;
    }

    top += buttonRowGap;
    m_buttonBounds.clear();
    int left = padding + contentWidth - buttonsWidth;
    for (const int width : buttonWidths) {
        m_buttonBounds.push_back(RECT{left, top, left + width, top + buttonHeight});
        left += width + buttonSpacing;
    }
    return SIZE{dialogWidth, top + buttonHeight + padding};
}

std::optional<std::size_t> Dialog::ButtonAt(POINT position) const {
    for (std::size_t index = 0; index < m_buttonBounds.size(); ++index) {
        if (Contains(m_buttonBounds[index], position)) {
            return index;
        }
    }
    return std::nullopt;
}

HRESULT Dialog::Run(HWND owner, const DialogContent& content, std::optional<std::size_t>& chosen) {
    if (content.buttons.empty()) {
        return Traced(E_INVALIDARG, L"dialog without buttons");
    }
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!RegisterWindowClass(instance)) {
        return Traced(LastErrorAsHResult(), L"RegisterClassEx(dialog)");
    }
    m_content = content;
    m_dpi = owner != nullptr ? DpiOfWindow(owner) : DpiOfSystem();

    const HWND created = CreateWindowExW(0, kDialogWindowClassName, kMainWindowTitle, kDialogStyle, 0, 0, 1,
                                         1, owner, nullptr, instance, this);
    if (created == nullptr) {
        m_window = nullptr;
        return Traced(LastErrorAsHResult(), L"CreateWindowEx(dialog)");
    }

    RecreateFonts();
    const SIZE size = LayoutContent();

    RECT around{};
    if (owner == nullptr || !GetWindowRect(owner, &around)) {
        around = RECT{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    const POINT origin = CenterInWorkArea(around, size);
    SetWindowPos(m_window, HWND_TOP, origin.x, origin.y, size.cx, size.cy, SWP_NOACTIVATE);
    ApplyRoundedRegion(m_window, size.cx, size.cy, ScaleDips(kDialogCornerDiameterDips, m_dpi));

    CreateFields(instance);

    // 擁有者停用才是模式對話框；結束時要先恢復，系統才會把啟用交還給它而不是別的程式
    if (owner != nullptr) {
        EnableWindow(owner, FALSE);
    }
    ShowWindow(m_window, SW_SHOW);
    SetForegroundWindow(m_window);
    if (!m_fields.empty()) {
        FocusField(0);
    }
    PumpMessagesUntilFinished();
    StoreFieldValues();
    if (owner != nullptr) {
        EnableWindow(owner, TRUE);
    }
    DestroyWindow(m_window);

    chosen = m_chosen;
    return S_OK;
}

void Dialog::PumpMessagesUntilFinished() {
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
        if (HandleFieldKey(message)) {
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

// 欄位框由對話框自己畫，EDIT 控制項只放文字那一行，垂直置中在框內
void Dialog::CreateFields(HINSTANCE instance) {
    m_fieldBrush = CreateSolidBrush(kDialogSecondaryColor);
    const int inset = ScaleDips(kDialogFieldInsetDips, m_dpi);
    for (std::size_t index = 0; index < m_content.fields.size(); ++index) {
        const RECT& box = m_fieldBounds[index];
        const int textHeight = MeasureTextHeight(m_bodyFont, m_content.fields[index].label, box.right - box.left);
        const HWND field = CreateWindowExW(0, L"EDIT", m_content.fields[index].value->c_str(), kFieldStyle,
                                           box.left + inset, box.top + (box.bottom - box.top - textHeight) / 2,
                                           box.right - box.left - 2 * inset, textHeight, m_window, nullptr, instance, nullptr);
        if (field == nullptr) {
            TraceFailure(L"CreateWindowEx(dialog field)", LastErrorAsHResult());
        } else {
            SendMessageW(field, WM_SETFONT, reinterpret_cast<WPARAM>(m_bodyFont), FALSE);
            SendMessageW(field, EM_SETLIMITTEXT, kFieldTextLimit, 0);
        }
        m_fields.push_back(field);
    }
}

std::optional<std::size_t> Dialog::FocusedField() const {
    const auto found = std::find(m_fields.begin(), m_fields.end(), GetFocus());
    if (found == m_fields.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - m_fields.begin());
}

void Dialog::FocusField(std::size_t index) {
    SetFocus(m_fields[index]);
    SendMessageW(m_fields[index], EM_SETSEL, 0, -1);
    InvalidateRect(m_window, nullptr, FALSE);
}

// 焦點在欄位時按鍵送給 EDIT，Tab、Enter、Esc 要在訊息迴圈先攔下來
bool Dialog::HandleFieldKey(const MSG& message) {
    const std::optional<std::size_t> focused = FocusedField();
    if (message.message != WM_KEYDOWN || !focused) {
        return false;
    }
    switch (message.wParam) {
        case VK_ESCAPE:
            Finish(std::nullopt);
            return true;
        case VK_RETURN:
            Activate(0);
            return true;
        case VK_TAB:
            if (*focused + 1 < m_fields.size()) {
                FocusField(*focused + 1);
            } else {
                m_focused = 0;
                SetFocus(m_window);
                InvalidateRect(m_window, nullptr, FALSE);
            }
            return true;
        default:
            return false;
    }
}

void Dialog::StoreFieldValues() const {
    for (std::size_t index = 0; index < m_fields.size(); ++index) {
        wchar_t text[kFieldTextLimit + 1]{};
        GetWindowTextW(m_fields[index], text, kFieldTextLimit + 1);
        *m_content.fields[index].value = text;
    }
}

void Dialog::Finish(std::optional<std::size_t> chosen) {
    m_chosen = chosen;
    m_finished = true;
    // 訊息迴圈可能正卡在 GetMessage，丟一則空訊息讓它醒來檢查旗標
    PostMessageW(m_window, WM_NULL, 0, 0);
}

void Dialog::Activate(std::size_t index) {
    const DialogButton& button = m_content.buttons[index];
    if (button.action) {
        button.action();
    } else {
        Finish(index);
    }
}

void Dialog::FocusNext() {
    // 最後一顆按鈕之後回到第一個欄位
    if (!m_fields.empty() && m_focused + 1 == m_content.buttons.size()) {
        FocusField(0);
        return;
    }
    m_focused = (m_focused + 1) % m_content.buttons.size();
    InvalidateRect(m_window, nullptr, FALSE);
}

void Dialog::CopyContentToClipboard() {
    std::wstring text = m_content.heading;
    if (!m_content.body.empty()) {
        text += kClipboardParagraphBreak + m_content.body;
    }
    if (!m_content.rows.empty()) {
        text += kClipboardParagraphBreak;
        for (std::size_t index = 0; index < m_content.rows.size(); ++index) {
            text += (index > 0 ? kClipboardLineBreak : L"") + m_content.rows[index].label + kClipboardRowSeparator + m_content.rows[index].value;
        }
    }
    CopyTextToClipboard(m_window, text);
}

LRESULT Dialog::OnHitTest(POINT screenPosition) {
    POINT clientPosition = screenPosition;
    ScreenToClient(m_window, &clientPosition);
    // 沒有標題列，按住按鈕以外的任何地方都能拖曳
    return ButtonAt(clientPosition) ? HTCLIENT : HTCAPTION;
}

void Dialog::OnMouseMove(POINT position) {
    const std::optional<std::size_t> hovered = ButtonAt(position);
    if (hovered != m_hovered) {
        m_hovered = hovered;
        InvalidateRect(m_window, nullptr, FALSE);
    }
    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, m_window, 0};
    TrackMouseEvent(&track);
}

void Dialog::OnLeftButtonDown(POINT position) {
    m_pressed = ButtonAt(position);
    if (m_pressed) {
        m_focused = *m_pressed;
        SetCapture(m_window);
        InvalidateRect(m_window, nullptr, FALSE);
    }
}

void Dialog::OnLeftButtonUp(POINT position) {
    const std::optional<std::size_t> pressed = m_pressed;
    m_pressed.reset();
    if (GetCapture() == m_window) {
        ReleaseCapture();
    }
    InvalidateRect(m_window, nullptr, FALSE);
    // 在同一顆按鈕上放開才算按下；按住後移開再放開視為取消這次點擊
    if (pressed && ButtonAt(position) == pressed) {
        Activate(*pressed);
    }
}

void Dialog::OnKeyDown(WPARAM virtualKey) {
    const bool controlHeld = (GetKeyState(VK_CONTROL) & kKeyDownMask) != 0;
    switch (virtualKey) {
        case VK_ESCAPE:
            Finish(std::nullopt);
            break;
        case VK_TAB:
        case VK_LEFT:
        case VK_RIGHT:
            FocusNext();
            break;
        case VK_RETURN:
        case VK_SPACE:
            Activate(m_focused);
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

LRESULT Dialog::HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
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
        case WM_CTLCOLOREDIT:
            SetTextColor(reinterpret_cast<HDC>(wParam), kGlyphColor);
            SetBkColor(reinterpret_cast<HDC>(wParam), kDialogSecondaryColor);
            return reinterpret_cast<LRESULT>(m_fieldBrush);
        case WM_CLOSE:
            // Alt+F4 視為關閉；預設處理會在還沒恢復擁有者之前就銷毀視窗
            Finish(std::nullopt);
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

void Dialog::PaintButton(HDC deviceContext, std::size_t index) {
    const bool primary = m_content.buttons[index].primary;
    const bool pressed = m_pressed == index;
    const bool hovered = m_hovered == index;
    const COLORREF fill = primary ? (pressed ? kDialogPrimaryPressedColor : hovered ? kDialogPrimaryHoverColor : kDialogPrimaryColor)
                                  : (pressed ? kButtonPressedColor : hovered ? kButtonHoverColor : kDialogSecondaryColor);
    const RECT& bounds = m_buttonBounds[index];
    const int corner = ScaleDips(kDialogButtonCornerDips, m_dpi);
    FillRoundedRectangle(deviceContext, bounds, corner, fill);
    if (m_focused == index && !FocusedField()) {
        DrawFocusRing(deviceContext, bounds, ScaleDips(kDialogFocusRingDips, m_dpi), corner);
    }

    SetTextColor(deviceContext, primary ? kDialogPrimaryTextColor : kGlyphColor);
    RECT textBounds = bounds;
    const HGDIOBJ previousFont = SelectObject(deviceContext, m_bodyFont);
    DrawTextW(deviceContext, m_content.buttons[index].label.c_str(), -1, &textBounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(deviceContext, previousFont);
}

void Dialog::OnPaint() {
    PaintDoubleBuffered(m_window, [this](HDC deviceContext, const RECT& client) {
        const int corner = ScaleDips(kDialogCornerDiameterDips, m_dpi);
        FillRoundedRectangle(deviceContext, RECT{client.left, client.top, client.right, client.bottom}, corner,
                             kToolbarBackgroundColor, kToolbarBorderColor);

        SetBkMode(deviceContext, TRANSPARENT);
        SetTextColor(deviceContext, kGlyphColor);
        HGDIOBJ previousFont = SelectObject(deviceContext, m_headingFont);
        DrawTextW(deviceContext, m_content.heading.c_str(), -1, &m_headingBounds, kTextFormat);
        SelectObject(deviceContext, m_bodyFont);
        if (!m_content.body.empty()) {
            SetTextColor(deviceContext, kStatusTextColor);
            DrawTextW(deviceContext, m_content.body.c_str(), -1, &m_bodyBounds, kTextFormat);
        }
        for (std::size_t index = 0; index < m_rowBounds.size(); ++index) {
            SetTextColor(deviceContext, kStatusTextColor);
            DrawTextW(deviceContext, m_content.rows[index].label.c_str(), -1, &m_rowBounds[index].label, kTextFormat);
            SetTextColor(deviceContext, kGlyphColor);
            DrawTextW(deviceContext, m_content.rows[index].value.c_str(), -1, &m_rowBounds[index].value, kTextFormat);
        }
        for (std::size_t index = 0; index < m_fieldBounds.size(); ++index) {
            SetTextColor(deviceContext, kStatusTextColor);
            DrawTextW(deviceContext, m_content.fields[index].label.c_str(), -1, &m_fieldLabelBounds[index],
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            const int fieldCorner = ScaleDips(kDialogButtonCornerDips, m_dpi);
            FillRoundedRectangle(deviceContext, m_fieldBounds[index], fieldCorner, kDialogSecondaryColor);
            if (FocusedField() == index) {
                DrawFocusRing(deviceContext, m_fieldBounds[index], ScaleDips(kDialogFocusRingDips, m_dpi), fieldCorner);
            }
        }
        SelectObject(deviceContext, previousFont);

        for (std::size_t index = 0; index < m_buttonBounds.size(); ++index) {
            PaintButton(deviceContext, index);
        }
    });
}

}  // namespace simulator
