#pragma once

#include <windows.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "WindowThunk.h"

namespace simulator {

struct ListItem {
    std::wstring text;
    bool checked = false;
};

// 自行繪製的單選清單，取代系統選單以配合整體的深色外觀。
// 顯示時取得焦點並擷取滑鼠：點清單外、按 Esc 或失去啟用狀態都會收起
class ListPopup {
public:
    using ChosenHandler = std::function<void(std::size_t)>;

    ListPopup() = default;
    ~ListPopup();

    ListPopup(const ListPopup&) = delete;
    ListPopup& operator=(const ListPopup&) = delete;

    HRESULT Create(HINSTANCE instance, HWND owner);

    // 顯示在 anchor（螢幕座標）旁。選定項目後先收起清單，再呼叫 onChosen
    void Show(std::vector<ListItem> items, const RECT& anchor, UINT dpi, ChosenHandler onChosen);
    void Close();

private:
    friend LRESULT CALLBACK ForwardWindowMessage<ListPopup>(HWND, UINT, WPARAM, LPARAM);

    static bool RegisterWindowClass(HINSTANCE instance);

    LRESULT HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    void OnPaint();
    void OnMouseMove(POINT position);
    void OnLeftButtonUp(POINT position);
    void OnKeyDown(WPARAM virtualKey);

    void RecreateFonts(UINT dpi);
    SIZE MeasureContent() const;
    RECT ItemBounds(std::size_t index) const;
    std::optional<std::size_t> ItemAt(POINT position) const;
    void MoveHighlight(int step);
    void Choose(std::size_t index);

    HWND m_window = nullptr;
    HFONT m_textFont = nullptr;
    HFONT m_checkFont = nullptr;
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;
    std::vector<ListItem> m_items;
    std::optional<std::size_t> m_highlighted;
    ChosenHandler m_onChosen;
};

}  // namespace simulator
