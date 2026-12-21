#pragma once

#include <windows.h>

namespace simulator {

// 把 Win32 的視窗程序轉給物件。物件指標在 WM_NCCREATE 時由 CreateWindowEx 的參數帶入。
// Window 需有成員 m_window 與 HandleMessage，並把本函式宣告為 friend
template <typename Window>
LRESULT CALLBACK ForwardWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    Window* self = nullptr;
    if (message == WM_NCCREATE) {
        const auto* createInfo = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<Window*>(createInfo->lpCreateParams);
        self->m_window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<Window*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    }

    if (self == nullptr) {
        return DefWindowProcW(window, message, wParam, lParam);
    }
    const LRESULT result = self->HandleMessage(window, message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        // 視窗已不存在，之後的訊息不該再碰到這個物件
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        self->m_window = nullptr;
    }
    return result;
}

}  // namespace simulator
