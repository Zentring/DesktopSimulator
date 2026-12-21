#include "Json.h"

#include <charconv>
#include <cmath>
#include <format>
#include <limits>

namespace json {
namespace {

// 輸入來自本機的 MCP 用戶端，但仍限制深度，避免惡意的深層巢狀把遞迴堆疊用光
constexpr int kMaxNestingDepth = 64;
constexpr char32_t kReplacementCharacter = 0xFFFD;
constexpr char32_t kHighSurrogateFirst = 0xD800;
constexpr char32_t kHighSurrogateLast = 0xDBFF;
constexpr char32_t kLowSurrogateFirst = 0xDC00;
constexpr char32_t kLowSurrogateLast = 0xDFFF;
constexpr int kHexDigitsInEscape = 4;

void AppendUtf8(std::string& output, char32_t codePoint) {
    if (codePoint < 0x80) {
        output.push_back(static_cast<char>(codePoint));
    } else if (codePoint < 0x800) {
        output.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
        output.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    } else if (codePoint < 0x10000) {
        output.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
        output.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    } else {
        output.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
        output.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }
}

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    std::optional<Value> ParseDocument() {
        std::optional<Value> value = ParseValue(0);
        SkipWhitespace();
        return position_ == text_.size() ? std::move(value) : std::nullopt;
    }

private:
    void SkipWhitespace() {
        while (position_ < text_.size() && (text_[position_] == ' ' || text_[position_] == '\t' || text_[position_] == '\n' ||
                                            text_[position_] == '\r')) {
            ++position_;
        }
    }

    bool Consume(char expected) {
        SkipWhitespace();
        if (position_ < text_.size() && text_[position_] == expected) {
            ++position_;
            return true;
        }
        return false;
    }

    bool ConsumeLiteral(std::string_view literal) {
        if (text_.substr(position_, literal.size()) == literal) {
            position_ += literal.size();
            return true;
        }
        return false;
    }

    std::optional<Value> ParseValue(int depth) {
        SkipWhitespace();
        if (depth > kMaxNestingDepth || position_ >= text_.size()) {
            return std::nullopt;
        }
        const char first = text_[position_];
        if (first == '{') {
            return ParseObject(depth);
        }
        if (first == '[') {
            return ParseArray(depth);
        }
        if (first == '"') {
            std::optional<std::string> text = ParseString();
            return text ? std::optional<Value>(Value(std::move(*text))) : std::nullopt;
        }
        if (ConsumeLiteral("true")) {
            return Value(true);
        }
        if (ConsumeLiteral("false")) {
            return Value(false);
        }
        if (ConsumeLiteral("null")) {
            return Value(nullptr);
        }
        return ParseNumber();
    }

    std::optional<Value> ParseNumber() {
        const char* begin = text_.data() + position_;
        double number = 0;
        const auto [end, error] = std::from_chars(begin, text_.data() + text_.size(), number);
        if (error != std::errc{} || end == begin) {
            return std::nullopt;
        }
        position_ += static_cast<std::size_t>(end - begin);
        return Value(number);
    }

    std::optional<Value> ParseArray(int depth) {
        ++position_;
        Array items;
        if (Consume(']')) {
            return Value(std::move(items));
        }
        do {
            std::optional<Value> item = ParseValue(depth + 1);
            if (!item) {
                return std::nullopt;
            }
            items.push_back(std::move(*item));
        } while (Consume(','));
        return Consume(']') ? std::optional<Value>(Value(std::move(items))) : std::nullopt;
    }

    std::optional<Value> ParseObject(int depth) {
        ++position_;
        Object members;
        if (Consume('}')) {
            return Value(std::move(members));
        }
        do {
            SkipWhitespace();
            std::optional<std::string> key = position_ < text_.size() && text_[position_] == '"' ? ParseString() : std::nullopt;
            if (!key || !Consume(':')) {
                return std::nullopt;
            }
            std::optional<Value> member = ParseValue(depth + 1);
            if (!member) {
                return std::nullopt;
            }
            members.emplace_back(std::move(*key), std::move(*member));
        } while (Consume(','));
        return Consume('}') ? std::optional<Value>(Value(std::move(members))) : std::nullopt;
    }

    std::optional<char32_t> ParseHexEscape() {
        if (position_ + kHexDigitsInEscape > text_.size()) {
            return std::nullopt;
        }
        unsigned int value = 0;
        const auto [end, error] =
            std::from_chars(text_.data() + position_, text_.data() + position_ + kHexDigitsInEscape, value, 16);
        if (error != std::errc{} || end != text_.data() + position_ + kHexDigitsInEscape) {
            return std::nullopt;
        }
        position_ += kHexDigitsInEscape;
        return static_cast<char32_t>(value);
    }

