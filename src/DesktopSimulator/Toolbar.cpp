#include "Toolbar.h"

#include <iterator>

#include "AppConstants.h"
#include "Dpi.h"
#include "ErrorText.h"
#include "Theme.h"
#include "Localization.h"

namespace simulator {
namespace {

constexpr UINT_PTR kTooltipTimerId = 1;

struct ButtonSpec {
    ToolbarCommand command;
    Icon icon;
    TextId tooltip;
    bool startsGroup;  // 與上一顆之間留較大的間距
};

// 順序即由上到下的排列
constexpr ButtonSpec kButtonSpecs[] = {
    {ToolbarCommand::Close, Icon::Close, TextId::TooltipClose, false},
    {ToolbarCommand::Minimize, Icon::Minimize, TextId::TooltipMinimize, false},
    {ToolbarCommand::Topmost, Icon::Topmost, TextId::TooltipTopmost, true},
    {ToolbarCommand::Touch, Icon::Touch, TextId::TooltipTouch, true},
    {ToolbarCommand::PinchZoom, Icon::PinchZoom, TextId::TooltipPinchZoom, false},
    {ToolbarCommand::RotateGesture, Icon::RotateGesture, TextId::TooltipRotateGesture, false},
    {ToolbarCommand::RotateClockwise, Icon::RotateClockwise, TextId::TooltipRotateClockwise, true},
    {ToolbarCommand::RotateCounterClockwise, Icon::RotateCounterClockwise, TextId::TooltipRotateCounterClockwise, false},
    {ToolbarCommand::Resolution, Icon::Resolution, TextId::TooltipResolution, true},
    {ToolbarCommand::Zoom, Icon::Zoom, TextId::TooltipZoom, false},
    {ToolbarCommand::Screenshot, Icon::Screenshot, TextId::TooltipScreenshot, true},
    {ToolbarCommand::AiAgent, Icon::AiAgent, TextId::TooltipAiAgent, true},
    {ToolbarCommand::PauseAi, Icon::PauseAi, TextId::TooltipPauseAi, false},
    {ToolbarCommand::Settings, Icon::Settings, TextId::TooltipSettings, false},
};
static_assert(std::size(kButtonSpecs) == 14, "Toolbar::kButtonCount must match the button table");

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

Icon IconOf(std::size_t index) {
    return kButtonSpecs[index].icon;
}

bool Contains(const RECT& bounds, POINT position) {
    return PtInRect(&bounds, position) != FALSE;
}

}  // namespace

void Toolbar::Create(HWND owner) {
    m_owner = owner;

    const auto instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(owner, GWLP_HINSTANCE));
    const HRESULT result = m_tooltip.Create(instance, owner);
    if (FAILED(result)) {
        // 沒有提示文字不影響操作，失敗原因已由 Create 記錄
        TraceFailure(L"TooltipWindow::Create", result);
    }
}

void Toolbar::RestartTooltipTimer() {
    CancelTooltip();
    if (m_hovered && !m_pressed) {
        SetTimer(m_owner, kTooltipTimerId, kTooltipDelayMilliseconds, nullptr);
    }
}

void Toolbar::CancelTooltip() {
    KillTimer(m_owner, kTooltipTimerId);
    m_tooltip.Hide();
}

void Toolbar::OnTimer(UINT_PTR timerId) {
    if (timerId != kTooltipTimerId) {
        return;
    }
    KillTimer(m_owner, kTooltipTimerId);
    if (!m_hovered) {
        return;
    }

    RECT bounds = m_buttonBounds[*m_hovered];
    POINT topLeft{bounds.left, bounds.top};
    POINT bottomRight{bounds.right, bounds.bottom};
    ClientToScreen(m_owner, &topLeft);
    ClientToScreen(m_owner, &bottomRight);
    m_tooltip.ShowBeside(Text(kButtonSpecs[*m_hovered].tooltip),
                         RECT{topLeft.x, topLeft.y, bottomRight.x, bottomRight.y}, m_dpi);
}

int Toolbar::PreferredHeight(UINT dpi) {
    return WalkButtons(dpi, 0, [](std::size_t, int) {});
}

void Toolbar::Layout(const RECT& stripBounds, UINT dpi) {
    m_dpi = dpi;

    const int buttonSize = ScaleDips(kToolbarButtonSizeDips, dpi);
    const int left = stripBounds.left + (stripBounds.right - stripBounds.left - buttonSize) / 2;
    WalkButtons(dpi, stripBounds.top, [&](std::size_t index, int top) {
        m_buttonBounds[index] = RECT{left, top, left + buttonSize, top + buttonSize};
    });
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

    const int iconSize = ScaleDips(kToolbarIconDips, m_dpi);
    const int iconLeft = bounds.left + (bounds.right - bounds.left - iconSize) / 2;
    const int iconTop = bounds.top + (bounds.bottom - bounds.top - iconSize) / 2;
    DrawIcon(deviceContext, IconOf(index), RECT{iconLeft, iconTop, iconLeft + iconSize, iconTop + iconSize}, kGlyphColor);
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
    RestartTooltipTimer();
    if (previous) {
        Invalidate(*previous);
    }
    if (hovered) {
        Invalidate(*hovered);
    }
}

void Toolbar::OnMouseLeave() {
    m_trackingLeave = false;
    CancelTooltip();
    if (m_hovered) {
        const std::size_t previous = *m_hovered;
        m_hovered.reset();
        Invalidate(previous);
    }
}

bool Toolbar::OnButtonDown(POINT position) {
    CancelTooltip();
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
