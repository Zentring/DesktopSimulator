#pragma once

#include <windows.h>

namespace simulator {

inline int ScaleDips(int dips, UINT dpi) {
    return MulDiv(dips, static_cast<int>(dpi), USER_DEFAULT_SCREEN_DPI);
}

// 取 DPI 的 API 隨 Windows 版本新增：GetDpiForWindow 等是 Windows 10 1607 才有，Windows 8.1 只有
// GetDpiForMonitor（shcore.dll），更舊的只有系統 DPI。所以動態取得，有新的就用新的，否則退回舊的
namespace dpi_api {

using GetDpiForWindowFunction = UINT(WINAPI*)(HWND);
using GetDpiForSystemFunction = UINT(WINAPI*)();
using SystemParametersInfoForDpiFunction = BOOL(WINAPI*)(UINT, UINT, PVOID, UINT, UINT);
using GetDpiForMonitorFunction = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);

constexpr int kMonitorDpiTypeEffective = 0;  // MDT_EFFECTIVE_DPI

template <typename Function>
Function LoadFunction(const wchar_t* moduleName, const char* functionName) {
    const HMODULE module = LoadLibraryW(moduleName);
    return module == nullptr ? nullptr : reinterpret_cast<Function>(GetProcAddress(module, functionName));
}

inline UINT ScreenDeviceDpi() {
    const HDC screen = GetDC(nullptr);
    if (screen == nullptr) {
        return USER_DEFAULT_SCREEN_DPI;
    }
    const UINT dpi = static_cast<UINT>(GetDeviceCaps(screen, LOGPIXELSX));
    ReleaseDC(nullptr, screen);
    return dpi == 0 ? USER_DEFAULT_SCREEN_DPI : dpi;
}

}  // namespace dpi_api

inline UINT DpiOfSystem() {
    static const auto getDpiForSystem = dpi_api::LoadFunction<dpi_api::GetDpiForSystemFunction>(L"user32.dll", "GetDpiForSystem");
    return getDpiForSystem != nullptr ? getDpiForSystem() : dpi_api::ScreenDeviceDpi();
}

inline UINT DpiOfWindow(HWND window) {
    static const auto getDpiForWindow = dpi_api::LoadFunction<dpi_api::GetDpiForWindowFunction>(L"user32.dll", "GetDpiForWindow");
    if (getDpiForWindow != nullptr) {
        return getDpiForWindow(window);
    }
    static const auto getDpiForMonitor = dpi_api::LoadFunction<dpi_api::GetDpiForMonitorFunction>(L"shcore.dll", "GetDpiForMonitor");
    if (getDpiForMonitor != nullptr) {
        UINT dpiX = 0;
        UINT dpiY = 0;
        const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        if (SUCCEEDED(getDpiForMonitor(monitor, dpi_api::kMonitorDpiTypeEffective, &dpiX, &dpiY)) && dpiX != 0) {
            return dpiX;
        }
    }
    return DpiOfSystem();
}

// 系統的非客戶區度量（含訊息字型）換算成指定 DPI。沒有 SystemParametersInfoForDpi 時，取系統 DPI 的值，
// 再把字高按比例換算
inline bool GetNonClientMetricsForDpi(NONCLIENTMETRICSW& metrics, UINT dpi) {
    static const auto systemParametersInfoForDpi =
        dpi_api::LoadFunction<dpi_api::SystemParametersInfoForDpiFunction>(L"user32.dll", "SystemParametersInfoForDpi");
    if (systemParametersInfoForDpi != nullptr) {
        return systemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi) != FALSE;
    }
    if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)) {
        return false;
    }
    const int systemDpi = static_cast<int>(DpiOfSystem());
    LOGFONTW* const fonts[] = {&metrics.lfCaptionFont, &metrics.lfSmCaptionFont, &metrics.lfMenuFont, &metrics.lfStatusFont,
                               &metrics.lfMessageFont};
    for (LOGFONTW* font : fonts) {
        font->lfHeight = MulDiv(font->lfHeight, static_cast<int>(dpi), systemDpi);
    }
    return true;
}

}  // namespace simulator
