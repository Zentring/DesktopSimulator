#include "InputInjector.h"

#include <array>

#include "AgentConstants.h"
#include "DesktopCapture.h"
#include "ErrorText.h"

namespace agent {
namespace {

int ToAbsoluteCoordinate(int pixel, int extent) {
    return MulDiv(pixel, kAbsoluteCoordinateRange, extent - 1);
}

INPUT MouseEvent(DWORD flags, int absoluteX = 0, int absoluteY = 0) {
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dx = absoluteX;
    input.mi.dy = absoluteY;
    input.mi.dwFlags = flags;
    return input;
}

}  // namespace

HRESULT ClickAt(int x, int y) {
    const SIZE screen = PrimaryScreenSize();
    if (x < 0 || y < 0 || x >= screen.cx || y >= screen.cy) {
        return E_INVALIDARG;
    }

    const int absoluteX = ToAbsoluteCoordinate(x, screen.cx);
    const int absoluteY = ToAbsoluteCoordinate(y, screen.cy);
    std::array<INPUT, 3> sequence = {
        MouseEvent(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, absoluteX, absoluteY),
        MouseEvent(MOUSEEVENTF_LEFTDOWN),
        MouseEvent(MOUSEEVENTF_LEFTUP),
    };
    const UINT sent = SendInput(static_cast<UINT>(sequence.size()), sequence.data(), sizeof(INPUT));
    if (sent != sequence.size()) {
        return simulator::Traced(simulator::LastErrorAsHResult(), L"SendInput(click)");
    }
    return S_OK;
}

}  // namespace agent
