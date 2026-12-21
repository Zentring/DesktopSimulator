#include "Toolbar.h"

#include <commctrl.h>

#include <iterator>

#include "Dpi.h"
#include "ErrorText.h"
#include "Theme.h"
#include "UiText.h"

namespace simulator {
namespace {

struct ButtonSpec {
    ToolbarCommand command;
    const wchar_t* glyph;
    const wchar_t* tooltip;
    bool startsGroup;  // 與上一顆之間留較大的間距
};

// 順序即由上到下的排列
constexpr ButtonSpec kButtonSpecs[] = {
    {ToolbarCommand::Close, kGlyphClose, kTooltipClose, false},
    {ToolbarCommand::Minimize, kGlyphMinimize, kTooltipMinimize, false},
    {ToolbarCommand::Topmost, kGlyphTopmost, kTooltipTopmost, true},
    {ToolbarCommand::Touch, kGlyphTouch, kTooltipTouch, true},
    {ToolbarCommand::RotateClockwise, kGlyphRotateClockwise, kTooltipRotateClockwise, true},
    {ToolbarCommand::RotateCounterClockwise, kGlyphRotateCounterClockwise, kTooltipRotateCounterClockwise, false},
    {ToolbarCommand::Resolution, kGlyphResolution, kTooltipResolution, true},
    {ToolbarCommand::Screenshot, kGlyphScreenshot, kTooltipScreenshot, true},
};

// 由上到下逐顆走過按鈕，給出每一顆的上緣；Layout 與 PreferredHeight 共用同一套排法
template <typename Visit>
int WalkButtons(UINT dpi, int originTop, Visit visit) {
    const int buttonSize = ScaleDips(kToolbarButtonSizeDips, dpi);
    const int buttonGap = ScaleDips(kToolbarButtonGapDips, dpi);
    const int groupGap = ScaleDips(kToolbarGroupGapDips, dpi);
    int top = originTop;
    for (std::size_t index = 0; index < std::size(kButtonSpecs); ++index) {
        if (kButtonSpecs[index].startsGroup) {
            top += groupGap;
        }
        visit(index, top);
        top += buttonSize + buttonGap;
    }
    return top - buttonGap;
}

std::size_t IndexOf(ToolbarCommand command) {
    for (std::size_t index = 0; index < std::size(kButtonSpecs); ++index) {
        if (kButtonSpecs[index].command == command) {
            return index;
        }
    }
    return 0;
}

ToolbarCommand CommandAt(std::size_t index) {
    return kButtonSpecs[index].command;
}

const wchar_t* TooltipOf(std::size_t index) {
    return kButtonSpecs[index].tooltip;
}

const wchar_t* GlyphOf(std::size_t index) {
    return kButtonSpecs[index].glyph;
}

bool Contains(const RECT& bounds, POINT position) {
    return PtInRect(&bounds, position) != FALSE;
}

}  // namespace

Toolbar::~Toolbar() {
    if (m_glyphFont != nullptr) {
        DeleteObject(m_glyphFont);
    }
}

void Toolbar::Create(HWND owner) {
    m_owner = owner;

    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);

    m_tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP, 0, 0, 0, 0,
                                owner, nullptr, nullptr, nullptr);
    if (m_tooltip == nullptr) {
        // 沒有提示文字不影響操作，只留下記錄
        TraceFailure(L"CreateWindowEx(tooltips)", LastErrorAsHResult());
        return;
    }
    RegisterTooltips();
}

