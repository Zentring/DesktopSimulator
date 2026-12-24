#pragma once

#include <windows.h>

#include <optional>

#include "DisplayProfile.h"

namespace simulator {

// 上次套用的自訂解析度；沒有或內容不合法時為空值
std::optional<DisplayPreset> LoadCustomPreset();

// 開對話框讓使用者輸入，超出範圍就帶著原輸入重問。確認後存檔；取消回傳空值
std::optional<DisplayPreset> PromptCustomPreset(HWND owner, const DisplayPreset& initial);

}  // namespace simulator
