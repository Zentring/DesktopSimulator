#include "TwoFingerGesture.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "AppConstants.h"

namespace simulator {
namespace {

POINT Offset(POINT origin, double distance, double degrees, SIZE session) {
    const double radians = degrees * std::numbers::pi / 180.0;
    const long x = origin.x + std::lround(distance * std::cos(radians));
    const long y = origin.y + std::lround(distance * std::sin(radians));
    return POINT{std::clamp(x, 0L, session.cx - 1), std::clamp(y, 0L, session.cy - 1)};
}

}  // namespace

void TwoFingerGesture::Reset(GestureKind kind) {
    m_kind = kind;
    m_distance = kGestureInitialDistancePixels;
    m_angleDegrees = 0;
}

void TwoFingerGesture::Turn(double notches) {
    if (m_kind == GestureKind::PinchZoom) {
        m_distance = std::clamp(m_distance - notches * kPinchPixelsPerNotch, kPinchMinDistancePixels,
                                kPinchMaxDistancePixels);
        return;
    }
    // 螢幕的 y 軸向下，角度遞減在畫面上是逆時針
    m_angleDegrees = std::fmod(m_angleDegrees + notches * kRotateDegreesPerNotch, 360.0);
}

FingerPair TwoFingerGesture::Fingers(SIZE session) const {
    if (m_kind == GestureKind::Rotate) {
        return {Offset(m_anchor, 0, 0, session), Offset(m_anchor, m_distance, m_angleDegrees, session)};
    }
    return {Offset(m_anchor, -m_distance / 2, m_angleDegrees, session),
            Offset(m_anchor, m_distance / 2, m_angleDegrees, session)};
}

}  // namespace simulator
