#pragma once

#include <windows.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "WindowThunk.h"

namespace simulator {

struct SettingsAction {
    std::wstring label;
    // 主要按鈕以亮色呈現
    bool primary = false;
    std::function<void()> run;
};

// 一張卡片：標籤與目前值在左，動作按鈕在右，說明文字在下
struct SettingsRow {
    std::wstring label;
    std::wstring value;        // 可為空
    std::wstring description;  // 可為空
    std::vector<SettingsAction> actions;
};

struct SettingsSection {
    std::wstring heading;
    std::wstring intro;  // 可為空
    std::vector<SettingsRow> rows;
};

// 視窗每次要重排時呼叫它取得最新內容，所以內容永遠反映實際狀態，視窗本身不存設定值
using SettingsContentProvider = std::function<std::vector<SettingsSection>()>;

// 獨立的設定視窗：自行繪製的深色外觀，不阻擋主視窗，可以一直開著。
// 開啟、動作執行完、視窗重新被啟用時都會重新取得內容
class SettingsWindow {
public:
    SettingsWindow() = default;
    ~SettingsWindow();

    SettingsWindow(const SettingsWindow&) = delete;
    SettingsWindow& operator=(const SettingsWindow&) = delete;

    // 還沒開就建立，已經開著就帶到前景。owner 是主視窗，所以跟著它最小化，也不佔工作列
    HRESULT Show(HWND owner, std::wstring title, SettingsContentProvider provider);

    // 每次重新取得內容之後呼叫（開啟、動作做完、視窗重新被啟用），讓外部（例如工具列的亮燈）跟著實際狀態更新
    void SetReloadedHandler(std::function<void()> handler) { m_reloadedHandler = std::move(handler); }

    void Close();

    // 視窗開著時重新取得內容；沒開就什麼都不做。外部狀態（例如代理程式上線）改變時呼叫
    void RefreshIfOpen();

private:
    friend LRESULT CALLBACK ForwardWindowMessage<SettingsWindow>(HWND, UINT, WPARAM, LPARAM);

    // 內容座標：原點在可捲動區域的左上角，繪製時才加上捲動位移
    struct RowLayout {
        RECT card{};
        RECT label{};
        RECT value{};
        RECT description{};
        std::vector<RECT> actions;
    };
    struct SectionLayout {
        RECT heading{};
        RECT intro{};
        std::vector<RowLayout> rows;
    };
    struct ActionRef {
        std::size_t section;
        std::size_t row;
        std::size_t action;
    };
    struct Target {
        bool close = false;
        std::optional<std::size_t> action;  // 以 m_actionRefs 的索引表示
        bool operator==(const Target&) const = default;
    };

    static bool RegisterWindowClass(HINSTANCE instance);

    LRESULT HandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    void OnPaint();
    void OnKeyDown(WPARAM virtualKey);
    void OnMouseMove(POINT position);
    void OnLeftButtonDown(POINT position);
    void OnLeftButtonUp(POINT position);
    void OnMouseWheel(int wheelDelta);
    void OnDpiChanged(UINT dpi, const RECT& suggested);
    LRESULT OnHitTest(POINT screenPosition);

    void RecreateFonts();
    void Reload();
    void ApplyLayout();
    SIZE LayoutContent(int width);
    int MeasureTextHeight(HFONT font, const std::wstring& text, int width) const;
    int MeasureTextWidth(HFONT font, const std::wstring& text) const;
    int ViewportHeight() const;
    int MaxScrollOffset() const;
    void ScrollTo(int offset);
    void EnsureActionVisible(std::size_t actionIndex);
    Target TargetAt(POINT clientPosition) const;
    RECT CloseBounds() const;
    void Activate(const Target& target);
    void RunAction(std::size_t actionIndex);
    void FocusNext(bool backwards);
    void PaintAction(HDC deviceContext, std::size_t actionIndex) const;
    void PaintCloseButton(HDC deviceContext) const;
    void PaintScrollbar(HDC deviceContext) const;

    HWND m_window = nullptr;
    HWND m_owner = nullptr;
    HFONT m_headingFont = nullptr;
    HFONT m_bodyFont = nullptr;
    HFONT m_iconFont = nullptr;
    UINT m_dpi = USER_DEFAULT_SCREEN_DPI;
    std::wstring m_title;
    SettingsContentProvider m_provider;
    std::function<void()> m_reloadedHandler;

    std::vector<SettingsSection> m_sections;
    std::vector<SectionLayout> m_layout;
    std::vector<ActionRef> m_actionRefs;
    std::vector<RECT> m_actionBounds;  // 與 m_actionRefs 同序，內容座標
    int m_contentHeight = 0;
    int m_scrollOffset = 0;

    std::size_t m_focusedAction = 0;
    Target m_hovered;
    Target m_pressed;
    bool m_isRunningAction = false;
    // 焦點框只在用鍵盤操作時才有意義；滑鼠點過的按鈕留著它反而像是選取了
    bool m_keyboardFocusVisible = false;
};

}  // namespace simulator
