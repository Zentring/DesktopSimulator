#pragma once

#include <windows.h>

#include <string_view>

namespace agent {

// 在這個工作階段輸入文字。用 Unicode 事件逐字送出，所以不受鍵盤配置影響，也能輸入中文
HRESULT TypeText(std::wstring_view text);

enum class KeyAction {
    Press,  // 按下後放開
    Down,   // 只按下，之後要用 Up 放開
    Up,     // 放開先前按下的鍵
};

struct KeyOptions {
    KeyAction action = KeyAction::Press;
    // 只對 Press 有意義：按下後等多久再放開，0 表示立刻放開
    DWORD holdMilliseconds = 0;
};

// 按鍵序列的語法：
//   同一步內「同時」按下的鍵用 U+00B7 (·) 隔開：CTRL·SHIFT·ESC、W·D
//   步與步「依序」執行，用空白或 U+2192 (→) 隔開：CTRL·A CTRL·C、WIN → ENTER
//   單一字元就是那個字元的鍵（+、, 也行，因為分隔符不在鍵盤上）；不可列印的鍵用名稱：
//   ENTER ESC TAB SPACE BACKSPACE DELETE HOME END PGUP PGDN UP DOWN LEFT RIGHT F1-F12 CTRL ALT SHIFT WIN
// 語法錯誤、不認得的鍵、或 Down/Up 配上多於一步時回傳 E_INVALIDARG
HRESULT PressKeys(std::wstring_view sequence, const KeyOptions& options);

}  // namespace agent
