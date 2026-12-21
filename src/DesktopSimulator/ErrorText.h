#pragma once

#include <windows.h>

#include <format>
#include <string>
#include <string_view>

namespace simulator {

inline std::wstring FormatHResult(HRESULT result) {
    return std::format(L"0x{:08X}", static_cast<unsigned long>(result));
}

// 失敗時寫入除錯輸出，讓 DebugView 或 Visual Studio 能追查到是哪個呼叫出錯
inline void TraceFailure(std::wstring_view operation, HRESULT result) {
    const std::wstring message =
        std::format(L"[DesktopSimulator] {} failed: {}\n", operation, FormatHResult(result));
    OutputDebugStringW(message.c_str());
}

// 最近一次失敗的步驟名稱，供畫面顯示。觸控的輸入視窗在控制項自己的執行緒上也會呼叫 Traced，
// 所以每個執行緒各存一份，畫面只會讀到 UI 執行緒自己的失敗
inline std::wstring& LastFailedOperation() {
    static thread_local std::wstring operation;
    return operation;
}

// 包住 COM 呼叫的回傳值：失敗就記錄，原值照樣傳回
inline HRESULT Traced(HRESULT result, std::wstring_view operation) {
    if (FAILED(result)) {
        TraceFailure(operation, result);
        LastFailedOperation() = operation;
    }
    return result;
}

inline HRESULT LastErrorAsHResult() {
    const DWORD error = GetLastError();
    return error == ERROR_SUCCESS ? E_FAIL : HRESULT_FROM_WIN32(error);
}

}  // namespace simulator
