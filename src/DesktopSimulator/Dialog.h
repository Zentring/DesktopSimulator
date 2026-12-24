#pragma once

#include <windows.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "WindowThunk.h"

namespace simulator {

struct DialogRow {
    std::wstring label;
    std::wstring value;
};

struct DialogButton {
    std::wstring label;
    // 主要按鈕以亮色呈現
    bool primary = false;
    // 有設定時，按下只執行動作、對話框維持開啟（例如複製）；沒設定則關閉對話框
    std::function<void()> action;
};

// 單行輸入欄位。關閉對話框時（不論按哪顆按鈕）把目前文字寫回 value
struct DialogField {
    std::wstring label;
    std::wstring* value = nullptr;
};

struct DialogContent {
    std::wstring heading;
    std::wstring body;                  // 可為空
    std::vector<DialogRow> rows;        // 可為空；標籤在左、值在右
    std::vector<DialogButton> buttons;  // 由左到右排在右下角，至少一顆
    std::vector<DialogField> fields;    // 可為空；有欄位時焦點從第一欄開始，在欄位按 Enter 等於按第一顆按鈕
};

// 自行繪製的深色模式對話框，取代系統的 TaskDialog 以配合整體外觀。
// 模式對話框：顯示期間擁有者無法操作。Enter 或 Space 按下目前的按鈕，Tab 與左右鍵切換按鈕，
// Esc 關閉，Ctrl+C 把全部文字複製到剪貼簿。回傳關閉對話框的按鈕索引；Esc、Alt+F4 或建立失敗時回傳空值
std::optional<std::size_t> ShowDialog(HWND owner, const DialogContent& content);

struct ConfirmDialogContent {
    std::wstring heading;
    std::wstring body;
    std::wstring confirmLabel;
    std::wstring cancelLabel;
};

// 確認與取消兩顆按鈕的簡單形式。回傳 true 表示按了確認；建立失敗視為未確認，
// 因為呼叫端的動作會改變系統設定，不能在使用者沒看到的情況下進行
bool ShowConfirmDialog(HWND owner, const ConfirmDialogContent& content);

class Dialog {
public:
    Dialog() = default;
    ~Dialog();

    Dialog(const Dialog&) = delete;
    Dialog& operator=(const Dialog&) = delete;

    HRESULT Run(HWND owner, const DialogContent& content, std::optional<std::size_t>& chosen);

private:
    friend LRESULT CALLBACK ForwardWindowMessage<Dialog>(HWND, UINT, WPARAM, LPARAM);

    struct RowBounds {
        RECT label{};
        RECT value{};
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
    SIZE LayoutContent();
    int MeasureTextHeight(HFONT font, const std::wstring& text, int width) const;
    int MeasureTextWidth(HFONT font, const std::wstring& text) const;
    std::optional<std::size_t> ButtonAt(POINT position) const;
    void PaintButton(HDC deviceContext, std::size_t index);
    void FocusNext();
    void CreateFields(HINSTANCE instance);
    std::optional<std::size_t> FocusedField() const;
    void FocusField(std::size_t index);
    bool HandleFieldKey(const MSG& message);
    void StoreFieldValues() const;
    void Activate(std::size_t index);
    void CopyContentToClipboard();
    void Finish(std::optional<std::size_t> chosen);
    void PumpMessagesUntilFinished();

    HWND m_window = nullptr;
    HFONT m_headingFont = nullptr;
    HFONT m_bodyFont = nullptr;
    HBRUSH m_fieldBrush = nullptr;
    std::vector<HWND> m_fields;
    std::vector<RECT> m_fieldLabelBounds;
    std::vector<RECT> m_fieldBounds;
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;
    DialogContent m_content;

    RECT m_headingBounds{};
    RECT m_bodyBounds{};
    std::vector<RowBounds> m_rowBounds;
    std::vector<RECT> m_buttonBounds;

    std::size_t m_focused = 0;
    std::optional<std::size_t> m_hovered;
    std::optional<std::size_t> m_pressed;
    bool m_finished = false;
    std::optional<std::size_t> m_chosen;
};

}  // namespace simulator
