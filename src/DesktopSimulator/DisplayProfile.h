#pragma once

#include <windows.h>

#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace simulator {

// 數值即 RDP 規格的 Orientation 欄位：順時針旋轉的角度
enum class Orientation : unsigned {
    Landscape = 0,
    Portrait = 90,
    LandscapeFlipped = 180,
    PortraitFlipped = 270,
};

struct DisplayPreset {
    double diagonalInches;
    int width;
    int height;
    const wchar_t* aspectRatio;
    unsigned scalePercent;
};

// 與 VS 2013 模擬器的解析度清單一致（含各項的縮放比例）
inline constexpr std::array<DisplayPreset, 9> kDisplayPresets = {{
    {7.0, 1920, 1200, L"16:10", 140},
    {7.5, 1440, 1080, L"4:3", 140},
    {10.6, 1024, 768, L"4:3", 100},
    {10.6, 1366, 768, L"16:9", 100},
    {10.6, 1920, 1080, L"16:9", 140},
    {10.6, 2560, 1440, L"16:9", 180},
    {12.0, 1280, 800, L"16:10", 100},
    {23.0, 1920, 1080, L"16:9", 100},
    {27.0, 2560, 1440, L"16:9", 100},
}};

// 原版的預設值：10.6 吋 1366 × 768
inline constexpr std::size_t kDefaultPresetIndex = 3;

// 送給 RDP 的 UpdateSessionDisplaySettings 的參數，寬高已是旋轉後的值
struct SessionDisplay {
    unsigned width = 0;
    unsigned height = 0;
    unsigned physicalWidthMillimeters = 0;
    unsigned physicalHeightMillimeters = 0;
    unsigned orientationDegrees = 0;
    unsigned desktopScalePercent = 0;
    unsigned deviceScalePercent = 0;
};

std::wstring DescribePreset(const DisplayPreset& preset);

class DisplayProfile {
public:
    // 目前用的是清單裡的第幾項；自訂解析度時為空值
    std::optional<std::size_t> PresetIndex() const { return m_presetIndex; }
    const DisplayPreset& Preset() const { return m_preset; }
    Orientation CurrentOrientation() const { return m_orientation; }

    void SelectPreset(std::size_t index);
    void SelectCustom(const DisplayPreset& preset);
    void RotateClockwise();
    void RotateCounterClockwise();

    // 旋轉後的桌面尺寸
    SIZE SessionSize() const;
    SessionDisplay ToSessionDisplay() const;

private:
    std::optional<std::size_t> m_presetIndex = kDefaultPresetIndex;
    DisplayPreset m_preset = kDisplayPresets[kDefaultPresetIndex];
    Orientation m_orientation = Orientation::Landscape;
};

}  // namespace simulator
