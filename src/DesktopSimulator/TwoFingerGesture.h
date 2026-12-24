#pragma once

#include <windows.h>

namespace simulator {

enum class GestureKind { PinchZoom, Rotate };

struct FingerPair {
    POINT first{};
    POINT second{};
};

// 由游標位置與滾輪決定兩指在哪裡，座標是工作階段像素。
// 捏合以游標為中點對稱張開；旋轉以游標為軸，第二指繞著它轉
class TwoFingerGesture {
public:
    void Reset(GestureKind kind);
    void MoveTo(POINT anchor) { m_anchor = anchor; }
    // notches 是滾輪格數，正值為向前滾。捏合：向後拉開兩指；旋轉：向後為逆時針
    void Turn(double notches);
    FingerPair Fingers(SIZE session) const;

private:
    GestureKind m_kind = GestureKind::PinchZoom;
    POINT m_anchor{};
    double m_distance = 0;
    double m_angleDegrees = 0;
};

}  // namespace simulator
