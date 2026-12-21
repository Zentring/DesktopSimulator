#pragma once

#include <windows.h>

#include "Dpi.h"
#include "ErrorText.h"
#include "Theme.h"

namespace simulator {

// 指定字型名稱與以 DIP 計的字高，依 DPI 縮放。建立失敗時回傳空值並留下記錄
inline HFONT CreateFaceFont(const wchar_t* faceName, int heightDips, UINT dpi) {
    const HFONT font = CreateFontW(-ScaleDips(heightDips, dpi), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH | FF_DONTCARE, faceName);
    if (font == nullptr) {
        TraceFailure(L"CreateFont", LastErrorAsHResult());
    }
    return font;
}

// 系統的訊息字型（提示、清單、內文等一般文字），依 DPI 取得；scalePercent 放大、weight 不為 0 時改粗細
inline HFONT CreateMessageFont(UINT dpi, int scalePercent = 100, LONG weight = 0) {
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    if (!SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi)) {
        TraceFailure(L"SystemParametersInfoForDpi(message font)", LastErrorAsHResult());
        return nullptr;
    }
    LOGFONTW description = metrics.lfMessageFont;
    description.lfHeight = MulDiv(description.lfHeight, scalePercent, 100);
    if (weight != 0) {
        description.lfWeight = weight;
    }
    const HFONT font = CreateFontIndirectW(&description);
    if (font == nullptr) {
        TraceFailure(L"CreateFontIndirect(message font)", LastErrorAsHResult());
    }
    return font;
}

inline HFONT CreateHeadingFont(UINT dpi) {
    return CreateMessageFont(dpi, kDialogHeadingScalePercent, FW_SEMIBOLD);
}

}  // namespace simulator
