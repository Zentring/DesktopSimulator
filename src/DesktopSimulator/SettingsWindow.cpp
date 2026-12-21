#include "SettingsWindow.h"

#include <windowsx.h>

#include <algorithm>

#include "AppConstants.h"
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

constexpr DWORD kWindowStyle = WS_POPUP;
constexpr UINT kTextFormat = DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX;
constexpr UINT kSingleLineFormat = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;
// PageUp 與 PageDown 一次捲動的比例，留一點重疊讓使用者接得上上一頁
constexpr int kPageScrollPercent = 90;

}  // namespace

SettingsWindow::~SettingsWindow() {
    Close();
    for (const HFONT font : {m_headingFont, m_bodyFont, m_iconFont}) {
        if (font != nullptr) {
            DeleteObject(font);
        }
    }
}

bool SettingsWindow::RegisterWindowClass(HINSTANCE instance) {
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &ForwardWindowMessage<SettingsWindow>;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kSettingsWindowClassName;
    // 同一個類別只註冊一次；重複註冊視為成功
    return RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

HRESULT SettingsWindow::Show(HWND owner, std::wstring title, SettingsContentProvider provider) {
    if (m_window != nullptr) {
        Reload();
        SetForegroundWindow(m_window);
        return S_OK;
    }
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!RegisterWindowClass(instance)) {
        return Traced(LastErrorAsHResult(), L"RegisterClassEx(settings)");
    }
    m_owner = owner;
    m_title = std::move(title);
    m_provider = std::move(provider);
    m_dpi = owner != nullptr ? GetDpiForWindow(owner) : GetDpiForSystem();
    m_scrollOffset = 0;
    m_focusedAction = 0;
    m_keyboardFocusVisible = false;
    m_hovered = Target{};
    m_pressed = Target{};

    const HWND created =
        CreateWindowExW(0, kSettingsWindowClassName, m_title.c_str(), kWindowStyle, 0, 0, 1, 1, owner, nullptr, instance, this);
    if (created == nullptr) {
        m_window = nullptr;
        return Traced(LastErrorAsHResult(), L"CreateWindowEx(settings)");
    }
    RecreateFonts();
    Reload();
    ShowWindow(m_window, SW_SHOW);
    SetForegroundWindow(m_window);
    return S_OK;
}

void SettingsWindow::Close() {
    if (m_window != nullptr) {
        DestroyWindow(m_window);
    }
}

void SettingsWindow::RefreshIfOpen() {
    if (m_window != nullptr && !m_isRunningAction) {
        Reload();
    }
}

void SettingsWindow::RecreateFonts() {
    for (HFONT* font : {&m_headingFont, &m_bodyFont, &m_iconFont}) {
        if (*font != nullptr) {
            DeleteObject(*font);
        }
    }
    m_headingFont = CreateHeadingFont(m_dpi);
    m_bodyFont = CreateMessageFont(m_dpi);
    m_iconFont = CreateFaceFont(kIconFontFace, kSettingsCloseGlyphDips, m_dpi);
}

int SettingsWindow::MeasureTextHeight(HFONT font, const std::wstring& text, int width) const {
    const HDC deviceContext = GetDC(m_window);
    const HGDIOBJ previousFont = SelectObject(deviceContext, font);
    RECT bounds{0, 0, width, 0};
    DrawTextW(deviceContext, text.c_str(), -1, &bounds, kTextFormat | DT_CALCRECT);
    SelectObject(deviceContext, previousFont);
    ReleaseDC(m_window, deviceContext);
    return bounds.bottom - bounds.top;
}

