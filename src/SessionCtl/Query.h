#pragma once

#include <string>

#include <windows.h>

// 把 ?a=1&b=2 一個個接起來。名稱是協定常數（ASCII），值由呼叫端給；命令列與 MCP 兩邊共用
class Query {
public:
    Query& Add(const char* name, const std::wstring& value) {
        text_ += (text_.empty() ? L"?" : L"&") + std::wstring(name, name + std::char_traits<char>::length(name)) + L"=" + value;
        return *this;
    }
    Query& Add(const char* name, int value) { return Add(name, std::to_wstring(value)); }
    Query& Add(const char* name, const char* asciiValue) {
        return Add(name, std::wstring(asciiValue, asciiValue + std::char_traits<char>::length(asciiValue)));
    }
    Query& AddPoint(const char* xName, const char* yName, const std::wstring& x, const std::wstring& y) {
        return Add(xName, x).Add(yName, y);
    }
    const std::wstring& Text() const { return text_; }

private:
    std::wstring text_;
};
