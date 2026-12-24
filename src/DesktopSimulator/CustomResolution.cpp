#include "CustomResolution.h"

#include <format>
#include <string>

#include "AiSettings.h"
#include "Dialog.h"
#include "ErrorText.h"
#include "Localization.h"

namespace simulator {
namespace {

// UpdateSessionDisplaySettings 的上下限（MS-RDPEDISP）
constexpr int kMinPixels = 200;
constexpr int kMaxPixels = 8192;
constexpr int kMinScalePercent = 100;
constexpr int kMaxScalePercent = 500;
// 換算成毫米後仍在協定允許的範圍內
constexpr double kMinInches = 3.0;
constexpr double kMaxInches = 100.0;
constexpr wchar_t kStoredSeparator = L',';

struct CustomInput {
    std::wstring width;
    std::wstring height;
    std::wstring scale;
    std::wstring inches;
};

std::optional<double> ParseNumber(const std::wstring& text, double minimum, double maximum) {
    wchar_t* end = nullptr;
    const double value = std::wcstod(text.c_str(), &end);
    const bool consumedAll = !text.empty() && end != nullptr && *end == L'\0';
    if (!consumedAll || !(value >= minimum && value <= maximum)) {
        return std::nullopt;
    }
    return value;
}

std::optional<DisplayPreset> ParseInput(const CustomInput& input) {
    const std::optional<double> width = ParseNumber(input.width, kMinPixels, kMaxPixels);
    const std::optional<double> height = ParseNumber(input.height, kMinPixels, kMaxPixels);
    const std::optional<double> scale = ParseNumber(input.scale, kMinScalePercent, kMaxScalePercent);
    const std::optional<double> inches = ParseNumber(input.inches, kMinInches, kMaxInches);
    if (!width || !height || !scale || !inches) {
        return std::nullopt;
    }
    // 協定要求寬為偶數；旋轉後高會變成寬，所以兩邊都取偶數
    return DisplayPreset{*inches, static_cast<int>(*width) & ~1, static_cast<int>(*height) & ~1,
                         Text(TextId::CustomResolutionTag), static_cast<unsigned>(*scale)};
}

CustomInput ToInput(const DisplayPreset& preset) {
    return CustomInput{std::to_wstring(preset.width), std::to_wstring(preset.height),
                       std::to_wstring(preset.scalePercent), std::format(L"{:g}", preset.diagonalInches)};
}

void SaveCustomPreset(const CustomInput& input) {
    const std::wstring value = input.width + kStoredSeparator + input.height + kStoredSeparator + input.scale +
                               kStoredSeparator + input.inches;
    const HRESULT result = ai_settings::WriteCustomResolution(value);
    // 存不進去只影響下次要重填，本次照常套用
    if (FAILED(result)) {
        TraceFailure(L"WriteCustomResolution", result);
    }
}

}  // namespace

std::optional<DisplayPreset> LoadCustomPreset() {
    const std::wstring stored = ai_settings::ReadCustomResolution();
    CustomInput input;
    std::wstring* const parts[] = {&input.width, &input.height, &input.scale, &input.inches};
    std::size_t part = 0;
    for (const wchar_t character : stored) {
        if (character != kStoredSeparator) {
            *parts[part] += character;
        } else if (++part >= std::size(parts)) {
            return std::nullopt;
        }
    }
    return ParseInput(input);
}

std::optional<DisplayPreset> PromptCustomPreset(HWND owner, const DisplayPreset& initial) {
    CustomInput input = ToInput(initial);
    std::wstring error;
    while (true) {
        const DialogContent content{
            Text(TextId::CustomResolutionHeading),
            error,
            {},
            {DialogButton{Text(TextId::CustomResolutionApply), true, nullptr},
             DialogButton{Text(TextId::DialogCancel), false, nullptr}},
            {DialogField{Text(TextId::CustomResolutionWidth), &input.width},
             DialogField{Text(TextId::CustomResolutionHeight), &input.height},
             DialogField{Text(TextId::CustomResolutionScale), &input.scale},
             DialogField{Text(TextId::CustomResolutionInches), &input.inches}}};
        if (ShowDialog(owner, content) != std::optional<std::size_t>(0)) {
            return std::nullopt;
        }
        if (const std::optional<DisplayPreset> preset = ParseInput(input)) {
            SaveCustomPreset(ToInput(*preset));
            return preset;
        }
        error = FormatText(TextId::CustomResolutionRangeFormat, kMinPixels, kMaxPixels, kMinScalePercent,
                           kMaxScalePercent, kMinInches, kMaxInches);
    }
}

}  // namespace simulator
