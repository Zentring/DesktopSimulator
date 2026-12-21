#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

// MCP 的訊息是 JSON-RPC，要讀請求也要寫回應；用不到的功能（科學記號之外的格式化、註解等）都不做
namespace json {

struct Value;
using Array = std::vector<Value>;
// 保留欄位順序，輸出時讀起來穩定；欄位數很少，線性查找就夠
using Object = std::vector<std::pair<std::string, Value>>;

struct Value {
    std::variant<std::nullptr_t, bool, double, std::string, Array, Object> data = nullptr;

    Value() = default;
    Value(std::nullptr_t) {}
    Value(bool flag) : data(flag) {}
    Value(int number) : data(static_cast<double>(number)) {}
    Value(double number) : data(number) {}
    Value(std::string text) : data(std::move(text)) {}
    Value(const char* text) : data(std::string(text)) {}
    Value(Array items) : data(std::move(items)) {}
    Value(Object members) : data(std::move(members)) {}

    // 型別不符或找不到時回傳空值，呼叫端據此報錯
    const Value* Find(std::string_view key) const;
    const std::string* AsString() const { return std::get_if<std::string>(&data); }
    const Array* AsArray() const { return std::get_if<Array>(&data); }
    const Object* AsObject() const { return std::get_if<Object>(&data); }
    std::optional<bool> AsBool() const;
    // 只收整數值（含 5.0 這類寫法），其餘一律空值
    std::optional<int> AsInteger() const;
};

// 巢狀過深或格式錯誤時回傳空值
std::optional<Value> Parse(std::string_view text);

std::string Serialize(const Value& value);

}  // namespace json
