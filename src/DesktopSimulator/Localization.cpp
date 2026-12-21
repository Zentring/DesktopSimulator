#include "Localization.h"

#include <windows.h>

#include <algorithm>
#include <cwctype>

#include "ErrorText.h"
#include "Translations.h"

namespace simulator {
namespace {

constexpr std::wstring_view kLanguageArgumentPrefix = L"--lang=";

struct PrimaryLanguage {
    std::wstring_view subtag;
    Language language;
};

// 語言標籤的第一段（en-US、ja-JP 的 en、ja）。中文要再看文字或地區，不在這張表
constexpr PrimaryLanguage kPrimaryLanguages[] = {
    {L"en", Language::English},
    {L"ja", Language::Japanese},
    {L"ko", Language::Korean},
    {L"es", Language::Spanish},
    {L"fr", Language::French},
    {L"de", Language::German},
    {L"pt", Language::BrazilianPortuguese},
    {L"ru", Language::Russian},
};

constexpr std::wstring_view kChineseSubtag = L"zh";
constexpr std::wstring_view kTraditionalChineseMarkers[] = {L"hant", L"-tw", L"-hk", L"-mo"};

Language g_language = Language::English;

std::wstring ToLowerAscii(std::wstring_view text) {
    std::wstring lowered(text);
    std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                   [](wchar_t character) { return static_cast<wchar_t>(std::towlower(character)); });
    return lowered;
}

// 繁體中文：文字為 Hant，或地區是台灣、香港、澳門；其餘（zh、zh-CN、zh-SG、Hans）為簡體
Language ChineseVariantOf(std::wstring_view lowered) {
    const bool traditional = std::any_of(std::begin(kTraditionalChineseMarkers), std::end(kTraditionalChineseMarkers),
                                         [&](std::wstring_view marker) { return lowered.find(marker) != lowered.npos; });
    return traditional ? Language::TraditionalChinese : Language::SimplifiedChinese;
}

// 同時用於 Windows 回報的語言名稱（zh-TW、ja-JP）與命令列的 --lang 標籤（ja、pt-BR）
std::optional<Language> LanguageFromName(std::wstring_view name) {
    const std::wstring lowered = ToLowerAscii(name);
    const std::wstring_view primary = std::wstring_view(lowered).substr(0, lowered.find(L'-'));
    if (primary == kChineseSubtag) {
        return ChineseVariantOf(lowered);
    }
    for (const PrimaryLanguage& entry : kPrimaryLanguages) {
        if (primary == entry.subtag) {
            return entry.language;
        }
    }
    return std::nullopt;
}

// 使用者在「語言」設定裡排好的顯示語言，最優先的在最前面
std::vector<std::wstring> PreferredUiLanguageNames() {
    ULONG languageCount = 0;
    ULONG bufferLength = 0;
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &languageCount, nullptr, &bufferLength)) {
        TraceFailure(L"GetUserPreferredUILanguages(size)", LastErrorAsHResult());
        return {};
    }
    std::wstring buffer(bufferLength, L'\0');
    if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &languageCount, buffer.data(), &bufferLength)) {
        TraceFailure(L"GetUserPreferredUILanguages", LastErrorAsHResult());
        return {};
    }

    // 以 NUL 分隔、雙 NUL 結尾的多重字串
    std::vector<std::wstring> names;
    for (const wchar_t* cursor = buffer.c_str(); *cursor != L'\0'; cursor += names.back().size() + 1) {
        names.emplace_back(cursor);
    }
    return names;
}

}  // namespace

Language DetectSystemLanguage() {
    for (const std::wstring& name : PreferredUiLanguageNames()) {
        if (const std::optional<Language> language = LanguageFromName(name)) {
            return *language;
        }
    }
    return Language::English;
}

std::optional<Language> ParseLanguageArgument(std::wstring_view commandLine) {
    const std::size_t start = commandLine.find(kLanguageArgumentPrefix);
    if (start == std::wstring_view::npos) {
        return std::nullopt;
    }
    std::wstring_view tag = commandLine.substr(start + kLanguageArgumentPrefix.size());
    tag = tag.substr(0, tag.find_first_of(L" \t\""));
    return LanguageFromName(tag);
}

void SetLanguage(Language language) {
    g_language = language;
}

const wchar_t* Text(TextId id) {
    return TextTableFor(g_language)[static_cast<std::size_t>(id)];
}

}  // namespace simulator