    // \uD83D\uDE00 這類代理對要合成一個碼點；單獨的代理字元不是合法字元，換成替代字元而不是拒絕整份訊息
    std::optional<char32_t> ParseUnicodeEscape() {
        const std::optional<char32_t> first = ParseHexEscape();
        if (!first || *first < kHighSurrogateFirst || *first > kLowSurrogateLast) {
            return first;
        }
        if (*first > kHighSurrogateLast || !ConsumeLiteral("\\u")) {
            return kReplacementCharacter;
        }
        const std::optional<char32_t> second = ParseHexEscape();
        if (!second) {
            return std::nullopt;
        }
        if (*second < kLowSurrogateFirst || *second > kLowSurrogateLast) {
            return kReplacementCharacter;
        }
        return 0x10000 + ((*first - kHighSurrogateFirst) << 10) + (*second - kLowSurrogateFirst);
    }

    std::optional<std::string> ParseString() {
        ++position_;
        std::string result;
        while (position_ < text_.size()) {
            const char character = text_[position_++];
            if (character == '"') {
                return result;
            }
            if (character != '\\') {
                result.push_back(character);
                continue;
            }
            if (position_ >= text_.size()) {
                return std::nullopt;
            }
            const char escape = text_[position_++];
            switch (escape) {
                case '"': case '\\': case '/': result.push_back(escape); break;
                case 'b': result.push_back('\b'); break;
                case 'f': result.push_back('\f'); break;
                case 'n': result.push_back('\n'); break;
                case 'r': result.push_back('\r'); break;
                case 't': result.push_back('\t'); break;
                case 'u': {
                    const std::optional<char32_t> codePoint = ParseUnicodeEscape();
                    if (!codePoint) {
                        return std::nullopt;
                    }
                    AppendUtf8(result, *codePoint);
                    break;
                }
                default: return std::nullopt;
            }
        }
        return std::nullopt;
    }

    std::string_view text_;
    std::size_t position_ = 0;
};

void AppendEscaped(std::string& output, const std::string& text) {
    output.push_back('"');
    for (const char character : text) {
        switch (character) {
            case '"': output += "\\\""; break;
            case '\\': output += "\\\\"; break;
            case '\n': output += "\\n"; break;
            case '\r': output += "\\r"; break;
            case '\t': output += "\\t"; break;
            default:
                // 其他控制字元必須跳脫；UTF-8 的多位元組字元（高位元為 1）原樣輸出
                if (static_cast<unsigned char>(character) < 0x20) {
                    output += std::format("\\u{:04x}", static_cast<unsigned>(character));
                } else {
                    output.push_back(character);
                }
        }
    }
    output.push_back('"');
}

void AppendNumber(std::string& output, double number) {
    if (std::isfinite(number) && number == std::floor(number) && std::abs(number) < 1e15) {
        output += std::format("{}", static_cast<long long>(number));
    } else if (std::isfinite(number)) {
        output += std::format("{}", number);
    } else {
        output += "null";  // JSON 沒有無限大與 NaN
    }
}

void AppendValue(std::string& output, const Value& value) {
    if (const bool* flag = std::get_if<bool>(&value.data)) {
        output += *flag ? "true" : "false";
    } else if (const double* number = std::get_if<double>(&value.data)) {
        AppendNumber(output, *number);
    } else if (const std::string* text = value.AsString()) {
        AppendEscaped(output, *text);
    } else if (const Array* items = value.AsArray()) {
        output.push_back('[');
        for (std::size_t index = 0; index < items->size(); ++index) {
            output += index ? "," : "";
            AppendValue(output, (*items)[index]);
        }
        output.push_back(']');
    } else if (const Object* members = value.AsObject()) {
        output.push_back('{');
        for (std::size_t index = 0; index < members->size(); ++index) {
            output += index ? "," : "";
            AppendEscaped(output, (*members)[index].first);
            output.push_back(':');
            AppendValue(output, (*members)[index].second);
        }
        output.push_back('}');
    } else {
        output += "null";
    }
}

}  // namespace

const Value* Value::Find(std::string_view key) const {
    const Object* members = AsObject();
    if (!members) {
        return nullptr;
    }
    for (const auto& [name, member] : *members) {
        if (name == key) {
            return &member;
        }
    }
    return nullptr;
}

std::optional<bool> Value::AsBool() const {
    const bool* flag = std::get_if<bool>(&data);
    return flag ? std::optional<bool>(*flag) : std::nullopt;
}

std::optional<int> Value::AsInteger() const {
    const double* number = std::get_if<double>(&data);
    if (!number || *number != std::floor(*number) || *number < std::numeric_limits<int>::min() ||
        *number > std::numeric_limits<int>::max()) {
        return std::nullopt;
    }
    return static_cast<int>(*number);
}

std::optional<Value> Parse(std::string_view text) {
    return Parser(text).ParseDocument();
}

std::string Serialize(const Value& value) {
    std::string output;
    AppendValue(output, value);
    return output;
}

}  // namespace json
