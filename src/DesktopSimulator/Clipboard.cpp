#include "Clipboard.h"

#include <cstring>

#include "ErrorText.h"

namespace simulator {

// 剪貼簿拿到的是 UNICODE 文字的全域記憶體，所有權在 SetClipboardData 成功後交給系統
bool CopyTextToClipboard(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) {
        TraceFailure(L"OpenClipboard", LastErrorAsHResult());
        return false;
    }
    bool stored = false;
    const std::size_t byteCount = (text.size() + 1) * sizeof(wchar_t);
    const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, byteCount);
    if (memory == nullptr) {
        TraceFailure(L"GlobalAlloc(clipboard)", LastErrorAsHResult());
    } else if (void* locked = GlobalLock(memory)) {
        memcpy(locked, text.c_str(), byteCount);
        GlobalUnlock(memory);
        EmptyClipboard();
        stored = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
        if (!stored) {
            TraceFailure(L"SetClipboardData", LastErrorAsHResult());
            GlobalFree(memory);
        }
    } else {
        TraceFailure(L"GlobalLock(clipboard)", LastErrorAsHResult());
        GlobalFree(memory);
    }
    CloseClipboard();
    return stored;
}

}  // namespace simulator
