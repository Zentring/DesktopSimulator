#include "TouchInjector.h"

#include <iterator>

#include "ErrorText.h"
#include "TouchContact.h"

namespace agent {
namespace {

constexpr UINT32 kFingerCount = 2;

UINT32 FlagsOf(TouchPhase phase) {
    switch (phase) {
        case TouchPhase::Down:
            return simulator::kContactDownFlags;
        case TouchPhase::Move:
            return simulator::kContactUpdateFlags;
        case TouchPhase::Up:
            break;
    }
    return POINTER_FLAG_UP;
}

HRESULT PrepareInjection() {
    static bool ready = false;
    if (!ready) {
        if (!InitializeTouchInjection(kFingerCount, TOUCH_FEEDBACK_NONE)) {
            return simulator::Traced(simulator::LastErrorAsHResult(), L"InitializeTouchInjection");
        }
        ready = true;
    }
    return S_OK;
}

}  // namespace

HRESULT InjectTwoFingers(TouchPhase phase, ScreenPoint first, ScreenPoint second) {
    if (!IsOnScreen(first) || !IsOnScreen(second)) {
        return E_INVALIDARG;
    }
    const HRESULT prepared = PrepareInjection();
    if (FAILED(prepared)) {
        return prepared;
    }
    const UINT32 flags = FlagsOf(phase);
    const POINTER_TOUCH_INFO contacts[kFingerCount] = {
        simulator::MakeTouchContact(0, flags, POINT{first.x, first.y}),
        simulator::MakeTouchContact(1, flags, POINT{second.x, second.y})};
    if (!InjectTouchInput(kFingerCount, contacts)) {
        return simulator::Traced(simulator::LastErrorAsHResult(), L"InjectTouchInput(two fingers)");
    }
    return S_OK;
}

}  // namespace agent
