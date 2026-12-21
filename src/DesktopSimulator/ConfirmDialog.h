#pragma once

#include <windows.h>

#include <optional>
#include <string>

#include "WindowThunk.h"

namespace simulator {

struct ConfirmDialogContent {
    std::wstring heading;
    std::wstring body;
    std::wstring confirmLabel;
    std::wstring cancelLabel;
};

// 自行繪製的深色確認對話框，取代系統的 TaskDialog 以配合整體外觀。
// 模式對話框：顯示期間擁有者無法操作。Enter 或 Space 按下目前的按鈕，Esc 取消，Tab 切換按鈕，
// Ctrl+C 把標題與內文複製到剪貼簿。回傳 true 表示按了確認
bool ShowConfirmDialog(HWND owner, const ConfirmDialogContent& content);

class ConfirmDialog {
public:
    ConfirmDialog() = default;
    ~ConfirmDialog();

    ConfirmDialog(const ConfirmDialog&) = delete;
    ConfirmDialog& operator=(const ConfirmDialog&) = delete;

    HRESULT Run(HWND owner, const ConfirmDialogContent& content, bool& confirmed);

private:
    friend LRESULT CALLBACK ForwardWindowMessage<ConfirmDialog>(HWND, UINT, WPARAM, LPARAM);

    enum class Button {
        Confirm,
        Cancel,
    };

    static bool RegisterWindowClass(HINSTANCE instance);

    LRESULT HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    void OnPaint();
    void OnKeyDown(WPARAM virtualKey);
    void OnMouseMove(POINT position);
    void OnLeftButtonDown(POINT position);
    void OnLeftButtonUp(POINT position);
    LRESULT OnHitTest(POINT screenPosition);

    void RecreateFonts();
    void LayoutContent();
    int MeasureTextHeight(HFONT font, const std::wstring& text, int width) const;
    int MeasureTextWidth(HFONT font, const std::wstring& text) const;
    const RECT& BoundsOf(Button button) const;
    const std::wstring& LabelOf(Button button) const;
    std::optional<Button> ButtonAt(POINT position) const;
    void PaintButton(HDC deviceContext, Button button);
    void FocusNext();
    void CopyContentToClipboard();
    void Finish(bool confirmed);
    void PumpMessagesUntilFinished();

    HWND m_window = nullptr;
    HFONT m_headingFont = nullptr;
    HFONT m_bodyFont = nullptr;
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;
    ConfirmDialogContent m_content;

    RECT m_headingBounds{};
    RECT m_bodyBounds{};
    RECT m_confirmBounds{};
    RECT m_cancelBounds{};

    Button m_focused = Button::Confirm;
    std::optional<Button> m_hovered;
    std::optional<Button> m_pressed;
    bool m_finished = false;
    bool m_confirmed = false;
};

}  // namespace simulator