int SettingsWindow::MeasureTextWidth(HFONT font, const std::wstring& text) const {
    const HDC deviceContext = GetDC(m_window);
    const HGDIOBJ previousFont = SelectObject(deviceContext, font);
    RECT bounds{};
    DrawTextW(deviceContext, text.c_str(), -1, &bounds, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
    SelectObject(deviceContext, previousFont);
    ReleaseDC(m_window, deviceContext);
    return bounds.right - bounds.left;
}

// 由上而下排：每個區段的標題、說明，再來是一張張卡片。卡片內左邊是標籤與目前值，右邊是動作按鈕，
// 說明文字佔整個卡片寬度放在下面。左側文字至少留一半寬度，按鈕多或文字長時才不會被擠成一條
SIZE SettingsWindow::LayoutContent(int width) {
    const int padding = ScaleDips(kSettingsPaddingDips, m_dpi);
    const int cardPadding = ScaleDips(kSettingsCardPaddingDips, m_dpi);
    const int cardGap = ScaleDips(kSettingsCardGapDips, m_dpi);
    const int sectionGap = ScaleDips(kSettingsSectionGapDips, m_dpi);
    const int headingGap = ScaleDips(kDialogHeadingGapDips, m_dpi);
    const int textGap = ScaleDips(kSettingsTextGapDips, m_dpi);
    const int actionGap = ScaleDips(kSettingsActionGapDips, m_dpi);
    const int buttonHeight = ScaleDips(kDialogButtonHeightDips, m_dpi);
    const int buttonSpacing = ScaleDips(kDialogButtonSpacingDips, m_dpi);
    const int contentWidth = width - 2 * padding;
    const int innerWidth = contentWidth - 2 * cardPadding;

    m_layout.clear();
    m_actionRefs.clear();
    m_actionBounds.clear();

    int top = 0;
    for (std::size_t sectionIndex = 0; sectionIndex < m_sections.size(); ++sectionIndex) {
        const SettingsSection& section = m_sections[sectionIndex];
        SectionLayout sectionLayout;
        top += sectionIndex > 0 ? sectionGap : 0;

        const int headingHeight = MeasureTextHeight(m_headingFont, section.heading, contentWidth);
        sectionLayout.heading = RECT{padding, top, padding + contentWidth, top + headingHeight};
        top += headingHeight;
        if (!section.intro.empty()) {
            top += textGap;
            const int introHeight = MeasureTextHeight(m_bodyFont, section.intro, contentWidth);
            sectionLayout.intro = RECT{padding, top, padding + contentWidth, top + introHeight};
            top += introHeight;
        }
        top += headingGap;

        for (std::size_t rowIndex = 0; rowIndex < section.rows.size(); ++rowIndex) {
            const SettingsRow& row = section.rows[rowIndex];
            RowLayout rowLayout;

            std::vector<int> buttonWidths;
            int actionsWidth = 0;
            for (const SettingsAction& action : row.actions) {
                const int minimum = ScaleDips(kDialogButtonMinWidthDips, m_dpi);
                const int buttonWidth =
                    std::max(minimum, MeasureTextWidth(m_bodyFont, action.label) + 2 * ScaleDips(kDialogButtonPaddingXDips, m_dpi));
                buttonWidths.push_back(buttonWidth);
                actionsWidth += buttonWidth + (actionsWidth > 0 ? buttonSpacing : 0);
            }

            const int leftWidth = row.actions.empty() ? innerWidth : std::max(innerWidth / 2, innerWidth - actionsWidth - actionGap);
            const int labelHeight = MeasureTextHeight(m_bodyFont, row.label, leftWidth);
            const int valueHeight = row.value.empty() ? 0 : MeasureTextHeight(m_bodyFont, row.value, leftWidth);
            const int leftHeight = labelHeight + (valueHeight > 0 ? textGap + valueHeight : 0);
            const int blockHeight = std::max(leftHeight, row.actions.empty() ? 0 : buttonHeight);
            const int descriptionHeight = row.description.empty() ? 0 : MeasureTextHeight(m_bodyFont, row.description, innerWidth);

            const int cardHeight = cardPadding + blockHeight + (descriptionHeight > 0 ? 2 * textGap + descriptionHeight : 0) + cardPadding;
            rowLayout.card = RECT{padding, top, padding + contentWidth, top + cardHeight};

            const int left = padding + cardPadding;
            const int blockTop = top + cardPadding;
            const int leftTop = blockTop + (blockHeight - leftHeight) / 2;
            rowLayout.label = RECT{left, leftTop, left + leftWidth, leftTop + labelHeight};
            rowLayout.value = RECT{left, rowLayout.label.bottom + textGap, left + leftWidth, rowLayout.label.bottom + textGap + valueHeight};
            rowLayout.description = RECT{left, blockTop + blockHeight + 2 * textGap, left + innerWidth,
                                         blockTop + blockHeight + 2 * textGap + descriptionHeight};

            int buttonLeft = padding + contentWidth - cardPadding - actionsWidth;
            const int buttonTop = blockTop + (blockHeight - buttonHeight) / 2;
            for (std::size_t actionIndex = 0; actionIndex < row.actions.size(); ++actionIndex) {
                const RECT bounds{buttonLeft, buttonTop, buttonLeft + buttonWidths[actionIndex], buttonTop + buttonHeight};
                rowLayout.actions.push_back(bounds);
                m_actionRefs.push_back(ActionRef{sectionIndex, rowIndex, actionIndex});
                m_actionBounds.push_back(bounds);
                buttonLeft = bounds.right + buttonSpacing;
            }

            top += cardHeight + cardGap;
            sectionLayout.rows.push_back(std::move(rowLayout));
        }
        top -= section.rows.empty() ? 0 : cardGap;
        m_layout.push_back(std::move(sectionLayout));
    }
    m_contentHeight = top + padding;
    return SIZE{width, m_contentHeight};
}

// 視窗高度跟著內容，超過螢幕工作區的一定比例就停在那裡，其餘用捲動。
// 第一次顯示時置中於主視窗；之後內容變動只調整大小，不搬動使用者拖過的位置
void SettingsWindow::ApplyLayout() {
    const bool firstPlacement = !IsWindowVisible(m_window);
    const int titleHeight = ScaleDips(kSettingsTitleHeightDips, m_dpi);
    const int width = ScaleDips(kSettingsWidthDips, m_dpi);
    LayoutContent(width);

    RECT around{};
    if (m_owner == nullptr || !GetWindowRect(m_owner, &around)) {
        around = RECT{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    RECT current{};
    GetWindowRect(m_window, &current);
    const RECT workArea = WorkAreaNear(firstPlacement ? around : current);
    const int maxHeight = (workArea.bottom - workArea.top) * kSettingsMaxHeightPercent / 100;
    const int height = std::min(titleHeight + m_contentHeight, maxHeight);

    const SIZE size{width, height};
    POINT origin = firstPlacement ? CenterInWorkArea(around, size) : POINT{current.left, current.top};
    origin.y = std::min<LONG>(origin.y, std::max<LONG>(workArea.top, workArea.bottom - height));
    SetWindowPos(m_window, HWND_TOP, origin.x, origin.y, size.cx, size.cy, SWP_NOACTIVATE);
    ApplyRoundedRegion(m_window, size.cx, size.cy, ScaleDips(kDialogCornerDiameterDips, m_dpi));

    ScrollTo(m_scrollOffset);
    if (!m_actionRefs.empty()) {
        m_focusedAction = std::min(m_focusedAction, m_actionRefs.size() - 1);
    }
    InvalidateRect(m_window, nullptr, FALSE);
}

void SettingsWindow::Reload() {
    m_sections = m_provider ? m_provider() : std::vector<SettingsSection>{};
    ApplyLayout();
    if (m_reloadedHandler) {
        m_reloadedHandler();
    }
}

int SettingsWindow::ViewportHeight() const {
    RECT client{};
    GetClientRect(m_window, &client);
    return client.bottom - ScaleDips(kSettingsTitleHeightDips, m_dpi);
}

int SettingsWindow::MaxScrollOffset() const {
    return std::max(0, m_contentHeight - ViewportHeight());
}

void SettingsWindow::ScrollTo(int offset) {
    const int clamped = std::clamp(offset, 0, MaxScrollOffset());
    if (clamped != m_scrollOffset) {
        m_scrollOffset = clamped;
        InvalidateRect(m_window, nullptr, FALSE);
    } else {
        m_scrollOffset = clamped;
    }
}

void SettingsWindow::EnsureActionVisible(std::size_t actionIndex) {
    const RECT& bounds = m_actionBounds[actionIndex];
    const int margin = ScaleDips(kSettingsCardPaddingDips, m_dpi);
    if (bounds.top - margin < m_scrollOffset) {
        ScrollTo(bounds.top - margin);
    } else if (bounds.bottom + margin > m_scrollOffset + ViewportHeight()) {
        ScrollTo(bounds.bottom + margin - ViewportHeight());
    }
}

RECT SettingsWindow::CloseBounds() const {
    RECT client{};
    GetClientRect(m_window, &client);
    const int size = ScaleDips(kSettingsCloseSizeDips, m_dpi);
    const int margin = (ScaleDips(kSettingsTitleHeightDips, m_dpi) - size) / 2;
    return RECT{client.right - margin - size, margin, client.right - margin, margin + size};
}

SettingsWindow::Target SettingsWindow::TargetAt(POINT clientPosition) const {
    Target target;
    const RECT close = CloseBounds();
    if (Contains(close, clientPosition)) {
        target.close = true;
        return target;
    }
    const int titleHeight = ScaleDips(kSettingsTitleHeightDips, m_dpi);
    if (clientPosition.y < titleHeight) {
        return target;
    }
    const POINT contentPosition{clientPosition.x, clientPosition.y - titleHeight + m_scrollOffset};
    for (std::size_t index = 0; index < m_actionBounds.size(); ++index) {
        if (Contains(m_actionBounds[index], contentPosition)) {
            target.action = index;
            return target;
        }
    }
    return target;
}

void SettingsWindow::Activate(const Target& target) {
    if (target.close) {
        Close();
    } else if (target.action) {
        RunAction(*target.action);
    }
}

// 動作可能顯示訊息方塊而再次進入訊息迴圈，所以用旗標擋掉動作執行中的重複觸發與重新啟用造成的重載；
// 動作結束後統一重載一次。動作先複製出來，因為重載會換掉 m_sections
void SettingsWindow::RunAction(std::size_t actionIndex) {
    if (m_isRunningAction) {
        return;
    }
    const ActionRef& reference = m_actionRefs[actionIndex];
    const std::function<void()> run = m_sections[reference.section].rows[reference.row].actions[reference.action].run;
    m_isRunningAction = true;
    if (run) {
        run();
    }
    m_isRunningAction = false;
    if (m_window == nullptr) {
        return;
    }
    Reload();
}

void SettingsWindow::FocusNext(bool backwards) {
    if (m_actionRefs.empty()) {
        return;
    }
    const std::size_t count = m_actionRefs.size();
    m_focusedAction = (m_focusedAction + (backwards ? count - 1 : 1)) % count;
    EnsureActionVisible(m_focusedAction);
    InvalidateRect(m_window, nullptr, FALSE);
}

LRESULT SettingsWindow::OnHitTest(POINT screenPosition) {
    POINT clientPosition = screenPosition;
    ScreenToClient(m_window, &clientPosition);
    const Target target = TargetAt(clientPosition);
    // 沒有標題列，按住按鈕以外的任何地方都能拖曳
    return (target.close || target.action) ? HTCLIENT : HTCAPTION;
}

void SettingsWindow::OnMouseMove(POINT position) {
    const Target hovered = TargetAt(position);
    if (!(hovered == m_hovered)) {
        m_hovered = hovered;
        InvalidateRect(m_window, nullptr, FALSE);
    }
    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, m_window, 0};
    TrackMouseEvent(&track);
}

void SettingsWindow::OnLeftButtonDown(POINT position) {
    m_pressed = TargetAt(position);
    m_keyboardFocusVisible = false;
    if (m_pressed.close || m_pressed.action) {
        if (m_pressed.action) {
            m_focusedAction = *m_pressed.action;
        }
        SetCapture(m_window);
        InvalidateRect(m_window, nullptr, FALSE);
    }
}

void SettingsWindow::OnLeftButtonUp(POINT position) {
    const Target pressed = m_pressed;
    m_pressed = Target{};
    if (GetCapture() == m_window) {
        ReleaseCapture();
    }
    InvalidateRect(m_window, nullptr, FALSE);
    // 在同一顆按鈕上放開才算按下；按住後移開再放開視為取消這次點擊
    if (TargetAt(position) == pressed) {
        Activate(pressed);
    }
}

void SettingsWindow::OnMouseWheel(int wheelDelta) {
    ScrollTo(m_scrollOffset - wheelDelta * ScaleDips(kSettingsScrollStepDips, m_dpi) / WHEEL_DELTA);
}

void SettingsWindow::OnKeyDown(WPARAM virtualKey) {
    const bool shiftHeld = (GetKeyState(VK_SHIFT) & kKeyDownMask) != 0;
    const int page = ViewportHeight() * kPageScrollPercent / 100;
    const int step = ScaleDips(kSettingsScrollStepDips, m_dpi);
    switch (virtualKey) {
        case VK_ESCAPE:
            Close();
            break;
        case VK_TAB:
            m_keyboardFocusVisible = true;
            FocusNext(shiftHeld);
            break;
        case VK_RETURN:
        case VK_SPACE:
            m_keyboardFocusVisible = true;
            if (!m_actionRefs.empty()) {
                RunAction(m_focusedAction);
            }
            break;
        case VK_UP:
            ScrollTo(m_scrollOffset - step);
            break;
        case VK_DOWN:
            ScrollTo(m_scrollOffset + step);
            break;
        case VK_PRIOR:
            ScrollTo(m_scrollOffset - page);
            break;
        case VK_NEXT:
            ScrollTo(m_scrollOffset + page);
            break;
        case VK_HOME:
            ScrollTo(0);
            break;
        case VK_END:
            ScrollTo(MaxScrollOffset());
            break;
        default:
            break;
    }
}

void SettingsWindow::OnDpiChanged(UINT dpi, const RECT& suggested) {
    m_dpi = dpi;
    RecreateFonts();
    SetWindowPos(m_window, nullptr, suggested.left, suggested.top, suggested.right - suggested.left, suggested.bottom - suggested.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    ApplyLayout();
}

LRESULT SettingsWindow::HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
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
            m_hovered = Target{};
            InvalidateRect(m_window, nullptr, FALSE);
            return 0;
        case WM_LBUTTONDOWN:
            OnLeftButtonDown(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;
        case WM_LBUTTONUP:
            OnLeftButtonUp(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;
        case WM_MOUSEWHEEL:
            OnMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam));
            return 0;
        case WM_KEYDOWN:
            OnKeyDown(wParam);
            return 0;
        case WM_ACTIVATE:
            // 回到這個視窗時重新讀取：代理程式可能在別處啟動或結束，設定也可能被別的程序改過
            if (LOWORD(wParam) != WA_INACTIVE && !m_isRunningAction) {
                Reload();
            }
            return 0;
        case WM_DPICHANGED:
            OnDpiChanged(HIWORD(wParam), *reinterpret_cast<const RECT*>(lParam));
            return 0;
        case WM_CLOSE:
            DestroyWindow(window);
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

void SettingsWindow::PaintAction(HDC deviceContext, std::size_t actionIndex) const {
    const ActionRef& reference = m_actionRefs[actionIndex];
    const SettingsAction& action = m_sections[reference.section].rows[reference.row].actions[reference.action];
    const bool pressed = m_pressed.action == actionIndex;
    const bool hovered = m_hovered.action == actionIndex;
    const COLORREF fill = action.primary ? (pressed ? kDialogPrimaryPressedColor : hovered ? kDialogPrimaryHoverColor : kDialogPrimaryColor)
                                         : (pressed ? kButtonPressedColor : hovered ? kButtonHoverColor : kDialogSecondaryColor);
    const RECT& bounds = m_actionBounds[actionIndex];
    const int corner = ScaleDips(kDialogButtonCornerDips, m_dpi);
    FillRoundedRectangle(deviceContext, bounds, corner, fill);
    if (m_keyboardFocusVisible && m_focusedAction == actionIndex) {
        DrawFocusRing(deviceContext, bounds, ScaleDips(kDialogFocusRingDips, m_dpi), corner);
    }
    SetTextColor(deviceContext, action.primary ? kDialogPrimaryTextColor : kGlyphColor);
    RECT textBounds = bounds;
    DrawTextW(deviceContext, action.label.c_str(), -1, &textBounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void SettingsWindow::PaintCloseButton(HDC deviceContext) const {
    const RECT bounds = CloseBounds();
    if (m_pressed.close || m_hovered.close) {
        FillRoundedRectangle(deviceContext, bounds, ScaleDips(kDialogButtonCornerDips, m_dpi),
                             m_pressed.close ? kButtonPressedColor : kButtonHoverColor);
    }
    const HGDIOBJ previousFont = SelectObject(deviceContext, m_iconFont);
    SetTextColor(deviceContext, kGlyphColor);
    RECT glyphBounds = bounds;
    DrawTextW(deviceContext, kGlyphClose, -1, &glyphBounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(deviceContext, previousFont);
}

void SettingsWindow::PaintScrollbar(HDC deviceContext) const {
    const int maxOffset = MaxScrollOffset();
    if (maxOffset == 0) {
        return;
    }
    const int titleHeight = ScaleDips(kSettingsTitleHeightDips, m_dpi);
    const int viewport = ViewportHeight();
    const int thumbHeight = std::max(ScaleDips(kSettingsCardPaddingDips, m_dpi), viewport * viewport / m_contentHeight);
    const int thumbTop = titleHeight + (viewport - thumbHeight) * m_scrollOffset / maxOffset;
    RECT client{};
    GetClientRect(m_window, &client);
    const int thumbWidth = ScaleDips(kSettingsScrollbarWidthDips, m_dpi);
    const RECT thumb{client.right - 2 * thumbWidth, thumbTop, client.right - thumbWidth, thumbTop + thumbHeight};
    FillRoundedRectangle(deviceContext, thumb, thumbWidth, kSettingsScrollbarColor);
}

void SettingsWindow::OnPaint() {
    PaintDoubleBuffered(m_window, [this](HDC deviceContext, const RECT& client) {
        FillRoundedRectangle(deviceContext, client, ScaleDips(kDialogCornerDiameterDips, m_dpi), kToolbarBackgroundColor,
                             kToolbarBorderColor);
        SetBkMode(deviceContext, TRANSPARENT);

        const int padding = ScaleDips(kSettingsPaddingDips, m_dpi);
        const int titleHeight = ScaleDips(kSettingsTitleHeightDips, m_dpi);
        HGDIOBJ previousFont = SelectObject(deviceContext, m_headingFont);
        SetTextColor(deviceContext, kGlyphColor);
        RECT titleBounds{padding, 0, CloseBounds().left, titleHeight};
        DrawTextW(deviceContext, m_title.c_str(), -1, &titleBounds, kSingleLineFormat);
        PaintCloseButton(deviceContext);

        // 內容用內容座標繪製：把原點移到可捲動區域左上角再扣掉捲動量，並裁在標題列以下
        const int saved = SaveDC(deviceContext);
        IntersectClipRect(deviceContext, 0, titleHeight, client.right, client.bottom);
        SetViewportOrgEx(deviceContext, 0, titleHeight - m_scrollOffset, nullptr);
        const int cardCorner = ScaleDips(kSettingsCardCornerDips, m_dpi);
        for (std::size_t sectionIndex = 0; sectionIndex < m_layout.size(); ++sectionIndex) {
            const SettingsSection& section = m_sections[sectionIndex];
            const SectionLayout& sectionLayout = m_layout[sectionIndex];
            SelectObject(deviceContext, m_headingFont);
            SetTextColor(deviceContext, kGlyphColor);
            DrawTextW(deviceContext, section.heading.c_str(), -1, const_cast<RECT*>(&sectionLayout.heading), kTextFormat);
            SelectObject(deviceContext, m_bodyFont);
            if (!section.intro.empty()) {
                SetTextColor(deviceContext, kStatusTextColor);
                DrawTextW(deviceContext, section.intro.c_str(), -1, const_cast<RECT*>(&sectionLayout.intro), kTextFormat);
            }
            for (std::size_t rowIndex = 0; rowIndex < section.rows.size(); ++rowIndex) {
                const SettingsRow& row = section.rows[rowIndex];
                const RowLayout& rowLayout = sectionLayout.rows[rowIndex];
                FillRoundedRectangle(deviceContext, rowLayout.card, cardCorner, kSettingsCardColor);
                SetTextColor(deviceContext, kGlyphColor);
                DrawTextW(deviceContext, row.label.c_str(), -1, const_cast<RECT*>(&rowLayout.label), kTextFormat);
                if (!row.value.empty()) {
                    SetTextColor(deviceContext, kStatusTextColor);
                    DrawTextW(deviceContext, row.value.c_str(), -1, const_cast<RECT*>(&rowLayout.value), kTextFormat);
                }
                if (!row.description.empty()) {
                    SetTextColor(deviceContext, kSettingsDescriptionColor);
                    DrawTextW(deviceContext, row.description.c_str(), -1, const_cast<RECT*>(&rowLayout.description), kTextFormat);
                }
            }
        }
        for (std::size_t index = 0; index < m_actionRefs.size(); ++index) {
            PaintAction(deviceContext, index);
        }
        RestoreDC(deviceContext, saved);
        SelectObject(deviceContext, previousFont);
        PaintScrollbar(deviceContext);
    });
}

}  // namespace simulator
