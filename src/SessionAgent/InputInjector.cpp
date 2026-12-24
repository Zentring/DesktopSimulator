#include "InputInjector.h"

#include <cstdlib>
#include <vector>

#include "AgentConstants.h"
#include "DesktopCapture.h"
#include "ErrorText.h"

namespace agent {
namespace {

int ToAbsoluteCoordinate(int pixel, int extent) {
    return MulDiv(pixel, kAbsoluteCoordinateRange, extent - 1);
}

INPUT MouseEvent(DWORD flags, DWORD data = 0) {
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.mouseData = data;
    input.mi.dwFlags = flags;
    return input;
}

INPUT MoveEvent(ScreenPoint point) {
    const SIZE screen = PrimaryScreenSize();
    INPUT input = MouseEvent(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE);
    input.mi.dx = ToAbsoluteCoordinate(point.x, screen.cx);
    input.mi.dy = ToAbsoluteCoordinate(point.y, screen.cy);
    return input;
}

DWORD ButtonFlag(MouseButton button, bool pressed) {
    switch (button) {
        case MouseButton::Right:
            return pressed ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
        case MouseButton::Middle:
            return pressed ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP;
        case MouseButton::Left:
            break;
    }
    return pressed ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
}

HRESULT Send(const std::vector<INPUT>& events, const wchar_t* operation) {
    const UINT sent = SendInput(static_cast<UINT>(events.size()), const_cast<INPUT*>(events.data()), sizeof(INPUT));
    if (sent != events.size()) {
        return simulator::Traced(simulator::LastErrorAsHResult(), operation);
    }
    return S_OK;
}

// 滾輪一格是 WHEEL_DELTA；兩個軸各自一個事件，量為 0 的軸不送
void AppendWheelEvents(std::vector<INPUT>& events, int horizontalNotches, int verticalNotches) {
    if (verticalNotches != 0) {
        events.push_back(MouseEvent(MOUSEEVENTF_WHEEL, static_cast<DWORD>(verticalNotches * WHEEL_DELTA)));
    }
    if (horizontalNotches != 0) {
        events.push_back(MouseEvent(MOUSEEVENTF_HWHEEL, static_cast<DWORD>(horizontalNotches * WHEEL_DELTA)));
    }
}

ScreenPoint Interpolate(ScreenPoint from, ScreenPoint to, int step) {
    return {from.x + (to.x - from.x) * step / kDragSteps, from.y + (to.y - from.y) * step / kDragSteps};
}

}  // namespace

bool IsOnScreen(ScreenPoint point) {
    const SIZE screen = PrimaryScreenSize();
    return point.x >= 0 && point.y >= 0 && point.x < screen.cx && point.y < screen.cy;
}

HRESULT ClickAt(ScreenPoint point, MouseButton button, int count) {
    if (!IsOnScreen(point) || count < 1 || count > kMaxClickCount) {
        return E_INVALIDARG;
    }
    std::vector<INPUT> events = {MoveEvent(point)};
    for (int click = 0; click < count; ++click) {
        events.push_back(MouseEvent(ButtonFlag(button, true)));
        events.push_back(MouseEvent(ButtonFlag(button, false)));
    }
    return Send(events, L"SendInput(click)");
}

HRESULT MoveTo(ScreenPoint point) {
    if (!IsOnScreen(point)) {
        return E_INVALIDARG;
    }
    return Send({MoveEvent(point)}, L"SendInput(move)");
}

HRESULT SetButtonState(std::optional<ScreenPoint> point, MouseButton button, bool pressed) {
    if (point && !IsOnScreen(*point)) {
        return E_INVALIDARG;
    }
    std::vector<INPUT> events;
    if (point) {
        events.push_back(MoveEvent(*point));
    }
    events.push_back(MouseEvent(ButtonFlag(button, pressed)));
    return Send(events, L"SendInput(button)");
}

HRESULT Drag(ScreenPoint from, ScreenPoint to, MouseButton button) {
    if (!IsOnScreen(from) || !IsOnScreen(to)) {
        return E_INVALIDARG;
    }
    HRESULT result = Send({MoveEvent(from), MouseEvent(ButtonFlag(button, true))}, L"SendInput(drag start)");
    for (int step = 1; SUCCEEDED(result) && step <= kDragSteps; ++step) {
        Sleep(kDragStepDelayMilliseconds);
        result = Send({MoveEvent(Interpolate(from, to, step))}, L"SendInput(drag move)");
    }
    // 即使中途失敗也要放開按鍵，否則這個工作階段的滑鼠會卡在按下
    const HRESULT release = Send({MouseEvent(ButtonFlag(button, false))}, L"SendInput(drag end)");
    return FAILED(result) ? result : release;
}

HRESULT Scroll(std::optional<ScreenPoint> point, int horizontalNotches, int verticalNotches) {
    const bool outOfRange = std::abs(horizontalNotches) > kMaxScrollNotches || std::abs(verticalNotches) > kMaxScrollNotches;
    if ((point && !IsOnScreen(*point)) || outOfRange || (horizontalNotches == 0 && verticalNotches == 0)) {
        return E_INVALIDARG;
    }
    std::vector<INPUT> events;
    if (point) {
        events.push_back(MoveEvent(*point));
    }
    AppendWheelEvents(events, horizontalNotches, verticalNotches);
    return Send(events, L"SendInput(scroll)");
}

}  // namespace agent