void Toolbar::RegisterTooltips() {
    for (std::size_t index = 0; index < kButtonCount; ++index) {
        TOOLINFOW tool{};
        tool.cbSize = sizeof(tool);
        tool.uFlags = TTF_SUBCLASS;
        tool.hwnd = m_owner;
        tool.uId = index;
        tool.lpszText = const_cast<LPWSTR>(TooltipOf(index));
        SendMessageW(m_tooltip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
    }
}

int Toolbar::PreferredHeight(UINT dpi) {
    return WalkButtons(dpi, 0, [](std::size_t, int) {});
}

void Toolbar::Layout(const RECT& stripBounds, UINT dpi) {
    if (dpi != m_dpi || m_glyphFont == nullptr) {
        RecreateGlyphFont(dpi);
    }
    m_dpi = dpi;

    const int buttonSize = ScaleDips(kToolbarButtonSizeDips, dpi);
    const int left = stripBounds.left + (stripBounds.right - stripBounds.left - buttonSize) / 2;
    WalkButtons(dpi, stripBounds.top, [&](std::size_t index, int top) {
        m_buttonBounds[index] = RECT{left, top, left + buttonSize, top + buttonSize};
        if (m_tooltip != nullptr) {
            TOOLINFOW tool{};
            tool.cbSize = sizeof(tool);
            tool.hwnd = m_owner;
            tool.uId = index;
            tool.rect = m_buttonBounds[index];
            SendMessageW(m_tooltip, TTM_NEWTOOLRECTW, 0, reinterpret_cast<LPARAM>(&tool));
        }
    });
}

void Toolbar::RecreateGlyphFont(UINT dpi) {
    if (m_glyphFont != nullptr) {
        DeleteObject(m_glyphFont);
    }
    m_glyphFont = CreateFontW(-ScaleDips(kGlyphFontHeightDips, dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, kGlyphFontFace);
    if (m_glyphFont == nullptr) {
        TraceFailure(L"CreateFont(glyph)", LastErrorAsHResult());
    }
}

void Toolbar::Paint(HDC deviceContext) const {
    for (std::size_t index = 0; index < kButtonCount; ++index) {
        PaintButton(deviceContext, index);
    }
}

void Toolbar::PaintButton(HDC deviceContext, std::size_t index) const {
    const RECT& bounds = m_buttonBounds[index];
    const bool pressed = (m_pressed == index && m_hovered == index) || m_toggled[index];
    const bool highlighted = pressed || m_hovered == index;

    if (highlighted) {
        const HBRUSH background = CreateSolidBrush(pressed ? kButtonPressedColor : kButtonHoverColor);
        const HGDIOBJ previousBrush = SelectObject(deviceContext, background);
        const HGDIOBJ previousPen = SelectObject(deviceContext, GetStockObject(NULL_PEN));
        const int corner = ScaleDips(kToolbarButtonCornerDips, m_dpi);
        RoundRect(deviceContext, bounds.left, bounds.top, bounds.right + 1, bounds.bottom + 1, corner, corner);
        SelectObject(deviceContext, previousPen);
        SelectObject(deviceContext, previousBrush);
        DeleteObject(background);
    }

    const HGDIOBJ previousFont = SelectObject(deviceContext, m_glyphFont);
    SetBkMode(deviceContext, TRANSPARENT);
    SetTextColor(deviceContext, kGlyphColor);
    RECT textBounds = bounds;
    DrawTextW(deviceContext, GlyphOf(index), -1, &textBounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(deviceContext, previousFont);
}

std::optional<std::size_t> Toolbar::HitTest(POINT position) const {
    for (std::size_t index = 0; index < kButtonCount; ++index) {
        if (Contains(m_buttonBounds[index], position)) {
            return index;
        }
    }
    return std::nullopt;
}

void Toolbar::Invalidate(std::size_t index) const {
    InvalidateRect(m_owner, &m_buttonBounds[index], TRUE);
}

void Toolbar::OnMouseMove(POINT position) {
    if (!m_trackingLeave) {
        TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, m_owner, 0};
        m_trackingLeave = TrackMouseEvent(&tracking) != FALSE;
    }

    const std::optional<std::size_t> hovered = HitTest(position);
    if (hovered == m_hovered) {
        return;
    }
    const std::optional<std::size_t> previous = m_hovered;
    m_hovered = hovered;
    if (previous) {
        Invalidate(*previous);
    }
    if (hovered) {
        Invalidate(*hovered);
    }
}

void Toolbar::OnMouseLeave() {
    m_trackingLeave = false;
    if (m_hovered) {
        const std::size_t previous = *m_hovered;
        m_hovered.reset();
        Invalidate(previous);
    }
}

bool Toolbar::OnButtonDown(POINT position) {
    m_pressed = HitTest(position);
    if (!m_pressed) {
        return false;
    }
    Invalidate(*m_pressed);
    return true;
}

std::optional<ToolbarCommand> Toolbar::OnButtonUp(POINT position) {
    if (!m_pressed) {
        return std::nullopt;
    }
    const std::size_t pressed = *m_pressed;
    m_pressed.reset();
    Invalidate(pressed);

    if (HitTest(position) != pressed) {
        return std::nullopt;
    }
    return CommandAt(pressed);
}

RECT Toolbar::BoundsOf(ToolbarCommand command) const {
    return m_buttonBounds[IndexOf(command)];
}

void Toolbar::SetToggled(ToolbarCommand command, bool toggled) {
    const std::size_t index = IndexOf(command);
    m_toggled[index] = toggled;
    Invalidate(index);
}

}  // namespace simulator
