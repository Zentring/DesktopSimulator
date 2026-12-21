#pragma once

#include <windows.h>

#include "ErrorText.h"

namespace simulator {

// 先畫在記憶體 DC 再一次貼上，避免重繪時閃爍。paintContents(HDC, const RECT& client)
template <typename PaintFunction>
void PaintDoubleBuffered(HWND window, PaintFunction&& paintContents) {
    PAINTSTRUCT paint{};
    const HDC windowContext = BeginPaint(window, &paint);

    RECT client{};
    GetClientRect(window, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;

    const HDC bufferContext = CreateCompatibleDC(windowContext);
    const HBITMAP buffer = CreateCompatibleBitmap(windowContext, width, height);
    if (bufferContext == nullptr || buffer == nullptr) {
        // 沒有緩衝時直接畫在視窗上，只是可能閃爍
        TraceFailure(L"CreateCompatibleBitmap(buffer)", LastErrorAsHResult());
        paintContents(windowContext, client);
    } else {
        const HGDIOBJ previousBitmap = SelectObject(bufferContext, buffer);
        paintContents(bufferContext, client);
        BitBlt(windowContext, 0, 0, width, height, bufferContext, 0, 0, SRCCOPY);
        SelectObject(bufferContext, previousBitmap);
    }

    if (buffer != nullptr) {
        DeleteObject(buffer);
    }
    if (bufferContext != nullptr) {
        DeleteDC(bufferContext);
    }
    EndPaint(window, &paint);
}

}  // namespace simulator
