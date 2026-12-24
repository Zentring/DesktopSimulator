#include "DisplayProfile.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "AppConstants.h"
#include "Localization.h"

namespace simulator {
namespace {

bool IsPortrait(Orientation orientation) {
    return orientation == Orientation::Portrait || orientation == Orientation::PortraitFlipped;
}

double PixelDiagonal(const DisplayPreset& preset) {
    return std::hypot(static_cast<double>(preset.width), static_cast<double>(preset.height));
}

unsigned ToUnsigned(double value) {
    return static_cast<unsigned>(std::lround(value));
}

Orientation RotateBy(Orientation orientation, int stepDegrees) {
    const int rotated = (static_cast<int>(orientation) + stepDegrees + kFullTurnDegrees) % kFullTurnDegrees;
    return static_cast<Orientation>(rotated);
}

}  // namespace

std::wstring DescribePreset(const DisplayPreset& preset) {
    return FormatText(TextId::DisplayPresetFormat, preset.diagonalInches, preset.width, preset.height, preset.aspectRatio,
                       preset.scalePercent);
}

void DisplayProfile::SelectPreset(std::size_t index) {
    if (index < kDisplayPresets.size()) {
        m_presetIndex = index;
        m_preset = kDisplayPresets[index];
    }
}

void DisplayProfile::SelectCustom(const DisplayPreset& preset) {
    m_presetIndex.reset();
    m_preset = preset;
}

void DisplayProfile::RotateClockwise() {
    m_orientation = RotateBy(m_orientation, kRotationStepDegrees);
}

void DisplayProfile::RotateCounterClockwise() {
    m_orientation = RotateBy(m_orientation, -kRotationStepDegrees);
}

SIZE DisplayProfile::SessionSize() const {
    const DisplayPreset& preset = m_preset;
    if (IsPortrait(m_orientation)) {
        return SIZE{preset.height, preset.width};
    }
    return SIZE{preset.width, preset.height};
}

SessionDisplay DisplayProfile::ToSessionDisplay() const {
    const DisplayPreset& preset = m_preset;
    const SIZE size = SessionSize();

    // 由對角線英吋與長寬比反推實體寬高，旋轉時跟著對調
    const double diagonalMillimeters = preset.diagonalInches * kMillimetersPerInch;
    const double landscapeWidthMm = diagonalMillimeters * preset.width / PixelDiagonal(preset);
    const double landscapeHeightMm = diagonalMillimeters * preset.height / PixelDiagonal(preset);
    const bool portrait = IsPortrait(m_orientation);

    SessionDisplay display;
    display.width = static_cast<unsigned>(size.cx & kEvenWidthMask);
    display.height = static_cast<unsigned>(size.cy);
    display.physicalWidthMillimeters = ToUnsigned(portrait ? landscapeHeightMm : landscapeWidthMm);
    display.physicalHeightMillimeters = ToUnsigned(portrait ? landscapeWidthMm : landscapeHeightMm);
    display.orientationDegrees = static_cast<unsigned>(m_orientation);
    display.desktopScalePercent = preset.scalePercent;
    display.deviceScalePercent = kRdpDeviceScalePercent;
    return display;
}

}  // namespace simulator
