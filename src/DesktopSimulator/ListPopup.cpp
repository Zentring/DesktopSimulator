#include "ListPopup.h"

#include <windowsx.h>

#include <algorithm>

#include "AppConstants.h"
#include "DoubleBuffer.h"
#include "Dpi.h"
#include "ErrorText.h"
#include "RoundedRegion.h"
#include "Theme.h"
#include "IconPainter.h"
#include "UiFont.h"
#include "WorkArea.h"

namespace simulator {
namespace {

constexpr DWORD kListStyle = WS_POPUP;
// 置頂才不會被外框蓋住；不出現在工作列
constexpr DWORD kListExStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW;

bool Contains(const RECT& bounds, POINT position) {
    return PtInRect(&bounds, position) != FALSE;
}

}  // namespace

ListPopup::~ListPopup() {
    for (const HFONT font : {m_textFont}) {
        if (font != nullptr) {
            DeleteObject(font);
        }
    }
}

HRESULT ListPopup::Create(HINSTANCE instance, HWND owner) {
    if (!RegisterWindowClass(instance)) {
        return Traced(LastErrorAsHResult(), L"RegisterClassEx(list)");
    }
    const HWND created = CreateWindowExW(kListExStyle, kListWindowClassName, nullptr, kListStyle, 0, 0, 1, 1, owner,
                                         nullptr, instance, this);
    if (created == nullptr) {
        m_window = nullptr;
        return Traced(LastErrorAsHResult(), L"CreateWindowEx(list)");
    }
    return S_OK;
}

bool ListPopup::RegisterWindowClass(HINSTANCE instance) {
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &ForwardWindowMessage<ListPopup>;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kListWindowClassName;
    // 同一個類別只註冊一次；重複註冊視為成功
    return RegisterClassExW(&windowClass) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

void ListPopup::RecreateFonts(UINT dpi) {
    for (HFONT* font : {&m_textFont}) {
        if (*font != nullptr) {
            DeleteObject(*font);
        }
    }
    m_textFont = CreateMessageFont(dpi);
}

SIZE ListPopup::MeasureContent() const {
    const HDC deviceContext = GetDC(m_window);
    const HGDIOBJ previousFont = SelectObject(deviceContext, m_textFont);
    int widestText = 0;
    for (const ListItem& item : m_items) {
        RECT textBounds{};
        DrawTextW(deviceContext, item.text.c_str(), -1, &textBounds, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
        widestText = std::max(widestText, static_cast<int>(textBounds.right - textBounds.left));
    }
    SelectObject(deviceContext, previousFont);
    ReleaseDC(m_window, deviceContext);

    const int paddingX = ScaleDips(kListPaddingXDips, m_dpi);
    const int paddingY = ScaleDips(kListPaddingYDips, m_dpi);
    const int checkColumn = ScaleDips(kListCheckColumnDips, m_dpi);
    const int itemHeight = ScaleDips(kListItemHeightDips, m_dpi);
    return SIZE{2 * paddingX + checkColumn + widestText,
                2 * paddingY + static_cast<int>(m_items.size()) * itemHeight};
}

RECT ListPopup::ItemBounds(std::size_t index) const {
    RECT client{};
    GetClientRect(m_window, &client);
    const int paddingX = ScaleDips(kListInsetDips, m_dpi);
    const int paddingY = ScaleDips(kListPaddingYDips, m_dpi);
    const int itemHeight = ScaleDips(kListItemHeightDips, m_dpi);
    const int top = client.top + paddingY + static_cast<int>(index) * itemHeight;
    return RECT{client.left + paddingX, top, client.right - paddingX, top + itemHeight};
}

std::optional<std::size_t> ListPopup::ItemAt(POINT position) const {
    for (std::size_t index = 0; index < m_items.size(); ++index) {
        if (Contains(ItemBounds(index), position)) {
            return index;
        }
    }
    return std::nullopt;
}

void ListPopup::Show(std::vector<ListItem> items, const RECT& anchor, UINT dpi, ChosenHandler onChosen) {
    if (m_window == nullptr || items.empty()) {
        return;
    }
    if (dpi != m_dpi || m_textFont == nullptr) {
        RecreateFonts(dpi);
    }
    m_dpi = dpi;
    m_items = std::move(items);
    m_onChosen = std::move(onChosen);

    // 鍵盤操作從目前選取的項目開始
    const auto checked = std::find_if(m_items.begin(), m_items.end(), [](const ListItem& item) { return item.checked; });
    m_highlighted = checked != m_items.end() ? std::size_t(checked - m_items.begin()) : std::size_t(0);

    const SIZE size = MeasureContent();
    const POINT origin = PlaceBeside(anchor, size, ScaleDips(kTooltipAnchorGapDips, dpi));
    SetWindowPos(m_window, HWND_TOPMOST, origin.x, origin.y, size.cx, size.cy, SWP_NOACTIVATE);
    ApplyRoundedRegion(m_window, size.cx, size.cy, ScaleDips(kListCornerDiameterDips, dpi));
    InvalidateRect(m_window, nullptr, FALSE);

    ShowWindow(m_window, SW_SHOW);
    // 工具列不取得焦點，所以前景可能是別的程式；要由本視窗成為前景，點擊別處時才會收到失去啟用
    SetForegroundWindow(m_window);
    SetCapture(m_window);
}

void ListPopup::Close() {
    if (m_window == nullptr || !IsWindowVisible(m_window)) {
        return;
    }
    if (GetCapture() == m_window) {
        ReleaseCapture();
    }
    ShowWindow(m_window, SW_HIDE);
}

void ListPopup::Choose(std::size_t index) {
    // 先收起再通知，呼叫端接著顯示訊息或重排視窗時清單不會擋在前面
    const ChosenHandler handler = m_onChosen;
    Close();
    if (handler) {
        handler(index);
    }
}

void ListPopup::MoveHighlight(int step) {
    const int count = static_cast<int>(m_items.size());
    const int current = m_highlighted ? static_cast<int>(*m_highlighted) : (step > 0 ? -1 : count);
    m_highlighted = static_cast<std::size_t>((current + step + count) % count);
    InvalidateRect(m_window, nullptr, FALSE);
}

LRESULT ListPopup::HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            OnPaint();
            return 0;
        case WM_MOUSEMOVE:
            OnMouseMove(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;
        case WM_LBUTTONUP:
            OnLeftButtonUp(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;
        case WM_KEYDOWN:
            OnKeyDown(wParam);
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                Close();
            }
            return 0;
        case WM_CLOSE:
            // 預設處理會銷毀視窗，之後清單就再也叫不出來；Alt+F4 只該收起清單
            Close();
            return 0;
        case WM_CAPTURECHANGED:
            // 擷取被別的視窗搶走（例如彈出系統對話框）就一併收起
            if (reinterpret_cast<HWND>(lParam) != window) {
                Close();
            }
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

void ListPopup::OnMouseMove(POINT position) {
    const std::optional<std::size_t> hovered = ItemAt(position);
    if (hovered && hovered != m_highlighted) {
        m_highlighted = hovered;
        InvalidateRect(m_window, nullptr, FALSE);
    }
}

void ListPopup::OnLeftButtonUp(POINT position) {
    RECT client{};
    GetClientRect(m_window, &client);
    if (!Contains(client, position)) {
        Close();
        return;
    }
    if (const std::optional<std::size_t> item = ItemAt(position)) {
        Choose(*item);
    }
}

void ListPopup::OnKeyDown(WPARAM virtualKey) {
    switch (virtualKey) {
        case VK_UP:
            MoveHighlight(-1);
            break;
        case VK_DOWN:
            MoveHighlight(1);
            break;
        case VK_HOME:
            m_highlighted = 0;
            InvalidateRect(m_window, nullptr, FALSE);
            break;
        case VK_END:
            m_highlighted = m_items.size() - 1;
            InvalidateRect(m_window, nullptr, FALSE);
            break;
        case VK_RETURN:
        case VK_SPACE:
            if (m_highlighted) {
                Choose(*m_highlighted);
            }
            break;
        case VK_ESCAPE:
            Close();
            break;
        default:
            break;
    }
}

void ListPopup::OnPaint() {
    PaintDoubleBuffered(m_window, [this](HDC deviceContext, const RECT& client) {
        const int corner = ScaleDips(kListCornerDiameterDips, m_dpi);
        const HBRUSH background = CreateSolidBrush(kToolbarBackgroundColor);
        const HPEN border = CreatePen(PS_SOLID, 1, kToolbarBorderColor);
        const HGDIOBJ previousBrush = SelectObject(deviceContext, background);
        const HGDIOBJ previousPen = SelectObject(deviceContext, border);
        RoundRect(deviceContext, client.left, client.top, client.right, client.bottom, corner, corner);
        SelectObject(deviceContext, previousPen);
        SelectObject(deviceContext, previousBrush);
        DeleteObject(border);
        DeleteObject(background);

        SetBkMode(deviceContext, TRANSPARENT);
        SetTextColor(deviceContext, kGlyphColor);
        const int checkColumn = ScaleDips(kListCheckColumnDips, m_dpi);
        const int itemCorner = ScaleDips(kToolbarButtonCornerDips, m_dpi);
        for (std::size_t index = 0; index < m_items.size(); ++index) {
            const RECT bounds = ItemBounds(index);
            if (m_highlighted == index) {
                const HBRUSH highlight = CreateSolidBrush(kButtonHoverColor);
                const HGDIOBJ brushBefore = SelectObject(deviceContext, highlight);
                const HGDIOBJ penBefore = SelectObject(deviceContext, GetStockObject(NULL_PEN));
                RoundRect(deviceContext, bounds.left, bounds.top, bounds.right + 1, bounds.bottom + 1, itemCorner,
                          itemCorner);
                SelectObject(deviceContext, penBefore);
                SelectObject(deviceContext, brushBefore);
                DeleteObject(highlight);
            }

            const int textInset = ScaleDips(kListPaddingXDips - kListInsetDips, m_dpi);
            RECT checkBounds{bounds.left + textInset, bounds.top, bounds.left + textInset + checkColumn, bounds.bottom};
            if (m_items[index].checked) {
                const int iconSize = ScaleDips(kListCheckIconDips, m_dpi);
                const int iconTop = checkBounds.top + (checkBounds.bottom - checkBounds.top - iconSize) / 2;
                DrawIcon(deviceContext, Icon::Check,
                         RECT{checkBounds.left, iconTop, checkBounds.left + iconSize, iconTop + iconSize}, kGlyphColor);
            }

            RECT textBounds{checkBounds.right, bounds.top, bounds.right, bounds.bottom};
            const HGDIOBJ fontBefore = SelectObject(deviceContext, m_textFont);
            DrawTextW(deviceContext, m_items[index].text.c_str(), -1, &textBounds,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            SelectObject(deviceContext, fontBefore);
        }
    });
}

}  // namespace simulator
