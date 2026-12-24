#pragma once

#include <windows.h>

#include <optional>

namespace agent {

enum class MouseButton { Left, Right, Middle };

struct ScreenPoint {
    int x = 0;
    int y = 0;
};

// 以下都在這個工作階段的桌面上操作（座標是主螢幕像素）。
// SendInput 只作用於呼叫者所在的工作階段，所以不會動到使用者真實的滑鼠。
// 座標超出螢幕、或次數與捲動量超出上限時回傳 E_INVALIDARG

bool IsOnScreen(ScreenPoint point);

// 移到 point 後連按 count 下（2 就是雙擊）
HRESULT ClickAt(ScreenPoint point, MouseButton button, int count);

HRESULT MoveTo(ScreenPoint point);

// 只按下或只放開；給了 point 就先移過去，沒給就在目前位置，讓呼叫者可以分步組出自訂手勢
HRESULT SetButtonState(std::optional<ScreenPoint> point, MouseButton button, bool pressed);

// 按住 button 從 from 拖到 to 再放開。中途分段移動，否則多數程式只看到起點和終點而不當成拖曳
HRESULT Drag(ScreenPoint from, ScreenPoint to, MouseButton button);

// 滾輪，單位是一格；vertical 正值往上（遠離使用者），horizontal 正值往右。
// 滾輪訊息送給游標下的視窗，所以給了 point 就先移過去
HRESULT Scroll(std::optional<ScreenPoint> point, int horizontalNotches, int verticalNotches);

}  // namespace agent
