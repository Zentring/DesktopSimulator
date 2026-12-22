#pragma once

#include <string>

#include "Strings.h"

// 把 ?a=1&b=2 一個個接起來。名稱是協定常數（ASCII），值由呼叫端給；命令列與 MCP 兩邊共用
class Query {
public:
    Query& Add(const char* name, const std::wstring& value) {
        text_ += (text_.empty() ? L"?" : L"&") + ToWide(name) + L"=" + value;
        return *this;
    }
    // 值是任意文字（路徑、命令列）時用這個：空白、&、%、非 ASCII 都要編碼，否則會被當成參數分隔或打壞請求。
    // 伺服器端收到後會解碼
    Query& AddText(const char* name, const std::string& utf8Value) { return Add(name, PercentEncode(utf8Value)); }
    Query& Add(const char* name, int value) { return Add(name, std::to_wstring(value)); }
    Query& Add(const char* name, const char* asciiValue) {
        return Add(name, ToWide(asciiValue));
    }
    Query& AddPoint(const char* xName, const char* yName, const std::wstring& x, const std::wstring& y) {
        return Add(xName, x).Add(yName, y);
    }
    const std::wstring& Text() const { return text_; }

private:
    static std::wstring PercentEncode(const std::string& utf8) {
        constexpr char kUnreserved[] = "-._~";
        std::wstring encoded;
        for (const unsigned char byte : utf8) {
            const bool plain = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') ||
                               std::char_traits<char>::find(kUnreserved, sizeof(kUnreserved) - 1, static_cast<char>(byte)) != nullptr;
            if (plain) {
                encoded.push_back(byte);
            } else {
                constexpr wchar_t kHexDigits[] = L"0123456789ABCDEF";
                encoded.push_back(L'%');
                encoded.push_back(kHexDigits[byte >> 4]);
                encoded.push_back(kHexDigits[byte & 0x0F]);
            }
        }
        return encoded;
    }

    std::wstring text_;
};
