#pragma once

#include <windows.h>

#include <array>
#include <optional>

#include "TooltipWindow.h"

namespace simulator {

// 圖示所屬的字型
enum class GlyphFont {
    Icons,
    Symbols,
    Count,
};

enum class ToolbarCommand {
    Close,
    Minimize,
    Topmost,
    Touch,
    RotateClockwise,
    RotateCounterClockwise,
    Resolution,
    Zoom,
    Screenshot,
    AiAgent,
    PauseAi,
    Settings,
};

// 直式按鈕列：自行繪製、命中測試與提示文字。座標都在 owner 視窗的用戶區內
class Toolbar {
public:
    Toolbar() = default;
    ~Toolbar();

    Toolbar(const Toolbar&) = delete;
    Toolbar& operator=(const Toolbar&) = delete;

    void Create(HWND owner);

    // 全部按鈕與分組間距排起來的高度
    static int PreferredHeight(UINT dpi);

    void Layout(const RECT& stripBounds, UINT dpi);
    void Paint(HDC deviceContext) const;

    // 滑鼠與按鈕互動；OnButtonUp 在放開位置仍落在按下的按鈕上時回傳該指令
    void OnMouseMove(POINT position);
    void OnMouseLeave();
    bool OnButtonDown(POINT position);
    std::optional<ToolbarCommand> OnButtonUp(POINT position);

    // 懸停計時器到點時由 owner 視窗轉入，顯示目前懸停按鈕的提示
    void OnTimer(UINT_PTR timerId);

    RECT BoundsOf(ToolbarCommand command) const;

    // 開關型按鈕的啟用狀態，以按下的外觀呈現
    void SetToggled(ToolbarCommand command, bool toggled);

private:
    static constexpr std::size_t kButtonCount = 12;

    std::optional<std::size_t> HitTest(POINT position) const;
    void PaintButton(HDC deviceContext, std::size_t index) const;
    void RecreateGlyphFonts(UINT dpi);
    void RestartTooltipTimer();
    void CancelTooltip();
    void Invalidate(std::size_t index) const;

    HWND m_owner = nullptr;
    TooltipWindow m_tooltip;
    std::array<HFONT, static_cast<std::size_t>(GlyphFont::Count)> m_fonts{};
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;
    std::array<RECT, kButtonCount> m_buttonBounds{};
    std::array<bool, kButtonCount> m_toggled{};
    std::optional<std::size_t> m_hovered;
    std::optional<std::size_t> m_pressed;
    bool m_trackingLeave = false;
};

}  // namespace simulator
