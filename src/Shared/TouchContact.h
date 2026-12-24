#pragma once

#include <windows.h>

#include "AppConstants.h"

namespace simulator {

// 一個注入用的接觸點。模擬器的單指與代理程式的雙指共用，兩邊的接觸面積與壓力才會一致
inline POINTER_TOUCH_INFO MakeTouchContact(UINT32 pointerId, UINT32 pointerFlags, POINT position) {
    POINTER_TOUCH_INFO contact{};
    contact.pointerInfo.pointerType = PT_TOUCH;
    contact.pointerInfo.pointerId = pointerId;
    contact.pointerInfo.pointerFlags = pointerFlags;
    contact.pointerInfo.ptPixelLocation = position;
    contact.touchMask = TOUCH_MASK_CONTACTAREA | TOUCH_MASK_ORIENTATION | TOUCH_MASK_PRESSURE;
    contact.rcContact = RECT{position.x - kTouchContactHalfSizePixels, position.y - kTouchContactHalfSizePixels,
                             position.x + kTouchContactHalfSizePixels, position.y + kTouchContactHalfSizePixels};
    contact.orientation = kTouchOrientationDegrees;
    contact.pressure = kTouchPressure;
    return contact;
}

inline constexpr UINT32 kContactDownFlags = POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;
inline constexpr UINT32 kContactUpdateFlags = POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;

}  // namespace simulator
