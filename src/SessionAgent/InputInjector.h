#pragma once

#include <windows.h>

namespace agent {

// 在這個工作階段的桌面上，把游標移到 (x, y)（主螢幕像素）並按一下左鍵。
// SendInput 只作用於呼叫者所在的工作階段，所以不會動到使用者真實的滑鼠
HRESULT ClickAt(int x, int y);

}  // namespace agent
