#include "Localization.h"

#include <windows.h>

#include "Translations.h"

namespace simulator {
namespace {

constexpr std::wstring_view kLanguageArgumentPrefix = L"--lang=";

struct LanguageTag {
    std::wstring_view tag;
    Language language;
};

constexpr LanguageTag kLanguageTags[] = {
    {L"en", Language::English},
    {L"zh-TW", Language::TraditionalChinese},
    {L"zh-Hant", Language::TraditionalChinese},
    {L"zh-CN", Language::SimplifiedChinese},
    {L"zh-Hans", Language::SimplifiedChinese},
    {L"ja", Language::Japanese},
    {L"ko", Language::Korean},
    {L"es", Language::Spanish},
    {L"fr", Language::French},
    {L"de", Language::German},
    {L"pt-BR", Language::BrazilianPortuguese},
    {L"pt", Language::BrazilianPortuguese},
    {L"ru", Language::Russian},
};

Language g_language = Language::English;

bool EqualsIgnoringCase(std::wstring_view left, std::wstring_view right) {
    return CompareStringOrdinal(left.data(), static_cast<int>(left.size()), right.data(),
                                static_cast<int>(right.size()), TRUE) == CSTR_EQUAL;
}

std::optional<Language> LanguageFromTag(std::wstring_view tag) {
    for (const LanguageTag& entry : kLanguageTags) {
        if (EqualsIgnoringCase(tag, entry.tag)) {
            return entry.language;
        }
    }
    return std::nullopt;
}

// 繁體中文的次要語言：台灣、香港、澳門；其餘（中國、新加坡）為簡體
bool IsTraditionalChinese(LANGID languageId) {
    const WORD subLanguage = SUBLANGID(languageId);
    return subLanguage == SUBLANG_CHINESE_TRADITIONAL || subLanguage == SUBLANG_CHINESE_HONGKONG ||
           subLanguage == SUBLANG_CHINESE_MACAU;
}

Language LanguageFromId(LANGID languageId) {
    switch (PRIMARYLANGID(languageId)) {
        case LANG_CHINESE:
            return IsTraditionalChinese(languageId) ? Language::TraditionalChinese : Language::SimplifiedChinese;
        case LANG_JAPANESE:
            return Language::Japanese;
        case LANG_KOREAN:
            return Language::Korean;
        case LANG_SPANISH:
            return Language::Spanish;
        case LANG_FRENCH:
            return Language::French;
        case LANG_GERMAN:
            return Language::German;
        case LANG_PORTUGUESE:
            return Language::BrazilianPortuguese;
        case LANG_RUSSIAN:
            return Language::Russian;
        default:
            return Language::English;
    }
}

}  // namespace

Language DetectSystemLanguage() {
    return LanguageFromId(GetUserDefaultUILanguage());
}

std::optional<Language> ParseLanguageArgument(std::wstring_view commandLine) {
    const std::size_t start = commandLine.find(kLanguageArgumentPrefix);
    if (start == std::wstring_view::npos) {
        return std::nullopt;
    }
    std::wstring_view tag = commandLine.substr(start + kLanguageArgumentPrefix.size());
    tag = tag.substr(0, tag.find_first_of(L" \t\""));
    return LanguageFromTag(tag);
}

void SetLanguage(Language language) {
    g_language = language;
}

const wchar_t* Text(TextId id) {
    return TextTableFor(g_language)[static_cast<std::size_t>(id)];
}

}  // namespace simulator
