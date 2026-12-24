#pragma once

#include <windows.h>

#include "InputInjector.h"

namespace agent {

enum class TouchPhase { Down, Move, Up };

// 在這個工作階段注入兩指接觸。RDP 的觸控通道只送得到第一指，所以雙指手勢改在裡面注入。
// 按住期間呼叫端要持續送 Move，太久沒更新時系統會取消接觸點。座標超出螢幕回傳 E_INVALIDARG
HRESULT InjectTwoFingers(TouchPhase phase, ScreenPoint first, ScreenPoint second);

}  // namespace agent
