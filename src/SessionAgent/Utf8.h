#pragma once

#include <windows.h>

#include <optional>
#include <string>
#include <string_view>

namespace agent {

// 請求本文是 UTF-8；轉不過去就是資料壞了，回傳空值，不要送出亂碼
inline std::optional<std::wstring> DecodeUtf8(std::string_view text) {
    if (text.empty()) {
        return std::wstring{};
    }
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) {
        return std::nullopt;
    }
    std::wstring decoded(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), decoded.data(), length);
    return decoded;
}

// 寫進紀錄與回應本文前，把寬字元字串轉成 UTF-8
inline std::string EncodeUtf8(std::wstring_view wide) {
    if (wide.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), length, nullptr, nullptr);
    return utf8;
}

}  // namespace agent
